# Boxworks

A multi-engine VST3 instrument. One plugin, two synthesizers behind engine
tabs, plus a shared Serum-style drawable LFO system (two slots per engine,
tempo-sync, one-shot envelope mode):

- **FOGBANK** — lush pads and foghorn-style horn stabs. Three morphing
  oscillator banks with Operator-style ratio tuning and unison, fed through two
  key-tracked comb filters (positive feedback = harmonic reinforcement,
  negative feedback = the hollow "closed pipe" foghorn tone), then a TPT
  lowpass and a bus of oversampled saturation, ensemble chorus, width, reverb.
  Macros: HOLLOW / BLOOM / SPREAD / DRIFT / AIR / SAG.
- **UNDERTOW** — concentrated mono bass. Band-split architecture: a
  phase-locked pure sub lane (never stereo, never filtered above its LR4 lane
  crossover) under a morphing wavetable top lane (4 procedural table families,
  unison, click transient, 808 pitch drop, crunch drive with Soft/Clip/Fold,
  ping-pong delay, air shelf). Macros: WEIGHT / MORPH / CRUNCH / AIR / SPACE /
  SLIDE.

Built with JUCE 8.0.15. License: AGPLv3 (JUCE community license terms).
The plugin identity is unchanged from Fogbank 1.x (same VST3 class ID), so old
Live sets load into the Fogbank engine sounding identical.

## Building (Windows)

Requires VS 2022 Build Tools (with bundled CMake + Ninja) and git.

```
git clone --depth 1 --branch 8.0.15 https://github.com/juce-framework/JUCE.git libs/JUCE
"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build Fogbank_VST3 Fogbank_Standalone FogbankStress FogbankBench
```

The VST3 bundle lands in `build/Fogbank_artefacts/Release/VST3/Boxworks.vst3`;
run `install.ps1` to install (it also removes any old Fogbank.vst3 — the two
share a plugin ID and must not coexist). Validation: `FogbankStress` (all
presets x both engines x extremes, engine-switch robustness, block sizes,
state round-trips) and `FogbankBench` (wavetable alias sweeps, legato click
detection, sub mono null, one-shot LFO hold) must both pass, plus pluginval at
strictness 8.

## Factory presets

Fogbank: First Light · Init (Pure Sine) · Glass Cathedral · Hollow Choir ·
Seabed Drone · Harbor Foghorn · Brass Stab · Tugboat · Distant Horn · Signal
Lamp · Kelp Forest.
Undertow: Init Deep Clean · 808 Knock · Reese Wide · Chrome Bell Bass · Dark
Garage · Rusted Circuit · Cathedral Sub · Lazy Slider · Neuro Growl · Mariana.
The preset browser filters to the active engine; Save/Load writes
engine-scoped `.fogbank` XML preset files (old full-state files still load).
