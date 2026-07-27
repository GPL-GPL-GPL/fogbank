# Fogbank

A VST3 synthesizer for lush pads and foghorn-style horn stabs. Three morphing
oscillator banks with Operator-style ratio tuning and unison, fed through two
key-tracked comb filters (positive feedback = harmonic reinforcement, negative
feedback = the hollow "closed pipe" foghorn tone), then a TPT lowpass, and a
global chain of oversampled saturation, Solina-style ensemble chorus, width,
and reverb. Six macro knobs (HOLLOW / BLOOM / SPREAD / DRIFT / AIR / SAG) drive
the whole instrument for fast sound design.

Built with JUCE 8.0.15. License: AGPLv3 (JUCE community license terms).

## Building (Windows)

Requires VS 2022 Build Tools (with bundled CMake + Ninja) and git.

```
git clone --depth 1 --branch 8.0.15 https://github.com/juce-framework/JUCE.git libs/JUCE
"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build Fogbank_VST3 Fogbank_Standalone
```

The VST3 bundle lands in `build/Fogbank_artefacts/Release/VST3/Fogbank.vst3`.
Copy it to `C:\Program Files\Common Files\VST3` and rescan plug-ins in your DAW
(Ableton Live: Preferences → Plug-Ins → Rescan). The Standalone build in
`build/Fogbank_artefacts/Release/Standalone` is handy for quick auditioning.

## Factory presets

First Light (default warm pad) · Glass Cathedral · Hollow Choir · Undertow
Drone · Harbor Foghorn · Brass Stab · Tugboat · Distant Horn · Signal Lamp ·
Kelp Forest — the preset bar is at the top of the UI; Save/Load writes
`.fogbank` XML preset files.
