# 1022 Oscillator VST3

![The window: an aluminium panel with a large frequency dial, a meter and black Bakelite knobs](manual/images/window.jpg)

A beat frequency oscillator, modelled on the Brüel & Kjær Type 1022 from its instruction manual. Two plugins from one source:
- **1022 Oscillator**, an instrument played from the keyboard, with optional side-chains for Ext. Mod. and the compressor.
- **1022 Oscillator FX**, an effect. The track's own sound goes to both of those sockets.

Not made or endorsed by Brüel & Kjær or the BBC.

The manual is [1022 Oscillator Manual.pdf](<manual/1022 Oscillator Manual.pdf>).

## Code
- `dsp/` the oscillator, plain C++17, no JUCE
- `plugin/` JUCE 9 plugins and window
- `art/` the metalwork: `render.py` models and renders it in Blender, `pack.py` gathers it into `art/images`, which is built in (`plugin/Art.h`). Everything that never moves is one picture; each moving part is one picture or one sheet, shared by all the controls like it.
  Blender is needed only to change it: `blender -b --factory-startup -P art/render.py -- build/art`, then `python art/pack.py build/art` (needs Pillow)
- `tests/` oscillator tests, VST3 host test, window test and snapshot
- `manual/` the manual: words in `manual.html`, made into the PDF by `build.py` (needs Pillow, pypdf, and Chrome or Edge). For a new picture, `ui_snapshot build/manual/window.png 2`, then `python manual/build.py build/manual`
- `release/` the release script and the words that go with it

## Building
As Crystal Palace: Visual Studio 2022 C++ tools with CMake. The first build downloads JUCE 9.0.7.

    cmake -S . -B build/full -G "Visual Studio 17 2022" -A x64
    cmake --build build/full --config Release --parallel
    ctest --test-dir build/full -C Release -j4 --output-on-failure

Or `sh tests/check.sh` in Git Bash: every check at once, pluginval too, with pictures of the window in `build/checks`.

To use a copy of JUCE that is already here, add `-DFETCHCONTENT_SOURCE_DIR_JUCE=E:/Claude/CrystalPalace/build/full/_deps/juce-src` to the first line.
The plugins are in `build/full/Osc1022_artefacts/Release/VST3` and `build/full/Osc1022FX_artefacts/Release/VST3`. Both should pass pluginval at strictness 10; unpack it in `tools/pluginval`, which is not in git.

## Choices the manual does not settle
- Which way the saw-tooth runs: both are offered, up is the default.
- How distortion divides between harmonics, and noise between hum and hiss. The totals are from the manual.
- That the tone passes through zero and rises again when the wobble is wider than the dial setting. This follows from how a beat oscillator works.
- Full scale at the inputs counts as full deviation, and as 1 volt at the compressor.
- Left out: the 10 dB rise when the compressor is switched in, impedance matching and mains calibration.

## Still to try
- In Cubase: whether side-chains reach the instrument, saving and reopening a song, and two exports matching.
- By ear: the wobble shapes, the glide, and the presets.
