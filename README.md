<h1 align="center">P U L S A R</h1>
<p align="center"><b>a drum machine for broken beats</b> · <i>una caja de ritmos para beats rotos</i><br>
Dark Funk Durcal design · built at <b>Polaris Sound Lab</b>, Mérida, Yucatán, México<br>
<a href="https://www.instagram.com/polaris.sound.lab/">Instagram @polaris.sound.lab</a> · <a href="https://www.youtube.com/@PolarisSoundLab">YouTube @PolarisSoundLab</a></p>

<p align="center">
<a href="https://drophlex.github.io/PULSAR/"><b>▶ Play it in your browser</b></a> &nbsp;·&nbsp;
<a href="#-ableton-live--mac-vst3--au"><b>🎛 Ableton / Mac plug-in</b></a> &nbsp;·&nbsp;
<a href="https://drophlex.github.io/PULSAR/firmware/"><b>🎹 Install on the FM-1</b></a> &nbsp;·&nbsp;
<a href="manual/PULSAR-Manual-EN.pdf"><b>📘 Manual (English)</b></a> &nbsp;·&nbsp;
<a href="manual/PULSAR-Manual-ES.pdf"><b>Manual (Español)</b></a> &nbsp;·&nbsp;
<a href="https://www.paypal.com/cgi-bin/webscr?cmd=_xclick&business=drophlex%40gmail.com&item_name=Support%20PULSAR&currency_code=USD&no_shipping=1"><b>♥ Donate</b></a>
</p>

<p align="center"><img src="docs/images/live.jpg" width="900" alt="PULSAR, the LIVE view"></p>

