# IRQ Native macOS App & DAW Plugins (Standalone / AU / VST3 / AUv3)

Native C++20 + JUCE 8 build of **IRQ (*Interrupt Request*)** — ready for **macOS Standalone**, **Logic Pro / GarageBand (AU & AUv3)**, and **Ableton Live / Bitwig / Reaper (VST3 & AU)**.

## Features
- **All 11 Process-Hijacking DSP Engines** ported to lock-free, zero-allocation C++20:
  `LZ77 + PNG Paeth`, `IEEE-754 FloatPun`, `SUBLEQ 256B VM`, `Hilbert Stereo Curve`, `Thue–Morse Rewriter`, `1D Cellular Automata`, `CacheBeat L1/L2`, `TCP Congestion Synth`, `GC Heap Beat`, `BWT + MTF`, and `Memory-Bus Surfer` (built-in ROMs + load any binary file).
- **Dual-Slot Architecture (`IRQ A` + `IRQ B`)** with **Cross-IRQ** (`MOD` / `RING` / `XOR`) routing and full DAW parameter automation (`APVTS`).
- **All 11 Bespoke Real-Time Visualizers** + live stereo oscilloscope & peak meters.
- **DAW Host Tempo Sync** (`AudioPlayHead` BPM & PPQ beat position) + Tap Tempo + MIDI Clock (`0xF8`/`0xFA`/`0xFC`).
- **Automatic Alesis VI49 CoreMIDI Support** (Knobs `CC 20–31`, 16 Pads `Notes 36–51`, Sustain `CC 64`, Mod Wheel `CC 1`, Aftertouch, Pitch Bend, Transport `CC 118–119` & MMC).
- **Microtonal & Scala (`.scl`) Tuning** persisted directly inside your DAW session state + adaptive virtual/QWERTY keyboard.
- **Stereo 16-bit WAV Export** directly from Standalone or DAW plugin.

## Option 1: Download Pre-Built macOS `.dmg` from GitHub Actions
Every push to `main` runs the **`Build macOS App & Plugins`** workflow in GitHub Actions (Apple Silicon + Intel Universal Binary) and uploads **`IRQ-Synth-macOS.dmg`**.

Inside the `.dmg`:
- `IRQ.app` — Drag to `/Applications` (includes embedded **AUv3** extension)
- `Plugins/IRQ.component` — Audio Unit v2 for Logic Pro, GarageBand, Ableton Live (`~/Library/Audio/Plug-Ins/Components/`)
- `Plugins/IRQ.vst3` — VST3 for Ableton Live, Reaper, Bitwig, Cubase (`~/Library/Audio/Plug-Ins/VST3/`)
- `Install Plugins.command` — Double-click to install both AU & VST3 into your user plug-in folders automatically

> Because CI builds are ad-hoc signed (not Apple-notarized), macOS Gatekeeper may ask you to allow the app on first open — right-click `IRQ.app` → **Open**, or run `xattr -dr com.apple.quarantine /Applications/IRQ.app`.

## Option 2: Build Locally on macOS
Requires Xcode Command Line Tools (`xcode-select --install`) and CMake (`brew install cmake`).

```bash
cd native
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j
```

Built outputs appear under `native/build/IRQ_artefacts/Release/`:
- `Standalone/IRQ.app`
- `AU/IRQ.component`
- `VST3/IRQ.vst3`
- `AUv3/IRQ.appex`

To build a Universal Binary (`arm64` + `x86_64`) on macOS:
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release -j
```

## Run C++20 DSP Unit Tests (macOS / Linux)
```bash
cmake -B build-tests -DIRQ_BUILD_PLUGIN=OFF -DIRQ_BUILD_TESTS=ON
cmake --build build-tests -j
ctest --test-dir build-tests --output-on-failure
```
