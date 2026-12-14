# Modern-Wavetable-DSP

Das Modul ist als separates C-Modul in MWave eingebunden. Die bestehende Voice-Engine verwendet es in Phase 2B noch nicht.

## Lokal prüfen

Vom MWave-Repository aus:

```sh
python3 tests/run_wavetable.py
python3 tests/run_wavetable.py --donor ../UNFASSBAR-M
python3 tests/run_regression.py
```

Der isolierte Test benötigt Python 3 und einen POSIX-C11-Compiler mit Pthreads. Die Linux-CI führt ihn ohne Donor-Checkout aus. Der optionale Donor-Vergleich liest die Git-Objekte des festgelegten Commits mit `git show`. Arbeitsbaum und Branch des Donors sind dafür unerheblich. Die Testdateien und Binärprogramme liegen nur im temporären Verzeichnis des Runners. `CC` wählt den Compiler. Beide Implementierungen werden mit `-O2 -fno-fast-math -ffp-contract=off` gebaut.

## Modulvertrag

`wt_bank_init` ist der einzige Aufruf, der Speicher reservieren oder auf einen Lock warten kann. Er muss vor dem Audiobetrieb aufgerufen werden. Der Aufrufer übergibt den publizierten, unveränderlichen Bankzeiger an den DSP. Bei `NULL` bleibt ein Oszillator mit ungültiger Vorbereitung stumm. Nach einem Allokationsfehler kann die Initialisierung außerhalb des Audiothreads wiederholt werden. Die Bank bleibt bis zum Entladen des Moduls gültig.

`wt_reset` setzt den lokalen Zustand und eine Phase in Perioden. `wt_prepare` wird pro Kontrollabschnitt mit Bank, Tabelle, Scanposition oder diskreter fester Welle, Frequenz in Hertz und Hostrate aufgerufen. `wt_render` liest einen Sample und schreitet mit dem zwischen alter und neuer Frequenz interpolierten Phaseninkrement fort. Der Aufrufer übergibt `i / n` für Sample `i` im Abschnitt mit `n` Samples. `wt_bank_period` bietet Lesezugriff für Tests oder eine spätere Vorschau.

## Herkunft und Vergleich

Referenz ist UNFASSBAR-M `ceafca5c8b72a3741ecb90094b8f699592fe5079`. Der Generator, DFT und Float-Rekonstruktion stammen aus `dsp/wavetables.c`. Frame- und Bandstufenauswahl, Dreifachinterpolation und Phasenfortschritt stammen aus `dsp/um.c`. Die Bankinitialisierung, Lebensdauer, Eingabeprüfung und Hostrate-Schnittstelle wurden für MWave angepasst. Der ursprüngliche Copyright-Vermerk und MPL-2.0-SPDX-Hinweis stehen im Modul.

Der Test vergleicht alle 5.505.024 Float-Werte und 294.912 isolierte Oszillator-Samples bei 44,1, 48 und 96 kHz. Für den direkten Vergleich arbeitet der Donor-Reader ebenfalls mit Hostrate. Der Test ruft die originalen Donor-Funktionen `voice_control` und `read_modern` auf und prüft die Phase nach jedem Sample. Die absoluten Toleranzen betragen **1e-6** für Tabellen und Audiosamples sowie **1e-7** Perioden für die Phasen. Der uninstrumentierte lokale Release-Test war für Bank und Audiosamples bitidentisch. Unter AddressSanitizer und UndefinedBehaviorSanitizer lag der maximale Unterschied bei **4,77e-7** für die Bank und **3,58e-7** für Audiosamples. Die Sanitizer meldeten keine Laufzeitfehler. Zwei unabhängige Prozesse liefern innerhalb derselben Build-Konfiguration jeweils denselben Bank-Fingerprint.

## Messung und Grenzen

Die Bank enthält **22.020.096 Byte (21 MiB)** Float-Daten, einmal pro geladenem Modul. Für die Init-Messung starten acht Threads nach einer absichtlich fehlgeschlagenen Allokation gleichzeitig. Die Zeit umfasst Bankgenerierung, Veröffentlichung und Thread-Join.

