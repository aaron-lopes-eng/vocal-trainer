# Vocal Trainer

A native Windows **C++20 + JUCE 8** vocal training application designed for singers who want structured warm-ups and real-time scrolling pitch feedback—built on `juce::AudioProcessor` so the exact same codebase runs as a **Standalone Windows app** and can compile as a **Reaper VST3** plugin (pre-FX before your vocal chain).

## Features

- **Real-Time Pitch Visualizer (60fps Piano Roll):**
  - McLeod Pitch Method (MPM / NSDF) pitch detection with parabolic interpolation, zero-phase smoothing, RMS noise gate, clarity gate, and 3-frame median smoothing (sub-cent accuracy from `A2` to `C6`).
  - Continuous pitch curve colored dynamically by intonation error (±15¢ green sweet spot), live note/Hz/cents bar, mic input & gate meter, and configurable **Passaggio (P1 / P2)** markers.
  - Interactive vertical piano strip—click or drag keys for instant reference pitches.
- **Duration-Tiered Warm-Up Routines (Jacobs-Style):**
  - **5 Min — Quick Warm-Up**
  - **10 Min — Daily Warm-Up** *(Default)*
  - **15 Min — Full Warm-Up**
  - **20 Min — Extended Warm-Up**
  - Includes 14 built-in exercises (`Hum`, `Hum -> Ah`, `Lip Trill`, `Mum`, `Goog`, `Yah`, `Gee / Nay`, `Octave Siren`, `Staccato Ha`, `Vowel Sustain`, and utility drills) with warm polyphonic piano accompaniment, root chord cues, and automatic semitone transposition across your vocal range.
- **Custom Exercise & Routine Builder:**
  - Create, duplicate, edit, and reorder custom exercises and warm-up routines (e.g., from singing lessons).
  - Saved locally as JSON in `%APPDATA%\VocalTrainer\library.json`.
- **Song Practice Tab (Local Backing Tracks + YouTube Links):**
  - Drag and drop local `WAV`/`MP3`/`FLAC`/`OGG`/`AIFF` files anywhere onto the app, or paste/drop a YouTube link (`youtube.com` / `youtu.be`) to extract and cache audio locally via `yt-dlp` + `ffmpeg`.
  - Sing along while watching your live pitch trace on the piano roll, with **A/B phrase looping**, independent **Key Transpose (`-6` to `+6` semitones)** and **Speed (`0.70x` to `1.25x`)** via Signalsmith Stretch, plus optional **Scale Grid Highlighting**.
- **Dry Vocal Recording, Take Comparison & Live Metrics:**
  - Record dry 24-bit `.wav` takes from any tab with synchronized pitch-trace playback, **Ghost Overlay** take comparison on the piano roll, one-click **Open Folder** for dragging takes into Reaper, persistent **Lesson Notes**, and live **In-Tune % / Pitch Bias / Vibrato (Hz & ±cents)** metrics.
- **Multi-Language Support (`en-US` & `pt-BR`):**
  - Automatically detects your OS language by default (`Auto`) with a live language switcher in the top bar for **English (US)** and **Português (Brasil)**.
- **Audio Interface & Reaper-Ready Routing:**
  - Select input channel (`L+R`, `Ch 1`, `Ch 2`), input noise gate, piano volume, and dry monitor toggle in standalone mode.
  - When built as a VST3 (`-WithVST3`), passes dry mic audio straight through pre-FX to downstream plugins (e.g., Neural DSP Mantra, iZotope Nectar).

## Keyboard Shortcuts

- `Space` — Play / Pause
- `R` — Repeat current key
- `[` / `]` — Step key down / up by semitone
- `Scroll` — Pan piano roll vertically
- `Ctrl + Scroll` — Zoom piano roll
- `Esc` — Close Customize editor

## Building on Windows

### Prerequisites
- Visual Studio 2022 (or VS 2022 Build Tools with C++ Desktop workload + Windows 10/11 SDK)
- CMake 3.22+, Ninja, Git

### Build & Run
```powershell
# Build Release standalone app and run unit tests
.\build.ps1 -Config Release -RunTests

# Launch standalone app
.\build.ps1 -Config Release -RunApp

# Also build the VST3 plugin target alongside Standalone
.\build.ps1 -Config Release -WithVST3
```
JUCE 8 is fetched automatically via CMake `FetchContent` on the first build.
