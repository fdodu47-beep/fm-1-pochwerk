# Pochwerk für den FM-1

**▶ [Pochwerk im Browser spielen](https://doeklong.de/assets/projekte/fm-1/pochwerk.html)** (ohne FM-1, ohne Installation) ·
**[Video ansehen](https://www.youtube.com/watch?v=E0xhIRNR4S4)** (1:27, Pochwerk, Unterwerk und Faltwerk) ·
[Alle drei Synths auf doeklong.de](https://doeklong.de/fm-1/)

*English:* [play Pochwerk in your browser](https://doeklong.de/assets/projekte/fm-1/pochwerk.html) ·
[watch the video](https://www.youtube.com/watch?v=E0xhIRNR4S4) · [about all three synths](https://doeklong.de/en/fm-1/)

**Eine alternative Firmware für den M-VAVE FM-1, nach dem Vorbild des Moog DFAM („Drummer From Another Mother“):**
zwei VCOs mit Pitch-Hüllkurve, FM und Hard-Sync, Rauschen, ein 4-Pol-Ladder-Filter (LP/HP), drei Decay-Hüllkurven
und der 8-Step-Sequencer mit Pitch und Velocity pro Schritt – alles auf dem Panel des FM-1, synchron zu MIDI-Clock.

> Bis Version 0.5 hieß dieses Projekt „FM-1 DFAM“. Gespeicherte Kits und Kit-Dateien bleiben gültig.
>
> Inoffiziell. Nicht verbunden mit, unterstützt oder freigegeben von Moog Music oder M-VAVE. „DFAM“ und „Moog“ sind
> Marken von Moog Music, „M-VAVE“ und „FM-1“ die ihrer Inhaber. Die Installation einer Firmware geschieht auf eigenes
> Risiko.

<p align="center">
  <img src="docs/screen-vco1.png" width="240" alt="Seite VCO 1">
  <img src="docs/screen-vcf.png" width="240" alt="Seite VCF">
  <img src="docs/screen-seq.png" width="240" alt="Seite SEQUENCER">
</p>

Gebaut auf [Dinghy](https://github.com/zvenson/dinghy) (zvenson), dem offenen Grundgerüst für FM-1-Firmwares, mit der
Plattform von [Felucca](https://github.com/hugelton/Felucca) (Leo Kuroshita, Hügelton Instruments) in der Form von
[SLOOP](https://github.com/isod89/sloop-fm1) (isod89). Von dort kommen Update-Pfad, USB-Rescue, USB-/TRS-MIDI,
USB-Audio, MIDI-Clock-Sync und der Host-Simulator.

## Neu in 0.7

- **Eigener Speicherplatz für die Kits:** Pochwerk, Unterwerk und Faltwerk überschreiben sich die Kits nicht mehr, sobald alle
  drei aktualisiert sind. Vorhandene Kits übernimmt der erste Start.

## Neu in 0.6

- **Neuer Name:** Aus „FM-1 DFAM“ wird **Pochwerk**, auch am Computer („Pochwerk FM-1“). In der DAW muss das Gerät einmal
  neu ausgewählt werden. Kits und Kit-Dateien bleiben gültig.
- **Logo** beim Einschalten, im Editor und in der Browser-Version. Ein Tastendruck überspringt das Startbild.

## Neu in 0.5

- **Effekte:** Delay im Tempo, Chorus, Hall und Bandsättigung (DRIVE), auch als Ziele in der Patchbay.
- **Sequencer:** Swing, Wahrscheinlichkeit und Ratchets je Schritt, Euklid, und eine Chain aus bis zu 8 Kits.
- **Morph:** mit einem Regler stufenlos von einem Kit zum anderen.
- **Editor:** auf Deutsch und Englisch, mit Rückgängig, A/B-Vergleich, Würfel, Oszilloskop, Rechenlast und Firmware-Version.
  Editor und Firmware aus demselben Release benutzen.

## Neu in 0.4

- **Keine Knackser mehr über USB-Audio**, auch wenn ein Klang viel Rechenzeit braucht. Der Klick bei Steps mit wechselnder
  Velocity ist ebenfalls weg.
- **GLO, dann SEL** zeigt die Rechenlast und Audio-Aussetzer.

## Neu in 0.3

- **64 Kits** mit Klang und Pattern statt 8, alle überschreibbar. Gespeicherte Kits bleiben erhalten.
- **Editor am PC** über USB in Chrome oder Edge ([mehr](#am-pc-bearbeiten)), dazu **MIDI-CCs** für alle Regler und Schritte.
- **Große Schrift** auf dem Display.
- **USB-Audio unabhängig vom MASTER-Regler**; auf GLO schaltet KNOB 4 Lautsprecher und Kopfhörer ab.
- Am Computer heißt das Gerät **„Pochwerk FM-1“**. Weil es eine eigene USB-Kennung hat, muss es in der DAW einmal neu
  ausgewählt werden.

Alle Änderungen: [CHANGELOG.md](CHANGELOG.md).

## Demo-Sounds

| Aufnahme | Kits | Tempo |
| --- | --- | --- |
| [Kicks und Beats](demos/01-kicks-und-beats.mp3) | PUNCH KICK, KICK N SNARE, BREAKBEAT | 126 |
| [Percussion](demos/02-percussion.mp3) | TALKING DRUM, TABLA, BONGO RUN, CRAZY TOMS | 118 |
| [Hats und Noise](demos/03-hats-und-noise.mp3) | CLOSED HAT, SHAKER, RIDE, HAT MACHINE | 124 |
| [Acid](demos/04-acid.mp3) | ACID BASS, SQUELCH, mit Cutoff- und Resonanzfahrt | 132 |
| [Bässe](demos/05-baesse.mp3) | SEQ BASS, SYNC BASS, FM BASS, DUB SUB | 122 |
| [Melodien](demos/06-melodien.mp3) | MUSIC BOX, KALIMBA, PENTA PLUCK, WHISTLE | 112 |
| [Klangeffekte](demos/07-effekte.mp3) | CUTOFF FM, WATER DROPS, ROBOT TALK, RADIO, CHAOS | 104 |
| [Mehrspur](demos/08-mehrspur.mp3) | BREAKBEAT, SHAKER, ACID BASS und PENTA PLUCK, einzeln aufgenommen und gemischt | 126 |
| [Sequencer](demos/09-sequencer.mp3) | BREAKBEAT, PENTA PLUCK | 120 |
| [Morph](demos/10-morph.mp3) | ACID BASS zu KALIMBA und zurück | 116 |
| [Effekt-Rundgang](demos/11-effekt-rundgang.mp3) | DUB STAB | 118 |

Aufgenommen im Host-Simulator, der dieselbe `pochwerk.c` rechnet wie der FM-1, in Stereo und mit seinen eigenen Effekten; nur der Pegel ist angepasst.
`tools/demos.py` erzeugt die Aufnahmen neu, [demos/README.md](demos/README.md) beschreibt sie.

## Die Klangerzeugung

So wie im Signalfluss des Originals:

| Block | Was es tut |
| --- | --- |
| **VCO 1 / VCO 2** | Rechteck (bandbegrenzt, PolyBLEP) oder Dreieck. Eine gemeinsame Pitch-Hüllkurve (VCO DECAY), je VCO eine bipolare Menge (±64 Halbtöne). VCO 1 moduliert VCO 2 in der Frequenz (1>2 FM), VCO 2 lässt sich auf VCO 1 hart synchronisieren. |
| **SEQ PITCH MOD** | Die Tonhöhe des Sequencers geht auf VCO 1+2, nur VCO 2 oder nirgends hin. |
| **Mixer** | VCO 1, Rauschen, VCO 2. Weit aufgedreht übersteuern sie das Filter – wie beim echten Gerät gewollt. |
| **VCF** | 4-Pol-Ladder mit Sättigung, Tiefpass oder Hochpass, Resonanz bis zur Selbstoszillation, eigene Decay-Hüllkurve mit bipolarer Menge, NOISE/VCF MOD (Rauschen bewegt den Cutoff). |
| **VCA** | Decay-Hüllkurve mit Attack FAST (0,7 ms) oder SLOW (60 ms), VOLUME. |
| **Patchbay** | Bis zu 8 Kabel von einem der 9 Ausgänge (VCA EG, VCF EG, VCO EG, VCO 1, VCO 2, VELO, PITCH, NOISE, TRIG) auf einen der 10 Eingänge der Stimme (VCA CV, VELO, VCA DEC, VCF DEC, NOISE, VCO DEC, VCF MOD, VCO1 CV, FM AMT, VCO2 CV) oder der 10 der Effekte (DLY FB, TONE, MIX; CHO RATE, DEPTH, MIX; REV SIZE, DAMP, MIX; DRIVE), je mit Abschwächer/Invertierer (−64…+63). Kabel auf denselben Eingang addieren sich. Die Kabel gehören zum Kit. |
| **Sequencer** | 8 Schritte, je PITCH (±24 Halbtöne) und VELOCITY. Die Velocity bestimmt, wie weit alle drei Hüllkurven öffnen. Länge 1–8, Clock-Teiler 1/32 … 1/4 (auch Triolen). Je Schritt eine Wahrscheinlichkeit und bis zu 4 Ratchets, dazu Swing, Euklid und eine Chain aus bis zu 8 Kits. |

Decay-Zeiten 3 ms bis 6 s. Alles in Festkomma (der Chip hat kein `double`), ein Voice, 44,1 kHz.

## Bedienung

| Bedienelement | Funktion |
| --- | --- |
| **EDIT · LFO · FX · ENV · ARP · SEQ** | Seiten **VCO 1 · VCO 2 · MIXER · VCF · VCA · SEQUENCER** (ALGORITHM blättert ebenfalls); FX noch einmal: **DELAY**, **CHORUS**, **REVERB**, **DRIVE**; SEQ noch einmal: **GROOVE**, **CHAIN** |
| **KNOB 1–4** | Die vier Regler der Seite (schnell drehen = größere Schritte) |
| **SEL** | Der Schalter der Seite: VCO-1-Welle, VCO-2-Welle, LP/HP, VCA-Attack, Delay PING PONG/MONO; auf GROOVE den Rhythmus drehen, auf CHAIN den Eintrag entfernen |
| **PLAY** | RUN / STOP (eigenes Tempo oder MIDI-Clock) |
| **REC** | ADVANCE: einen Schritt weiter und spielen (auf GLOBAL: Tap-Tempo) |
| **SELECT** | Der Schritt, der bearbeitet wird |
| **PRESETS** | Kit 1–64 (Klang + Pattern) |
| **SAVE** | Kit in seinen Platz speichern (im Stopp sofort, sonst beim nächsten Stopp) |
| **GLO** | MIDI-Kanal, SYNC AUTO/INTERNAL, Tempo, SPEAKER ON/OFF; SEL zeigt die Rechenlast und Audio-Aussetzer (USB, DAC) |
| **HOME** | PATCHBAY (siehe unten) |
| **OCT− / OCT+** | Oktave der chromatischen Tasten |
| **MASTER** | Lautstärke von Lautsprecher und Kopfhörer; USB-Audio läuft immer mit vollem Pegel |

Die Tastatur:

| Tasten | Funktion |
| --- | --- |
| weiße Tasten **F3 … F4** | Schritte 1–8: zum Bearbeiten wählen (im Stopp auch anspielen) |
| **F#3 · G#3 · A#3** | TRIGGER (aktueller Schritt) · ADVANCE · RESET (nächster Schritt ist 1) |
| **C#4 · D#4** | Zufällige Pitches · zufällige Velocities der 8 Schritte |
| **F#4 … G5** | Den Klang chromatisch spielen (C5 = unverändert); gehalten transponieren sie die laufende Sequenz |

Die Seiten im Einzelnen:

| Seite | K1 | K2 | K3 | K4 | SEL |
| --- | --- | --- | --- | --- | --- |
| VCO 1 | VCO DECAY | VCO 1 EG AMT | VCO 1 FREQ | 1>2 FM AMT | VCO 1 WAVE |
| VCO 2 | SEQ PITCH MOD | VCO 2 EG AMT | VCO 2 FREQ | HARD SYNC | VCO 2 WAVE |
| MIXER | VCO 1 LEVEL | NOISE LEVEL | VCO 2 LEVEL | NOISE/VCF MOD | – |
| VCF | CUTOFF | RESONANCE | VCF EG AMT | VCF DECAY | LP / HP |
| VCA | VCA DECAY | VOLUME | VCA ATTACK | CLOCK DIV | FAST / SLOW |
| SEQUENCER | TEMPO | PITCH (Schritt) | VELOCITY (Schritt) | LENGTH | – |
| GROOVE | SWING (50 … 75 %) | CHANCE (Schritt) | RATCHET (Schritt) | EUCLID (Treffer) | Rhythmus einen Schritt später |
| CHAIN | Eintrag 1–8 | Kit | REPEAT 1–16 | CHAIN ON / OFF | Eintrag entfernen |
| DELAY | TIME (1/32 … 1/4) | FEEDBACK | TONE | MIX (0 = aus) | PING PONG / MONO |
| CHORUS | RATE | DEPTH | MIX (0 = aus) | – | – |
| REVERB | SIZE | DAMPING | MIX (0 = aus) | – | – |
| DRIVE | DRIVE (0 = aus, bis +31 dB) | – | – | – | – |
| MORPH | Ziel-Kit | MORPH | – | – | – |
| PATCHBAY | Ausgang | Eingang | Menge ± | Kabel 1–8 | Kabel ziehen |

**Groove:** SWING verschiebt jeden zweiten Schritt nach hinten (66 % = Triolen, 75 % = punktiert). CHANCE sagt, wie oft
ein Schritt spielt (13 … 100 %), RATCHET spielt ihn 1- bis 4-mal, gleichmäßig in seiner Zeit. EUCLID verteilt so viele
Treffer wie eingestellt möglichst gleichmäßig auf die LENGTH, dafür setzt es die Velocities; stumm geschaltete Schritte
bekommen ihre alte Velocity zurück, wenn sie wieder dran sind. Von Hand gespielte Schritte (Tasten, ADVANCE) spielen
immer. Alles gehört zum Kit; auf der Seite SEQUENCER sind Schritte mit CHANCE hohl und Ratchets zerteilt gezeichnet.

**Chain:** Bis zu 8 Kits spielen nacheinander, jedes 1- bis 16-mal, dann wieder von vorn. PLAY beginnt beim ersten
Eintrag, der Wechsel kommt genau auf den ersten Schritt, auch bei verschiedenen Längen und Clock-Teilern. Änderungen an
einem Kit bleiben beim Weiterschalten erhalten (Stern hinter der Kit-Nummer), SAVE speichert das Kit, das beim Drücken
spielt, beim nächsten Stopp. Die Chain bleibt nach dem Ausschalten erhalten.

Eine Firmware vor 0.5 liest auch solche Kits, spielt sie aber gerade und ohne diese Extras. Speichert sie selbst ein Kit,
gehen die Extras dieses Kits und der Kits im selben Speicherblock (jedes achte) verloren.

**Effekte:** Hinter der Stimme liegen ein Stereo-Chorus, danach ein Delay, das im Tempo des Sequencers oder der
MIDI-Clock läuft (T = Triole, Punkt = punktiert), und ein Hall (Freeverb); davor eine Bandsättigung (DRIVE). Chorus, Delay und Hall sind nach dem Vorbild von
[MES](https://github.com/fdodu47-beep/MES-ESP32). Sie gehören zum Kit und sind in allen Werks-Kits aus: MIX aufdrehen.
Zeiten, die länger als der Speicher wären (1,49 s, bei PING PONG 0,74 s), werden halbiert. SAVE blendet Echo und Hall aus,
sobald der Sequencer steht. Eine Firmware vor 0.5 liest die Kits weiter, spielt sie aber ohne Effekte.

**Morph** (HOME noch einmal): K1 wählt ein Ziel-Kit, K2 führt das aktuelle Kit stufenlos dorthin. Zahlen gleiten, Schalter
springen in der Mitte, die Pitches wechseln Schritt für Schritt. Wer unterwegs einen anderen Regler dreht, macht den
Stand zum neuen Ausgangspunkt. SAVE speichert, was gerade zu hören ist.

**Die Patchbay** zeigt oben die Ausgänge (orange), unten die Eingänge und dazwischen die Kabel; das bearbeitete Kabel
ist orange, seine Buchsen weiß umrandet. SELECT oder K4 wählt eines der 8 Kabel, K1 und K2 stecken es, K3 stellt die
Menge (ein neues Kabel beginnt bei +32), SEL zieht es heraus. Die Ausgänge laufen mit ~5,5 kHz, VCO 1 und VCO 2
modulieren also bis in den Audiobereich (rau, gewollt). Ein Kabel auf VCA CV öffnet den VCA auch ohne Trigger: so
wird aus der Trommel ein Drone. Ideen:

- **VCF EG → VCO2 CV:** der zweite Oszillator zwitschert mit dem Filter mit
- **VELO → VCF DEC:** laute Schritte klingen länger
- **VELO → REV MIX** (REVERB MIX auf 0): nur laute Schritte bekommen Hall
- **VCF EG → CHO DEPTH:** der Chorus schlägt mit jedem Trigger aus
- **VCO 2 → VCF MOD:** metallische, ringmodulationsartige Filter-FM
- **PITCH → VCA DEC:** jeder Schritt mit eigener Länge
- **VCO 1 → VCA CV** (wenig): ein stehender Ton unter der Sequenz

**MIDI (USB und TRS-Buchse):** Noten 36–43 spielen die Schritte 1–8 (mit ihrer Velocity), alle anderen Noten spielen
den Klang chromatisch um 60 herum. Pitch Bend, CC 7 (Lautstärke), All Notes Off. Eine eingehende MIDI-Clock
(START/STOP) fährt den Sequencer, phasenstarr zum Master. Die Tasten des FM-1 gehen auch als MIDI-Noten hinaus.

**MIDI-CCs:** 14–31 und 85–90 sind die 24 Parameter in der Reihenfolge der Seiten, dazu 74 CUTOFF und 71 RESONANCE;
Schalter teilen 0–127 gleichmäßig unter ihren Stellungen auf.

| CC | | CC | | CC | |
| --- | --- | --- | --- | --- | --- |
| 14 | VCO DECAY | 22 | VCO 1 LEVEL | 30 | VCA DECAY |
| 15 | VCO 1 EG AMT | 23 | NOISE LEVEL | 31 | VOLUME |
| 16 | VCO 1 FREQ | 24 | VCO 2 LEVEL | 85 | VCA ATTACK |
| 17 | 1>2 FM AMT | 25 | NOISE/VCF MOD | 86 | CLOCK DIV |
| 18 | SEQ PITCH MOD | 26, 74 | CUTOFF | 87 | VCO 1 WAVE |
| 19 | VCO 2 EG AMT | 27, 71 | RESONANCE | 88 | VCO 2 WAVE |
| 20 | VCO 2 FREQ | 28 | VCF EG AMT | 89 | VCF MODE |
| 21 | HARD SYNC | 29 | VCF DECAY | 90 | LENGTH |

Effekte: 75 DELAY TIME, 76 FEEDBACK, 77 TONE, 78 PING PONG, 94 DELAY MIX; 79 CHORUS RATE, 95 DEPTH, 93 CHORUS MIX; 12 REVERB SIZE,
13 DAMPING, 91 REVERB MIX; 92 DRIVE. 9 MORPH. Sequencer: 118 SWING, 119 CHAIN (ab 64 an).

102–109 sind die Pitches der Schritte 1–8 (64 = 0, ein Halbton pro Wert), 110–117 ihre Velocities.

**Kits:** 1 INIT KICK · 2 TECHNO TOM · 3 ACID LINE · 4 METAL FM · 5 NOISE SNARE · 6 BLIPS · 7 WOOD PING · 8 SUB DRONE ·
9 DEEP KICK · 10 PUNCH KICK · 11 SNARE · 12 CLOSED HAT · 13 OPEN HAT · 14 COWBELL · 15 RIM CLAVE · 16 CONGA ·
17 TOM ROLL · 18 ACID BASS · 19 RUBBER BASS · 20 MINOR ARP · 21 DUB STAB · 22 FM BELL · 23 LASER ZAP · 24 INDUSTRIAL ·
25 ROUND KICK · 26 CLICK KICK · 27 DIRTY KICK · 28 KICK N SNARE · 29 BREAKBEAT · 30 NOISE CLAP · 31 SHAKER · 32 RIDE ·
33 TALKING DRUM · 34 CRAZY TOMS · 35 TABLA · 36 WOODBLOCK · 37 ZAP TOM · 38 TIN CAN · 39 BONGO RUN · 40 HAT MACHINE ·
41 SEQ BASS · 42 OCTAVE BASS · 43 SYNC BASS · 44 GROWL BASS · 45 FM BASS · 46 DUB SUB · 47 SQUELCH · 48 TRIPLET BASS ·
49 MUSIC BOX · 50 KALIMBA · 51 PENTA PLUCK · 52 FIFTHS · 53 CHIP ARP · 54 GLASS · 55 WHISTLE · 56 SYNC LEAD ·
57 CUTOFF FM · 58 GHOST FILTER · 59 WATER DROPS · 60 ROBOT TALK · 61 WIND · 62 RADIO · 63 SLOW PULSE · 64 CHAOS.
Ein gespeichertes Kit ersetzt das Werks-Kit auf seinem Platz. Der Arbeitsstand wird außerdem 2 s nach der letzten
Änderung gesichert, sobald der Sequencer steht und nichts klingt (ein Flash-Löschvorgang unterbricht kurz den Ton).

**Beim Wechsel der Firmware** behalten Pochwerk, Unterwerk und Faltwerk ihre Kits: Jeder Synth hat seinen eigenen Platz im
Flash. Bis Pochwerk 0.6, Unterwerk 0.5 und Faltwerk 0.4 teilten sie sich einen. Was dort von Pochwerk liegt, übernimmt die
neue Version beim ersten Start; die Kits der anderen bleiben für diese liegen. Damit nichts mehr überschrieben wird, alle drei
aktualisieren. Eine ältere Version sieht Kits nicht, die danach gespeichert wurden. Andere FM-1-Firmwares und die
Original-Firmware können den Platz überschreiben: eigene Kits vorher im Editor als Datei sichern.

## Am PC bearbeiten

![Der Editor: Regler, Sequencer, Patchbay und Kits auf einer Seite](docs/web-editor.png)

`pochwerk-editor.html` (an jedem Release, oder `sh web/build.sh`) in Chrome oder Edge am Computer öffnen, den FM-1 per USB
anschließen, **FM-1 verbinden** drücken und dem Browser MIDI erlauben. Alle Regler, die 8 Schritte, die Patchbay und die
Kits liegen auf einer Seite; was am FM-1 gedreht wird, erscheint dort, und umgekehrt. Kits lassen sich als Datei sichern
und wieder laden. Oben stehen Rechenlast, Spitze und
Audio-Aussetzer des FM-1. Daneben steht die Version der Firmware, rechts lässt sich die Seite auf Englisch umstellen. Dazu kommen Rückgängig, A/B-Vergleich, Würfel für Klang, Kabel und Effekte, Morph und ein Oszilloskop. **Ohne FM-1 ausprobieren** startet dieselbe Firmware simuliert in der Seite.

Braucht die Firmware ab 0.3. Unter Windows kann oft nur ein Programm den FM-1 per MIDI benutzen: DAW und
FM-1 Mirror schließen, wenn die Seite ihn nicht erreicht. Speichern geht wie am Gerät erst, wenn der Sequencer steht.

## Im Browser ausprobieren

![Der Browser-Emulator: Panel mit Bildschirm, Encodern, Knöpfen und Tasten](docs/web-emulator.png)

`web/` baut dieselbe `pochwerk.c` als WebAssembly gegen ein nachgebautes Panel: Bildschirm, Encoder (Mausrad, Ziehen,
Tippen), Knöpfe mit LEDs, die 27 Tasten (auch über die Rechnertastatur), MASTER, Web MIDI. Gespeicherte Kits bleiben im
Browser.

```sh
sh web/build.sh            # -> build/web/index.html, eine einzige Datei: im Browser öffnen
```

Braucht nur `clang` mit WebAssembly-Ziel und `wasm-ld` (LLVM), kein Emscripten. Der GitHub-Workflow baut die Seite mit
(Artefakt `pochwerk-web`) und hängt sie als `pochwerk-web.html` an jedes Release.

## Installieren

1. `pochwerk-X.Y.fwsc` aus den [Releases](../../releases) laden (oder selbst bauen, siehe unten).
2. FM-1 per USB-Datenkabel anschließen und die Datei in M-UPGRADE wählen, dem Updater von M-VAVE. Meldet er „did not
   answer“: DAW, Editor-Seite und andere MIDI-Programme schließen. Oder mit dem Skript:

   ```sh
   pip3 install mido python-rtmidi
   python3 tools/fm1_install.py pochwerk-X.Y.fwsc   # fragt nach, bevor es schreibt
   ```

Zurück zur Original-Firmware oder zu einer anderen geht es mit dem [FM-1 Firmware Hub](https://thefirmwarehub.com)
in Chrome oder Edge. **Notausgang:** OCT− beim Einschalten gedrückt halten startet den USB-Rescue, in dem der Updater
immer funktioniert; stürzt die Firmware zweimal beim Booten ab, geht der FM-1 von selbst dorthin.

## Bauen

Das GitHub-Workflow `.github/workflows/release.yml` baut die Pakete auf jedem Tag `vX.Y` (und per Hand über
*Actions → release → Run workflow*), lässt die Tests laufen und hängt die `.fwsc`-Dateien an das Release.

Lokal (Linux x86-64, sonst mit Docker):

```sh
pip3 install Pillow mido python-rtmidi
tools/get_toolchain.sh                         # JieLis clang für den Chip nach ~/.jieli/toolchain
git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 \
    https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK
./build.sh                                     # -> build/pochwerk.fwsc
./build.sh --release X.Y                       # -> build/pochwerk-X.Y.fwsc, Identität FM-1_94Y
```

**Ohne FM-1 ausprobieren:** `tests/run_host.sh tests/scripts/pochwerk.txt` lässt dieselbe `pochwerk.c` auf dem Rechner laufen:
der Klang als `build/host/pochwerk.wav`, der Bildschirm als PNG. `python3 tools/pochwerk_tables.py` erzeugt die Tabellen
(`firmware/src/pochwerk_tables.h`) neu.

| Datei | Inhalt |
| --- | --- |
| `firmware/src/pochwerk.c` | Die ganze Pochwerk-Firmware: Klang, Sequencer, Panel, Bildschirm |
| `firmware/src/pochwerk_tables.h` | Frequenz-, Filter- und Hüllkurventabellen (aus `tools/pochwerk_tables.py`) |
| `firmware/src/platform.c`, `kit_*.h`, `hal/` | Die Plattform aus Dinghy/Felucca/SLOOP (geändert: USB-Name, USB-Audio vor dem MASTER, SPEAKER) |
| `demos/`, `tools/demos.py` | Die Demo-Sounds und das Skript, das sie aufnimmt |
| `web/host_web.c`, `web/index.html`, `web/build.sh` | Der Browser-Emulator: das FM-1 in WebAssembly, das Panel |
| `web/editor.html` | Der Editor für den FM-1 am USB |
| `firmware/src/pochwerk_edit.h`, `kit_edit.h` | Was der Editor sieht und setzt, die MIDI-CCs; sein SysEx-Protokoll |
| `docs/API.md`, `docs/RULES.md` | Was die Plattform bietet, und die Regeln des Chips |

Die Paket-Identität ist `FM-1_94N` (N = Minor-Version). Vor einer Aufnahme in den Firmware Hub prüfen, dass `94N`
dort noch frei ist, sonst in `tools/build.py` (`BOARD_PREFIX`) ändern.

M-UPGRADE nimmt keine Datei an, deren Nummer schon auf dem Gerät läuft. Testbuilds aus dem Workflow bekommen deshalb
reihum 948 oder 949 (`--test-build`), lokale Builds ohne Angabe bleiben bei 940.

## Lizenz

GPL-3.0-only, wie Dinghy, Felucca und SLOOP. Wer eine gebaute Firmware weitergibt, gibt auch den Quelltext weiter.
Herkunft und Rechte der einzelnen Teile: [LICENSING.md](LICENSING.md).
