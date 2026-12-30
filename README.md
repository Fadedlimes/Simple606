# Simple 606

A fully synthesized analog-style drum machine and groovebox built with JUCE, available as a **VST3 plugin** and **standalone application** for Linux, Windows and macOS.

<img width="1202" height="560" alt="Simple 606 screenshot" src="https://github.com/user-attachments/assets/1d6c36e7-f48a-446c-996a-7effd891e97f" />
<img width="1200" height="560" alt="Simple 606 screenshot" src="https://github.com/user-attachments/assets/12b32b39-b4b6-48c3-bc37-92bcffd3cfcc" />
<img width="1200" height="559" alt="Simple 606 screenshot" src="https://github.com/user-attachments/assets/e1205483-ad48-4d23-9a7a-7f0f09ef3d49" />

> **Note:** This project was built for and with Linux in mind. The macOS and Windows builds are entirely untested.

## About

Simple 606 is a plugin and standalone wrapper built around the open-source DSP code from Matthew Fecher's ([@AnalogMatthew](https://github.com/analogcode)) [606-Inspired-Synth-Drums](https://github.com/analogcode/606-Inspired-Synth-Drums).

### Why it exists

Modern DAWs and software synths are often full of complex routing, deep menus and steep learning curves. This project was born from a wish to make electronic music immediately accessible, tactile and fun, especially for people like my partner, for whom a traditional DAW is simply too overwhelming. Immediate, hands-on fun is the core principle.

### AI disclosure

The JUCE wrapper, original UI layout, sequencer, mixer, effects engine and cross-platform build setup were developed with the assistance of Gemini/Gemma. The 1.1 interface redesign and its fixes were developed with the assistance of a local LLM agent and Claude.

## What's new in 1.1

- A new skeuomorphic hardware-style interface with four chassis finishes
- A more compact window (1200 x 560 by default, resizable)
- Live level meters on the mixer
- A header display showing the value of the control you're adjusting
- A new White LED colour, and Trans Pride is now a flag gradient across the LEDs
- The separate Trans Pride Accent button has been removed

## Features

### Drum synthesis (`DRUMS`)

- **Pure synthesis:** no samples; every sound is calculated in real time.
- **Eight voices:** bass drum, snare, clap, closed hat, open hat, cymbal, low tom and high tom.
- **608 XL mode:** extends the kick into a deep, booming sub-bass.
- **Kick Heat:** analog-style saturation on the bass drum.
- **Per-voice panning.**

### Drum pads (`PADS`)

Eight large pads, also playable from the computer keyboard:

| Voice      | BD  | SN  | CL  | CH  | OH  | CY  | LT  | HT  |
|------------|-----|-----|-----|-----|-----|-----|-----|-----|
| Home row   | `A` | `S` | `D` | `F` | `G` | `Y` | `H` | `J` |
| Number row | `1` | `2` | `3` | `4` | `5` | `6` | `7` | `8` |
| Bottom row | `Z` | `X` | `C` | `V` | `B` | `N` | `M` | `,` |

`Space` starts and stops the sequencer.

### Sequencer (`SEQUENCER`)

- Up to 64 steps across four pages, with a selectable length of 16, 32, 48 or 64.
- Click or drag to paint steps, with a moving playhead.
- An accent track (`ACC`) for punchier hits.
- Copy and paste 16-step pages, or clear the whole pattern.
- Mute and solo buttons for each track, shared with the mixer.
- Follows the DAW's tempo and transport, or runs on its own clock (40 to 240 BPM).

### Mixer (`MIXER`)

- Eight channel strips with fader, pan, mute and solo, plus a master fader.
- Live level meters for every channel and the master, with a near-clipping indicator.

### Effects (`FX RACK`)

- **Routing matrix:** send each voice to drive, delay and reverb independently, for example to keep the kick dry while the hats get delay.
- **Overdrive:** warm saturation with tone and mix controls.
- **Stereo delay:** tempo-synced from 1/32 to 1/2, with a ping-pong mode.
- **Plate reverb:** Dattorro-style, with room and hall modes.
- **Master filter:** resonant low-pass or high-pass, at 12 or 24 dB.

### Settings (`SETTINGS`)

- **Chassis:** Graphite, JP-8000 Blue, Classic Silver (default) and SH-101 Red.
- **LED colour:** Neon Violet (default), Electric Blue, TR Red, Sunset Yellow, Amber CRT, Acid Green, Cyber Teal, Hot Pink, Trans Pride and White.
- **Accent track colour:** Orange, Yellow, Red, White or Purple.
- **12-bit sampler crunch:** 26.04 kHz SP-1200-style aliasing and grit.
- **Presets:** save and load your settings and full 64-step pattern as `.simple606` files.

## Installation

Pre-compiled binaries for Linux, Windows and macOS are built by GitHub Actions. Download them from [Releases](https://github.com/Fadedlimes/Simple606/releases), or from [Actions](https://github.com/Fadedlimes/Simple606/actions) for the latest builds.

| System  | Install |
|---------|---------|
| Linux   | Copy `Simple 606.vst3` into `~/.vst3/`, or run `./Simple\ 606`. |
| Windows | Copy `Simple 606.vst3` into `C:\Program Files\Common Files\VST3\`, or run `Simple 606.exe`. |
| macOS   | Copy `Simple 606.vst3` into `/Library/Audio/Plug-Ins/VST3/`, or run `Simple 606.app`. |

## Building from source

What you'll need:

- CMake 3.22 or newer
- A C++17 compiler (GCC, Clang or MSVC)
- On Linux, the usual JUCE audio and X11 development libraries

```bash
git clone https://github.com/Fadedlimes/Simple606.git
cd Simple606

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Credits

- Drum synthesis: [606-Inspired-Synth-Drums](https://github.com/analogcode/606-Inspired-Synth-Drums) by Matthew Fecher
- Interface kit: S-116 UI, included in `external/s116-ui`
- Fonts: Barlow Condensed and Share Tech Mono, under the SIL Open Font License (see `external/s116-ui/fonts`)
