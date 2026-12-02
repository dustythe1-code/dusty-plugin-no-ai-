# dustyiscool1 - 808 shaper plugin (calm to destroyed)

Original plugin in the same category as the one in your video: it takes an 808 (or any bass) and
makes it thicker, dirtier or more aggressive without losing the sub.

## Controls
| Knob | What it does |
|---|---|
| **Mood** (big slider) | One-slider macro: left = calm (clean, rounded, low-passed), right = full distortion |
| Tone / Soften / Sub Boost | Low-pass, treble roll-off, and low shelf at 60 Hz for a warmer or darker 808 |
| Drive (-12..+24 dB) | Level into the saturation/FX chain |
| Chaos | Smoothed random + envelope modulation of drive and bias (movement, growl) |
| Fat | Asymmetric tanh saturation (even + odd harmonics, thicker body) |
| Bass Guard + Guard Hz | Swaps the sub band of the processed signal back to the clean sub so the fundamental stays tight while the harmonics get wrecked |
| Mix | Dry/wet (dry is latency-aligned, mix=0 is bit-exact) |
| Output | Final gain (soft safety clip above -0.9 dBFS) |
| FX 1-5 | Series chain. Types: Fold, Attack (transient shaper), Crush (bit/sample-rate), Saturate, Clip, Ring. Each has Amount / Tone / Mix |
| Randomize / Mutate | Randomize rolls a new chain; Mutate nudges the current one |

Runs 2x oversampled; reports 23 samples of latency to the host.

## Easiest: let GitHub build it for you (no Visual Studio needed)
1. Create a free GitHub repo and upload this folder (keep the `.github` folder).
2. Open the **Actions** tab -> *Build dustyiscool1 (Windows VST3)* -> it runs on push (or click *Run workflow*).
3. Download the `dustyiscool1-windows` artifact, unzip, and copy the `dustyiscool1.vst3` folder to
   `C:\Program Files\Common Files\VST3`. In FL Studio: Options -> Manage plugins -> Find installed plugins.

## Build locally (Windows / FL Studio -> VST3)
Needs CMake 3.22+, Git and Visual Studio 2022 (Desktop C++). Internet is needed once (fetches JUCE).

    cmake -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release

The VST3 ends up in `build\Grave808_artefacts\Release\VST3` (pass `-DG808_COPY=ON` and run as admin to auto-install). Rescan plugins in FL Studio.
macOS: `cmake -B build -G Xcode`, add `AU` to FORMATS in CMakeLists.txt. Linux: `cmake -B build && cmake --build build`.

## DSP test tool (no JUCE needed)
    g++ -O2 -std=c++17 -o render tools/render.cpp
    ./render in.wav out.wav drive=8 fat=0.5 guard=0.8 s1type=1 s1amt=0.6 s2type=3 s2amt=0.5

Slot types: 0 off, 1 fold, 2 attack, 3 crush, 4 saturate, 5 clip, 6 ring.

## Layout
- `src/dsp/Grave808Engine.h` - all DSP, header-only
- `src/PluginProcessor.*`, `src/PluginEditor.*` - JUCE wrapper and UI