**English** · [Español](#español)

PULSAR is a drum machine for big beat, braindance, drill'n'bass, jungle and every broken rhythm in between — as easy to play live as a hardware box, with far more sound and depth. Free and open source. The program is in English; the **EN · ES** button switches it to Spanish.


## Manuals

Illustrated, in English and Spanish, one for each edition:

| Edition | English | Español | Both |
|---|---|---|---|
| 🎛 **Plug-in** (VST3 · AU · App, Ableton Live) | [EN](manual/PULSAR-VST-Manual-EN.pdf) | [ES](manual/PULSAR-VST-Manual-ES.pdf) | [EN + ES](manual/PULSAR-VST-Manual-EN-ES.pdf) |
| 🌐 **Web** | [EN](manual/PULSAR-Web-Manual-EN.pdf) | [ES](manual/PULSAR-Web-Manual-ES.pdf) | [EN + ES](manual/PULSAR-Web-Manual-EN-ES.pdf) |
| 🎹 **M-VAVE FM-1** (as a controller; the [native firmware](https://drophlex.github.io/PULSAR/firmware/) is below) | [EN](manual/PULSAR-FM1-Manual-EN.pdf) | [ES](manual/PULSAR-FM1-Manual-ES.pdf) | [EN + ES](manual/PULSAR-FM1-Manual-EN-ES.pdf) |

The complete manual (every edition together): [EN](manual/PULSAR-Manual-EN.pdf) · [ES](manual/PULSAR-Manual-ES.pdf) · [EN + ES](manual/PULSAR-Manual-EN-ES.pdf)

## ⚡ Quick start

1. Open **[drophlex.github.io/PULSAR](https://drophlex.github.io/PULSAR/)** in Chrome and press **START**.
2. Pick a **style** (BIG BEAT, BRAINDANCE, DRILL N BASS, JUNGLE…) and press **⚡ GENERATE**.
3. **Play it**: faders, pads, MUTE, and the 16 one-button tricks at the bottom (tap = latch, hold = momentary).
4. **● REC** writes your tricks, knob moves and pad hits into the pattern.
5. **BUILD TRACK** makes a whole song; **⤓ MIDI** or **● WAV** takes it to your DAW.

## 🎛 Ableton Live · Mac (VST3 · AU)

Open **Terminal** and paste:

```
curl -fsSL https://drophlex.github.io/PULSAR/install.sh | bash
```

Then go to Ableton → *Settings → Plug-ins → Use VST3 Plug-in System Folders → Rescan*, and find it under *Plug-ins → Polaris Sound Lab → PULSAR*. If you'd rather not use Terminal, download [PULSAR-mac.zip](https://github.com/drophlex/PULSAR/releases/latest/download/PULSAR-mac.zip) (Apple Silicon and Intel, macOS 11+) and open *Install PULSAR.command*.

- It plays with Live's transport, tempo and bar, including loops and jumps.
- MIDI notes C1–D#2 play the 16 pads.
- It has **238 automatable parameters**, including the 16 tricks as on/off switches you can record in the arrangement.
- Everything is saved inside the Live set.

## New in 3.6 · FINE

- **The FINE library**: 39 clean, high-definition sounds and 6 humanized breaks, made in PULSAR (CC0): round kicks, layered claps, crisp hats, shakers, congas, bongos, disco toms, sweeps.
- **Three new styles**: **FRENCH TOUCH** (filter house), **FILTER DISCO** and **FRENCH ELECTRO**, with the pump, swing, ghost notes and fills. PULSAR now opens on FRENCH TOUCH.
- **Cleaner sound everywhere**: the styles' drive and the kits' grit were turned down (BIG BEAT, the first style, measured 14 dB less distortion).
- **Tempo**: in a DAW PULSAR follows the DAW until you change the BPM; then it runs on its own tempo (**OWN**), and **DAW** brings it back. In the stand-alone app the BPM was stuck at 120: fixed. Drag, scroll or double-click the BPM to type it.
- **MY LIBRARY** (SOUND tab): your own sounds in *Music / PULSAR Library* (plug-in) or any folder (web), browsable by folder and searchable. They stay on your computer.
- Room for 640 sounds (was 192) and ~9 minutes of your own samples in the plug-in.

## What's inside

- **16 tracks**, each a synth (14 drum models), a sample or a **break** sliced into 32 steps.
- **Breaks you can chop and time-stretch** (or repitch, jungle style). Load your own loop: it is measured and sliced automatically.
- **Sampler eras** per track: 12-bit 26 kHz, 12-bit 40 kHz, 8-bit 28 kHz, 16-bit punch.
- **A sequencer that goes beyond the DAW**: per-track length and speed (polymeter, triplets), direction, velocity, chance, micro timing, pitch, slice, rolls ×2–×8 with shapes and their own chance, conditions (1:2…4:4, FILL, FIRST), Euclid.
- **16 performance tricks**: STUTTER, ROLL, DRILL, GLITCH, REVERSE, TAPE STOP, CRUSH, FILTER, RISE, HALF, DOUBLE, GATE, DUB, WARP, DROP, FILL — all recordable, plus knob motion recording.
- **Mixer**: level, pan, reverb and delay sends, filter, drive, sidechain duck, choke groups; master drive, glue compressor, swing, humanize.
- **13 style generators**, VARY, and BUILD TRACK (8 patterns + a 13-part song).
- **MIDI export** (pattern or song), **WAV recording**, project files, MIDI input (notes 36–51).
- **LIVE view** (a strip per instrument and a step row, like hardware) and **GRID view** (all 16 tracks).

### New in PULSAR 2

- **Multi-out** in the plug-in: 8 extra stereo outputs. MIX › OUTPUT sends any track to its own channel in Ableton (*Audio From → PULSAR → Bus 1…8*).
- **Drag MIDI out**: drag **⇱ MIDI** onto a MIDI track, and the pattern or the song becomes a clip that plays PULSAR. TRACK › DRAG MIDI drags one track.
- **Note repeat** (1/8 · 1/16 · 1/32 · 1/16T): hold a pad and it repeats in time, like an MPC. Pad velocity can be turned on or off.
- **XY performance pad**: left sweeps a low-pass, right a high-pass, and up throws everything into reverb and delay. It springs back when you let go, or HOLD keeps it.
- **PUNCH · GLUE · LOW · HIGH** on every track: a transient shaper, a compressor and two ±12 dB shelves.
- **Lock · Dice · Mutate** per track: keep a part through GENERATE, VARY, BUILD and kits, write a new part for one track, or nudge it.
- **Resample** one loop into a track. **Drop your own samples** on any row or strip.
- **MIDI learn**: right-click a knob, a trick or the XY pad, then move a control on your keyboard. It is saved with the set, and the web version has it too.
- **Undo / redo** (⌘Z / ⇧⌘Z), **MIDI out** of the sequence (notes 36–51, channel 10), and 238 automatable parameters.

## Sounds

133 sounds, every one free to share — from the best free drum libraries: **SM Drums** (public domain), **Big Rusty Drums**, **Frankensnare**, **Unruly Drums** and **Gogodze Phu Vol II** by Karoryfer Samples (CC0), classic rhythm machines (public domain), and breaks and designed sounds made in PULSAR (CC0). Details: [sounds/CREDITS.md](sounds/CREDITS.md).

## 🎹 M-VAVE FM-1 (native firmware · beta)

PULSAR runs **inside the FM-1** — no computer needed. Open **[the installer](https://drophlex.github.io/PULSAR/firmware/)** in Chrome or Edge with the FM-1 on a USB-C data cable and press **Install** (it backs up your music first and can take you back to the official firmware).

- **The web's patterns, hit for hit**: 13 styles, the 6 families and the 18 Polaris community scenes, 6 patterns each, written by PULSAR's own generator. **OCT+** GENERATE · **OCT-** VARY · **SAVE** UNDO.
- **Four parts**: KIT A and a layer KIT B (Felucca's DRUM kits: 80 · 10 · 66 · 55 · 77 · DEEP · TIGHT · PERC) and **two real breaks** (FUNKY, RIOT, BIG — CC0, 16 slices, auto-pitched to the tempo, jungle style).
- **Every bar is alive**: each hit keeps its own chance, ratchet and condition; DENSITY, ROLLS and CHAOS on the knobs.
- **Scenes A–D** (GROOVE · VARIATION · BREAKDOWN · PEAK) on the bar with **ARP**, and **AUTO** (**SEQ**): it plays a whole arrangement by itself — intro, fills, a build with a riser, the drop.
- **The keys**: black 1–8 are pads (record them with **REC**), white 1–8 mute KICK SNARE CLAP HATS PERC LAYER BREAK A/B, and 11 one-key tricks: STUTTER ROLL DRILL REVERSE TAPE FILTER DUB FILL CRUSH WARP DROP (tap = latch, hold = momentary).
- **REC** records the pads *and the tricks* (they play back with the pattern) · **hold SAVE**: MEMORY A–D keeps everything (sounds, pattern, knobs, recorded tricks).
- **With a computer**: USB audio into your DAW, follows the DAW's clock (USB), MIDI OUT of the pattern (KIT A ch 10 …), and your own breaks into USR1–3 with the [editor](https://drophlex.github.io/PULSAR/firmware/editor.html).
- Four knob pages (**SCL** GROOVE · **ENV** KIT · **LFO** BREAK · **GLO** MIX), **FX** tap tempo, **EDIT** English / Español, **HOME** the controls, the keys and SETUP.

▶ [60-second demo](https://drophlex.github.io/PULSAR/firmware/pulsar-fm1-demo.mp4) (the firmware's own code, rendered) · [cheat sheet](https://drophlex.github.io/PULSAR/firmware/cheatsheet.html) · firmware repository: [drophlex/PULSAR-FM1](https://github.com/drophlex/PULSAR-FM1)

Built on [Felucca 1.8.2](https://github.com/hugelton/Felucca)'s drivers (GPL-3.0, Hügelton Instruments); source and host tests in [`firmware/`](firmware/). The firmware is new: please report anything odd on GitHub.

## Coming next

- The FM-1 manual for the native firmware.

## Build

`python3 tools/build_kits.py` (sound library) · `python3 tools/pack_sounds.py` · `python3 tools/build_web.py` → `index.html` (needs clang + wasm-ld). The engine (`engine/pulsar.h`) is header-only C++ with no libc: the same code for the web, the plug-in and the FM-1. Manual: `tools/manual/`.

## Licence

PULSAR is free software under the **GNU AGPL-3.0** ([LICENSE](LICENSE)). The sounds keep their own free licences ([sounds/CREDITS.md](sounds/CREDITS.md)). Names of machines and artists belong to their owners; PULSAR is not affiliated with them.

If PULSAR makes your music better: **[♥ donate with PayPal](https://www.paypal.com/cgi-bin/webscr?cmd=_xclick&business=drophlex%40gmail.com&item_name=Support%20PULSAR&currency_code=USD&no_shipping=1)**.

---

## Español

PULSAR es una caja de ritmos para big beat, braindance, drill'n'bass, jungle y todo ritmo roto que haya entre ellos — tan fácil de tocar en vivo como una caja de hardware, con mucho más sonido y profundidad. Gratis y de código abierto. El programa está en inglés; el botón **EN · ES** lo cambia a español.

**Inicio rápido:** abre **[drophlex.github.io/PULSAR](https://drophlex.github.io/PULSAR/)** en Chrome → **EMPEZAR** → elige un **estilo** → **⚡ GENERAR** → tócalo con los faders, los pads y los 16 trucos (toque = fijo, mantener = momentáneo) → **● REC** graba tus movimientos → **ARMAR TEMA** hace una canción → **⤓ MIDI** o **● WAV** a tu DAW.

**Ableton Live en Mac (VST3 · AU):** en Terminal pega `curl -fsSL https://drophlex.github.io/PULSAR/install.sh | bash`. Luego en Ableton ve a *Ajustes → Plug-ins → Usar carpetas de sistema VST3 → Volver a escanear*. PULSAR sigue el play, el tempo y el compás de Live. Las notas C1–D#2 tocan los pads. Tiene 238 parámetros automatizables, entre ellos los 16 trucos, y todo se guarda en el set. **Nuevo en PULSAR 2:**

**Nuevo en 3.6 · FINE:** la librería **FINE** (39 sonidos limpios y en alta definición + 6 breaks humanizados, hechos en PULSAR, CC0); tres estilos nuevos, **FRENCH TOUCH** (filter house), **FILTER DISCO** y **FRENCH ELECTRO**; mucho menos saturación en todos los estilos; el **BPM** ya se puede cambiar (en un DAW sigue al DAW hasta que lo cambias: **PROPIO**, y **DAW** lo regresa; en la app sola estaba fijo en 120); arrastra, gira la rueda o doble clic para escribirlo; y **MI LIBRERÍA** en la pestaña SONIDO: tus propios sonidos en *Música / PULSAR Library* (o cualquier carpeta en la web), por carpeta y con buscador, sin salir de tu computadora.

- **Multi-salida**: 8 salidas estéreo extra, y cada pista puede ir a su propio canal de Ableton.
- **Arrastrar el patrón como MIDI** a una pista de Ableton.
- **Repetir nota** (1/8, 1/16, 1/32, 1/16T), al estilo MPC.
- **Pad XY**: filtro hacia los lados y espacio hacia arriba.
- **GOLPE+, COMPRESIÓN, GRAVES y AGUDOS** en cada pista.
- **Candado, dado y mutar** por pista.
- **Resamplear** y **soltar tus samples** en cualquier pista.
- **Aprender MIDI** con clic derecho.
- **Deshacer y rehacer**, y **salida MIDI** del secuenciador.

**M-VAVE FM-1 (firmware nativo · beta):** abre **[el instalador](https://drophlex.github.io/PULSAR/firmware/)** en Chrome o Edge con el FM-1 por USB → **Install** (primero respalda tu música y puede regresarte al firmware oficial). Los patrones de la web golpe por golpe (13 estilos, 6 familias, 18 escenas de la comunidad), dos kits y dos breaks reales, escenas A–D en el compás, **AUTO** arma un tema completo, teclas negras = pads, blancas = silencios, y 11 trucos a una tecla que **REC** graba. **Mantén SAVE**: MEMORIA A–D. Audio USB a tu DAW, reloj USB, MIDI OUT y tus propios breaks con el [editor](https://drophlex.github.io/PULSAR/firmware/editor.html). **EDIT** cambia a español. [Demo](https://drophlex.github.io/PULSAR/firmware/pulsar-fm1-demo.mp4) · [hoja de controles](https://drophlex.github.io/PULSAR/firmware/cheatsheet.html)

📘 **Manuales en español:** [plug-in](manual/PULSAR-VST-Manual-ES.pdf) · [web](manual/PULSAR-Web-Manual-ES.pdf) · [FM-1](manual/PULSAR-FM1-Manual-ES.pdf) · [completo](manual/PULSAR-Manual-ES.pdf)

Dark Funk Durcal design · construido en **Polaris Sound Lab**, Mérida, Yucatán, México. Si PULSAR mejora tu música: **[♥ dona con PayPal](https://www.paypal.com/cgi-bin/webscr?cmd=_xclick&business=drophlex%40gmail.com&item_name=Support%20PULSAR&currency_code=USD&no_shipping=1)**.
