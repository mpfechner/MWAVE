#!/usr/bin/env python3
"""Compare working-tree OASE renders against the pinned Phase 1A DSP."""
import hashlib
import os
from pathlib import Path
import shlex
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
REFERENCE = "29b029faca77a885b35a559b19c1daae8af5d46f"
FLAGS = ("-std=c11", "-O2", "-Wall", "-Wextra", "-fno-fast-math", "-ffp-contract=off")
RENDER_BYTES = 16384 * 2 * 4


def git(*args):
    return subprocess.check_output(["git", "-C", str(ROOT), *args])


def extract_dsp(destination):
    paths = git("ls-tree", "-r", "--name-only", "-z", REFERENCE, "--", "dsp/").split(b"\0")
    for entry in filter(None, paths):
        path = os.fsdecode(entry)
        target = destination / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(git("show", f"{REFERENCE}:{path}"))


def render(dsp, output, compiler):
    output.mkdir()
    executable = output.parent / (output.name + "-render")
    sources = sorted(dsp.glob("*.c"))
    subprocess.run(
        [*compiler, *FLAGS, "-I", str(dsp), str(ROOT / "tests/regression.c"),
         *map(str, sources), "-pthread", "-lm", "-o", str(executable)],
        check=True,
    )
    subprocess.run([str(executable), str(output)], check=True)
    return {path.name: path for path in output.glob("*.f32")}


def compare(reference, candidate):
    if not reference or reference.keys() != candidate.keys():
        raise ValueError("Reference and working tree must render the same nonempty fixture set")
    mismatches = 0
    for name in sorted(reference):
        expected = reference[name].read_bytes()
        actual = candidate[name].read_bytes()
        if len(expected) != RENDER_BYTES or len(actual) != RENDER_BYTES:
            raise ValueError(f"{name}: unexpected render size")
        print(f"{hashlib.sha256(expected).hexdigest()}  {name}")
        if expected != actual:
            offset = next(i for i, pair in enumerate(zip(expected, actual)) if pair[0] != pair[1])
            sample = offset // 4
            before, = struct.unpack_from("<f", expected, sample * 4)
            after, = struct.unpack_from("<f", actual, sample * 4)
            channel = "right" if sample % 2 else "left"
            print(f"{name}: first mismatch at frame {sample // 2} ({channel}): "
                  f"{before!r} -> {after!r}", file=sys.stderr)
            mismatches += 1
    print(f"{len(reference) - mismatches}/{len(reference)} renders match bit for bit", file=sys.stderr)
    return int(mismatches != 0)


def main():
    compiler = shlex.split(os.environ.get("CC", "cc"))
    with tempfile.TemporaryDirectory(prefix="mwave-regression-") as temp:
        work = Path(temp)
        extract_dsp(work / "baseline")
        reference = render(work / "baseline/dsp", work / "reference", compiler)
        candidate = render(ROOT / "dsp", work / "candidate", compiler)
        return compare(reference, candidate)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(f"Regression run failed: {error}")
