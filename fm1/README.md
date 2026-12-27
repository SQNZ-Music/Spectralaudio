# Kaskade für den M-VAVE FM-1

Kaskade als Modul für [fm1-dock](https://github.com/joakimeriksson/fm1-dock), eine offene Firmware, die Synths per USB nachlädt. Gleiche Gesetze wie das VST-Plugin, siehe `kaskade/engine.h`.

- `kaskade/`: das Modul, `dist/kaskade.dock`: fertig gebaut
- `dist/kaskade-fm1.fwsc`: fertiges Firmware-Paket für M-Flasher und andere Installer: fm1-dock 1.2.0 ([Quelltext](https://github.com/joakimeriksson/fm1-dock/tree/v1.2.0), GPL-3.0) mit Kaskade als Startsynth, darin drei Dateien aus dem JieLi-AC79-SDK (Apache-2.0, `dist/Apache-2.0.txt`)
- `add_data.py`: legt das eigene Datenpaket in das Firmware-Paket, nur für den eigenen Gebrauch
- `make_datapack.py`: fasst eigene Originaldaten (Wellen, Firmware, SysEx) für das Datenpaket KASKADE-DATA zusammen. Diese Daten liegen nicht im Repository.
- `gen_tables.cpp`: erzeugt `kaskade/tables.h`
- `test/`: Vergleich mit dem Plugin und das Modul auf dem PC

| Bedienung | |
|---|---|
| PRESETS | Sound |
| ALGORITHM | Welle |
| KNOB 1-4 | die vier Werte der Seite |
| EDIT, ENV, LFO, GLO, FX | Seiten Filter, Level, LFO, Setup, Extra |
| SAVE | in einen von 16 USER-Plätzen: PRESETS wählt, SAVE bestätigt |
| HOME lang | zurück zur Liste von fm1-dock |

Lizenz dieses Ordners: GPL-3.0-only (`LICENSE`), wie fm1-dock.
