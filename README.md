# Kaskade

Monophoner Synthesizer nach dem Bauprinzip des Spectral Audio Syntrack: 8-Bit-Wellenspeicher, 4-Pol-Kaskadenfilter, Verzerrer, VCA. Eigenständiges Projekt ohne Verbindung zu Spectral Audio. Originalsounds, Originalwellen und Firmware sind nicht enthalten, nur die Teilerwerte der Tonhöhentabelle.

## Installieren
Fertige Installer entstehen bei jedem Push: im Reiter **Actions** den neuesten Lauf öffnen und unten unter *Artifacts* herunterladen (GitHub-Anmeldung nötig).
- **Windows (64 Bit):** `Kaskade-…-Windows-Setup.exe`, installiert nach `C:\Program Files\Common Files\VST3`.
- **macOS ab 10.15 (Intel und Apple Silicon):** `Kaskade-…-macOS.pkg`, installiert nach `/Library/Audio/Plug-Ins/VST3`.

Die Installer sind noch nicht mit einem Entwicklerzertifikat signiert, Windows und macOS warnen deshalb beim Öffnen.

## Bedienen
- Regler ziehen, Umschalttaste = fein, Mausrad = schrittweise, Doppelklick = Grundwert.
- Klick auf die Wellenanzeige öffnet alle Wellen auf einmal.
- Das Modulationsrad blendet den LFO auf die Tonhöhe ein. Ohne Rad ist er still.
- `Velocity steuert` ersetzt den gewählten Regler, wie am Gerät.
- `Ext In` mischt den Sidechain-Eingang ins Filter. Es muss eine Note gehalten werden.

## Originaldaten laden
Der Knopf `Originaldaten laden` nimmt nacheinander:
- **Firmware `.hex`** (Version 1.14): bringt die 29 Werkssounds.
- **SysEx-Dump `.syx`**: bringt die Sounds 30-99 und die Setup-Einstellungen.
- **EPROM-Abbild `.bin`** (27C256, 256 Byte je Welle) oder `.wav` mit einem Vielfachen von 256 Samples: bringt die Wellen.

Das Plugin merkt sich alles für neue Instanzen (Windows: `%APPDATA%\Kaskade`). Die Sounds stehen dann als `Syntrack 01` bis `99` in der Liste, ein Klick auf den Namen oben öffnet sie. Ohne die echten Wellen spielen sie Ersatzwellen, die nach der Wellenliste der Anleitung einsortiert sind.

### Wellen ohne EPROM-Leser aufnehmen
1. Am Syntrack: Kanal 1, Keyfollow 0 und unbedingt Velocity-Ziel 0. Bei Ziel 3 ist die Distortion fest an die Anschlagstärke gekoppelt.
2. `tools/1_Wellen.mid` mit 120 BPM abspielen und den Ausgang aufnehmen (WAV, 48 kHz, 24 Bit, ohne Effekte).
3. `python3 wellen_auslesen.py aufnahme.wav meine_wellen.bin` (braucht `pip install numpy scipy`), dann im Plugin laden.

`tools/2_Regler.mid` und `tools/3_Feinmessung.mid` fahren Filter, Verzerrer und Hüllkurven ab und dienen der Klangabstimmung. Die Feinmessung enthält auch alle Wellen.

## MIDI-Controller (aus der Firmware)
| CC | Funktion | CC | Funktion |
|---|---|---|---|
| 1 | LFO-Tiefe (Rad) | 19 | Decay Filter |
| 2 / 34 | Cutoff / letztes Bit | 20 | Distortion |
| 7 | Volume | 21 | Release/Decay |
| 16 | LFO Rate | 22 / 23 | Welle 0-99 / 100-199 |
| 17 | Resonance | 64 | Haltepedal |
| 18 / 50 | Env Mod / letztes Bit | 68 | ab 64: Decay, sonst Release |

## Engine "Original" und "Clean"
**Original** rechnet wie die Firmware 1.14, geprüft gegen den Originalcode in einem Emulator:
- Tonhöhe in Zehntel-Halbtönen über einen ganzzahligen Teiler, samt Verstimmung in hohen Lagen
- LFO als Dreieck mit wenigen Stufen, Sync setzt ihn nur auf jeder Achtel zurück
- Bender mit 7 Bit, Bereiche 1, 2, 3, 4, 6 und 12 Halbtöne
- Regler mit 8 Bit, reihum alle 4,4 ms aktualisiert
- unter Note 51 öffnet das Filter nicht ganz, Keyfollow wirkt ab Note 35 nach oben
- Loslassen der letzten Note springt nicht auf eine noch gehaltene zurück

**Clean** lässt diese Stufen und die Filtergrenze weg und glättet die Wellen.

Abweichung: Noten außerhalb von 35-96 ignoriert das Gerät, das Plugin spielt sie.

## An einem echten Gerät gemessen
Alle Kennlinien stammen aus Aufnahmen der Messdateien in `tools`:
- Grundton eine Oktave unter der Notennummer
- Cutoff-Skala von 41 Hz bis 21 kHz, Resonanzverlauf, Einsatz der Eigenschwingung bei rund 206
- Env Mod verschiebt auch den Ruhepunkt des Filters
- Distortion als Verstärkung vor einer tanh-Sättigung, die hinter dem Filter und vor dem VCA sitzt
- Verlauf und Zeiten beider Hüllkurven, Volume-Kennlinie
- CC 68 ab 64 schaltet auf "Decay"

`test/regler_nachspielen.cpp` spielt eine Messdatei mit der Engine nach, um sie mit einer Aufnahme zu vergleichen. Zuletzt lagen die Spektren der 100 Wellen im Mittel 1,7 dB neben dem Gerät.

## Noch angenommen
Notenpriorität und Einsatzgeschwindigkeit der Hüllkurven im Detail, Übersprechen und Rauschen des Geräts (nicht nachgebildet), externer Eingang.

Zusätzlich zum Original: Glide, Tune, Clean.

## Selbst bauen
    git clone --recursive https://github.com/SQNZ-Music/Spectralaudio.git

- macOS: `installer/macos/build.sh` (Xcode Command Line Tools)
- Windows-Version unter Linux: `installer/windows/build.sh` (Pakete `g++-mingw-w64-x86-64`, `nsis`)
- Linux: `make vst3`

Die Versionsnummer steht in `kaskade-version.txt` und in `src/Plugin.cpp`. Ein Tag wie `v1.1.0` legt einen Release-Entwurf mit beiden Installern an.

Klangerzeugung: `src/Engine.hpp`. Messungen: `g++ -O2 -std=gnu++17 test/engine_test.cpp src/Waves.cpp && ./a.out`.

## Lizenzen
Rahmen: DISTRHO Plugin Framework, © Filipe Coelho (ISC). Schrift: Fira Sans (SIL OFL 1.1). Texte im Ordner `licenses`.

## M-VAVE FM-1

Kaskade gibt es auch als Modul für die FM-1 (unter fm1-dock), siehe [`fm1/`](fm1/README.md).
