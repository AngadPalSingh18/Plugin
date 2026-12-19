# Plugin
A IR loader for blending

## Mic Blend Cab

A JUCE cab plugin (VST3 / AU / Standalone) that gives IR libraries such as York Audio Libra
Neural DSP-style controls. Put it after NAM in your chain.

### How it works

Six IR slots, loaded by you (the plugin ships no IRs):

| Slot | Role |
|------|------|
| Center, Cap Edge 1, Cap Edge 2, Cone, Cone Edge | Close captures, ordered from dust-cap centre out to the cone edge |
| Room / Rear | Distance capture |

| Control | What it does |
|---------|--------------|
| Mic A Pos / Mic B Pos | Sweep each "mic" continuously across the 5 close captures (0 = Center ... 4 = Cone Edge). Adjacent IRs are crossfaded. |
| Blend | Mix between Mic A and Mic B |
| Distance | Brings in the Room/Rear capture and pulls the close mics back slightly |
| Low Cut / High Cut | 12 dB/oct filters after the IR mix |
| Output | Trim (IRs are not normalised, so level depends on your captures) |

IR paths are saved with the preset/session and reloaded automatically.

### Build

Pushing to GitHub runs the **Build plugin** workflow (Actions tab), which builds Windows, macOS and
Linux versions and attaches them to the run as downloadable artifacts.

To build locally you need CMake 3.22+ and a C++17 compiler:

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

JUCE is fetched automatically. Built plugins appear under `build/MicBlendCab_artefacts/Release/`.
JUCE is dual-licensed (AGPLv3 / commercial), which matters if you distribute the plugin.

### Notes

- Mixing captures of the same speaker can cause comb filtering where IRs are not time-aligned.
  If a position blend sounds phasey, use IRs that share the same alignment, or add a small
  per-slot delay.
- Each active slot runs its own convolution, so CPU scales with how many positions are in play.
- macOS builds are unsigned; right-click the plugin and choose Open the first time.
