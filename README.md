# IRQ + BitLoom — Process-Hijacking & Predictive Bytebeat Synth Suite

[![Deploy with Vercel](https://vercel.com/button)](https://vercel.com/new/clone?repository-url=https%3A%2F%2Fgithub.com%2Fnathanscott7%2Firq-synth)

Two browser-native Web Audio & Canvas synthesizers built around hijacking deterministic computer processes and bitwise arithmetic for expressive, controllable sound and visual synthesis:

- **`/` — IRQ (*Interrupt Request*)**: Dual-slot (`IRQ A` + `IRQ B` with **Cross-IRQ** `MOD` / `RING` / `XOR` routing) synthesizer featuring **11 hijacked computer-process engines** with bespoke real-time visualizers and 33 presets:
  1. **LZ77 + PNG Paeth** — Self-overlapping `.zip` dictionary backreferences as Karplus–Strong delay lines + PNG scanline predictors (`Paeth` / `Sub` / `Up`) + RLE gate
  2. **IEEE-754 FloatPun** — Integer bit-punning directly on a 32-bit float's `[Sign | Exp8 | Mantissa23]` layout (including Quake magic `0x5F3759DF` folding)
  3. **SUBLEQ 256B VM** — Self-modifying one-instruction CPU sharing a single 256-cell RAM bus for code and audio (IBNIZ-inspired 16×16 live RAM matrix)
  4. **Hilbert Stereo Curve** — 2D Hilbert, Z-Order Morton, and Gray-folded space-filling curves routed directly to Stereo `(L, R)`
  5. **Thue–Morse Rewriter** — Non-repeating `0→01, 1→10`, Rudin–Shapiro, Fibonacci Word, and Dragon Curve sample-level phase inverters
  6. **1D Cellular Automata** — Wolfram Rules `0–255` read directly as raw 8/16-bit PCM with scrolling space-time tapestry
  7. **CacheBeat L1/L2** — Set-associative CPU cache (`LRU` / `FIFO` / `Random` / `Direct-Map`) conflict misses & eviction stalls
  8. **TCP Congestion Synth** — 1–4 competing TCP flows (`Reno AIMD`, `CUBIC`, `RED`) sharing a bottleneck router queue
  9. **GC Heap Beat** — 256-slot heap running `Mark-Sweep`, `Copying`, `Generational`, or `Ref-Count` collection
  10. **BWT + MTF (`bzip2`)** — Block-sorting Burrows–Wheeler Transform + Move-To-Front coding on a live 64-byte wavetable
  11. **Memory-Bus Surfer** — Bytebeat pointer scrubbing across built-in ROMs (8×8 Font, PNG Chunks, 6502 Opcodes) or any local binary file you load

- **`/bitloom` — BitLoom**: 4-Channel stereo synced **Predictive Bytebeat Audio & Video Synthesizer** using the Bit-Plane Factorization Model (popcount-monotonic bitmask ladders, decoupled tempo/pitch clocks, Euclidean rhythms, 2D Bit-Space Morph Atlas, 5-mode Byte-Video Synth, 35+ classic & sculpted presets, live pure-integer formula compiler & sandbox).

## Shared Hardware & Musical Features
- **Automatic Alesis VI49 MIDI Support**: Auto-detects VI49 over USB Web MIDI with pre-mapped knobs (`CC 20–31`), 16 velocity pads (`Notes 36–51`), 49 keys, Pitch/Mod wheels, Sustain Pedal (`CC 64`), Channel Aftertouch (`0xD0`), and Transport (`CC 114–119` & MMC).
- **Microtonal & Scala (`.scl`) Tuning**: Built-in 12-TET modes + 5-Limit Just Intonation, 19-EDO, 22-EDO, 31-EDO, Bohlen–Pierce (13-ED3 tritave), Slendro, Pelog, Maqam Rast, plus `.scl` file import and adaptive isomorphic microtonal keyboard.
- **Global Tempo & Ableton Link**: Tap Tempo, multi-tab Browser Link (`BroadcastChannel`), Web MIDI Clock (`0xF8`/`0xFA`/`0xFC`), and optional local Node.js Ableton Link WebSocket bridge (`link-bridge.js`).
- **Stereo 16-Bit WAV Export** & **Dark / Light Theme** support.

## Local Development
```bash
npm run dev
# Open http://localhost:3000 (IRQ) and http://localhost:3000/bitloom (BitLoom)
```

## Optional Desktop Ableton Link Bridge
```bash
npm install abletonlink ws
npm run link-bridge
```
Then open the **Link** panel in the app and click **Connect Bridge** (`ws://localhost:20880`).

## Native macOS Standalone App & DAW Plugins (AU / VST3 / AUv3)
A native C++20 + JUCE 8 port of **IRQ** lives in [`native/`](native/README.md) with automatic Universal Binary (`arm64` + `x86_64`) `.dmg` builds in GitHub Actions (`.github/workflows/build-macos.yml`).
- Includes `IRQ.app` (Standalone + embedded AUv3), `IRQ.component` (Audio Unit for Logic Pro / GarageBand / Ableton Live), and `IRQ.vst3` (VST3).
- Full DAW parameter automation, Host Tempo Sync, CoreMIDI + automatic Alesis VI49 mapping, persistent Scala `.scl` tuning, custom binary ROM loading, and Stereo WAV export.

