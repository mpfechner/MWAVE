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