Der Benchmark berechnet 480.000 Host-Frames bei 48 kHz, verteilt auf Abschnitte mit 16 Samples. Jeder Abschnitt enthält eine neue Frame- und Frequenzauswahl pro Oszillator. Die Messung umfasst nur das isolierte Modul und die Prüfsumme. Sie ist kein Maß für die CPU-Last einer vollständigen Synthesizer-Voice.

Der Spektraltest misst festes Sägezahnmaterial bei 48 kHz. Bei 100 Hz liegt die dritte Harmonische bei rund −9,56 dBc. Bei 15 kHz faltet die teilweise zugemischte zweite Harmonische auf 18 kHz zurück und liegt bei rund −16,40 dBc. Die erhaltene weichere Bandstufenüberblendung kann daher im oberen Tonbereich hörbare Aliasanteile erzeugen. Vor der Voice-Integration bleiben Phasenpolitik für Legato und Stealing, die Glättung von Tabellenwechseln und der Umgang mit Hochton-Aliasing offen.

## OSC3 in MWave

OSC3 verwendet die Modern-Bank auf Hostrate als weiteren Eingang der bestehenden SOURCES-Summe. Die Skalierung um 0,36 und die Feedback-Addition folgen danach. Alle bisherigen Filterpfade greifen auf diese Summe zu. Der OSC3-Grundton folgt der gemeinsamen Voice-Tonhöhe einschließlich Glide, Bend und Unison. Coarse und Fine ändern ausschließlich OSC3.

| ID | Bedienbereich | Default |
|---|---|---|
| `mx_o3` | 0–127, wie OSC1 und OSC2 | 0 |
| `o3_semi` | −24 bis +24 Halbtöne | 0 |
| `o3_fine` | −100 bis +100 Cent, kontinuierlich | 0 |
| `o3_table` | 96 Tabellen mit Originalnamen | RESO 1 |
| `o3_position` | 0–60, kontinuierlich | 0 |
| `o3_mode` | Wavetable, Triangle, Square, Saw | Wavetable |

Die Parameter sind Patch-Parameter und hinten an die bestehende Reihenfolge angehängt. Alte Patch-Dateien und Host-States erhalten die sechs Defaults für fehlende Werte. Der Schalter **OSC3 EDIT** in SOURCES öffnet die OSC3-Seite. Die fünf Display-Regler steuern Coarse, Fine, Table, Scan und Mode. Bei einer festen Welle bleiben Table und Scan gespeichert. Die Anzeige markiert beide Regler als FIXED.

Der Level wird sampleweise mit einer maximalen Änderung von einer Vollaussteuerung pro 5 ms geführt. Tonhöhe und Scanposition verwenden einen Einpolglätter mit 8 ms Zeitkonstante. Das Phaseninkrement steigt innerhalb des Kontrollabschnitts linear vom alten zum neuen Wert. Beim Scan werden die vorbereiteten Positionen über den Abschnitt überblendet. Tabellen- und Moduswechsel nutzen eine phasengleiche lineare Überblendung von 5 ms. Ein weiterer Wechsel wird nach dem laufenden Fade übernommen. Bei vollständig stummem OSC3 wird die Phase abschnittsweise ohne Tabelleninterpolation fortgeschrieben. Neue und wiedervergebene Voices beginnen bei Phase 0. Mono-Legato und erneutes Einblenden erhalten die laufende Phase.

Der isolierte Voice-Test inklusive CPU-Messung lässt sich vom Repository aus so starten:

```sh
cc -std=c11 -O2 -Wall -Wextra -pthread tests/osc3.c dsp/fx.c dsp/params.c dsp/wavetable.c -lm -o /tmp/mwave-osc3-test
/tmp/mwave-osc3-test
```

Der JUCE-Test `dr_ui_test --preset-import` prüft zusätzlich OSC3-Patchdateien, ältere Host-States, Compare, Automations-Updates und die Panel-Geometrie. Die bestehenden Wrapper-Try-Locks und der Mono-Scratch-Fallback sind vom OSC3-DSP unabhängig.

## Bekannter LCD-Anzeigefehler

Bei OSC3 Coarse Tune −11 fehlt die zweite 1 im LCD. Die Anzeige wird beim geplanten GUI-Redesign korrigiert.
