#!/usr/bin/env python3
"""Build and run the isolated wavetable test, optionally with the pinned donor."""
import argparse
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
DONOR = "ceafca5c8b72a3741ecb90094b8f699592fe5079"
FLAGS = ("-std=c11", "-O2", "-Wall", "-Wextra", "-fno-fast-math", "-ffp-contract=off", "-pthread")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--donor", type=Path, help="Local UNFASSBAR-M Git repository (read-only)")
    args = parser.parse_args()
    cc = shlex.split(os.environ.get("CC", "cc"))
    with tempfile.TemporaryDirectory(prefix="mwave-wavetable-") as directory:
        work = Path(directory)
        obj = work / "wavetable.o"
        binary = work / "wavetable-test"
        subprocess.run(
            [*cc, *FLAGS, "-Dmalloc=wt_test_malloc", "-c", str(ROOT / "dsp/wavetable.c"),
             "-o", str(obj)], check=True,
        )
        donor_args = []
        if args.donor:
            for name in ("um.c", "um.h", "swtd_vcm.h", "wavetables.c", "params.c"):
                source = subprocess.check_output(
                    ["git", "-C", str(args.donor), "show", f"{DONOR}:dsp/{name}"],
                )
                (work / name).write_bytes(source)
            donor_args = ["-DWT_TEST_DONOR", "-I", str(work),
                          str(work / "wavetables.c"), str(work / "params.c")]
        subprocess.run(
            [*cc, *FLAGS, "-I", str(ROOT / "dsp"), str(ROOT / "tests/wavetable_test.c"),
             str(obj), *donor_args, "-lm", "-o", str(binary)], check=True,
        )
        first = subprocess.check_output([str(binary)], text=True)
        print(first, end="", flush=True)
        second = subprocess.check_output([str(binary), "--repeat"], text=True)
        fingerprints = [
            [line for line in run.splitlines() if line.startswith("Bank-Fingerprint: ")]
            for run in (first, second)
        ]
        if len(fingerprints[0]) != 1 or fingerprints[0] != fingerprints[1]:
            raise SystemExit("Bank-Fingerprints unterscheiden sich zwischen frischen Prozessen")
        print("Bank-Fingerprint in zwei unabhängigen Prozessen identisch")


if __name__ == "__main__":
    main()
