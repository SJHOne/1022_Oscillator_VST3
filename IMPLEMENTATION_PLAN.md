# 1022 Oscillator VST3: implementation plan

**Status:** approved and built 2026-12-25, version 0.2.2, on GitHub. Steps 1 and 3 to 7 done, and Stephen reports that it "works really well in cubase" (2026-12-25); both plugins pass pluginval at strictness 10. Later that day it was found ignoring the MIDI keyboard. The instrument answered in every test; the FX version ignored keys by default, so 0.1.1 lets keys turn its dial and adds a MIDI lamp. The instrument was the one in use, so that was not the cause. 0.1.2 stops telling hosts that it falls silent without input, which could let a host suspend it; that setting is off in the Cubase here, so this was not the cause either. Stephen then reported it working; **the cause was never found.** If it returns, look at the MIDI lamp first. **Not separately confirmed:** side-chains into the instrument (step 2), reopening a saved song, and two exports matching. Step 8: presets, README and release script written, no release made; the script is untested. Step 9 not started.
**Written:** 2026-12-25
**Related:** `E:\Claude\Ideas\radiophonic-workshop-studio.md` (phase 10), `E:\Claude\CrystalPalace` (the pattern to follow), `E:\Claude\RadiophonicStudio\dsp\Sources.h` (the existing Wobbulator)

## Verdict
**Yes, and it is a small project.** One sine voice, no samples, and most of the plumbing already exists in Crystal Palace. The work is in the behaviour of the wobble, the compressor and a good large dial.

This replaces the phase 10 recommendation to finish the Studio's own Wobbulator *instead of* making a VST. The new engine can later be copied into the Studio, as Crystal Palace's was.

## What the real one does
From the Brüel & Kjær instruction manual [1]; page numbers are the printed ones.

- **Principle:** a fixed 120 kHz oscillator is mixed with one variable from 120 down to 100 kHz. The difference is the tone (p. 6, 8).
- **Main dial:** logarithmic, 20 to 20,000 c/s in one turn of the scale (p. 5). Accuracy 1% ± 1 c/s (p. 54).
- **Increment:** -50 to +50 c/s added to any setting, so it can reach zero (p. 6).
- **Modulation:** a **saw-tooth**, at 1, 1.6, 2.5, 4, 6.3, 10, 16 or 25 c/s (p. 6).
- **Deviation:** 0, 10, 16, 25, 40, 63, 100, 160 or 250 c/s either way (panel, p. 13).
- **External modulation:** about 3.5 V gives ± 250 c/s. The saw-tooth is then off (p. 6).
- **Oscillator Stop:** a "noiseless switch", made for reverberation tests (p. 6-7).
- **Compressor:** an outside signal turns the tone down, by up to 50 dB (p. 8; the specification on p. 54 says regulation up to 45 dB). It acts on the average of the full-wave rectified signal, at 30, 100, 300 or 1000 dB/s (p. 8).
- **Compressor curve:** no effect up to roughly 0.4-0.5 V, then a steep fall (fig. 1.2, p. 7). Switching it in raises the 120 kHz level by about 10 dB (p. 8).
- **Automatic scanning:** a magnetic clutch lets an outside motor turn the dial. The clutch slips, so it can still be turned by hand (p. 5). Outside the scale the tone can be blocked (p. 9).
- **Attenuator:** 10 dB steps, with a continuous Output Level as well (p. 11, 54).
- **Distortion at the attenuator:** 1.0% at 20 c/s, 0.1% at 200 and 2,000, 0.7% at 20,000. Hum and noise 70 dB down (p. 54).

**Doubt:** The Workshop's own "Wobbulator" may have been a larger B&K, not exactly a 1022. Describe the plugin as modelled on the 1022, not as the Workshop's actual unit.

## Differences from the Studio's Wobbulator
1. **Shape:** ours is a sine; the real one is a saw-tooth.
2. **Passing through zero:** ours stops at 1 c/s. In a beat oscillator the difference should carry on through zero and rise again. With the dial at 100 and deviation at 250, the tone would swing from 350 down to 0 and back up to 150. This follows from the principle; the manual does not describe it.
3. **Missing:** increment below 20 c/s, external modulation, compressor, Stop, meter, keyboard.

## Design

### Form
- JUCE 9.0.7, C++17, CMake, static runtime, 64-bit Windows, as Crystal Palace.
- **Two VST3s from one source**, as the Studio already does:
  - **1022 Oscillator**, an instrument played by MIDI.
  - **1022 Oscillator FX**, an effect. The track's sound drives external modulation or the compressor.
- The instrument also gets optional **Ext. Mod.** and **Compressor** side-chain inputs. Not every host feeds side-chains to instruments, which is why the effect version exists.
- Mono source, delivered equally to a stereo output. No reported delay.

### Signal flow
    keyboard / dial / scan -> glide -> + increment -> + deviation x (saw or Ext. Mod.) -> phase -> sine + harmonics
                                                                                                       |
    Compressor input -> rectify, average -> speed limit -> gain reduction ------------------------------> x
                                                                                                       |
                                          Stop / key gate -> Output Level -> Attenuator -> meter -> out

### Engine rules
- **Do not simulate 120 kHz.** Calculate the difference directly, in double precision, with a signed frequency so that it passes through zero.
- **Distortion:** add small second and third harmonics from a table fitted to p. 54, leaving out any above half the sample rate. This avoids aliasing without oversampling. The split between harmonics is not documented: a guess, set by ear.
- **Saw-tooth direction** is not stated. Offer Up and Down; look for the answer in the service manual [2].
- **Compressor:** gain moves towards its target at a fixed number of dB per second, with the curve of fig. 1.2.
- **Stop and key gate:** a short smooth ramp, about 5 ms to start with, adjustable for reverberation-style cut-offs.
- **Hum and noise** at -70 dB, switchable, off by default.
- Results must not depend on audio block size, and two renders must match.

### Extensions, marked as such on the panel
- **Keyboard:** a key turns the dial to its note. Last note wins; hold or gate; pitch bend; adjustable glide "as if turned by hand".
- Deviation stays in **cycles**, so the wobble is deep on low notes and slight on high ones, as on the original. A **Follow the note** switch makes it a constant musical interval instead.
- **Wobble shape:** saw up, saw down, sine, triangle. Saw is the default.
- **Wobble rate:** the eight panel steps, plus a free or tempo-locked setting.
- **Scan motor:** built in, with speed, direction, and once / repeat / there-and-back.

### Controls
- **Automated parameters:** dial, increment, modulation frequency and source, deviation, shape, scan on / time / mode, stop, compressor speed and voltage, output level, attenuator, glide, gate time, keyboard mode, follow the note, 1000 c/s reference.
- **Left off:** power switch, matching impedance, mains-frequency calibration and scale alignment.
- **Safe level:** 0 dB on the attenuator must not exceed full scale. Start at -20 dB.

### Window
- Laid out after fig. 2.1: meter at the top, the large round dial in the centre, black knobs along the bottom.
- The dial turns with mouse, wheel (fine: Shift, for the 5-to-1 vernier) or a typed frequency. A second faint pointer shows the wobble.
- Resizable, drawn in code first; Blender artwork added in 0.2.0 at Stephen's request: aluminium plates and screws. The knobs were aluminium at first; since 0.2.1 they are black Bakelite with a white mark, which Stephen judged more authentic. Each thing is drawn once. The increment scale is only on the dial, as in Fig. 2.1 of the manual, and the red hand shows only while the tone is away from the pointer.
- Our own name and lettering: no Brüel & Kjær name or globe badge on the panel. The manual and photo are for looking only, never bundled.

## Files
    1022 Oscillator/
      CMakeLists.txt  README.md  LICENSE  NOTICE  .gitignore
      dsp/      Bfo.h  Wobble.h  Compressor.h  Scan.h  Engine.h     (no JUCE)
      plugin/   Processor.*  Editor.*  Dial.*  Meter.*
      tests/    dsp_tests.cpp  host_test.cpp  ui_snapshot.cpp
      release/  script, notes and Read me

Starting points: CMake, tests, state handling and release script from Crystal Palace; the keys-and-effect pair from the Studio's `CMakeLists.txt`. It gets its own plugin codes, fixed before the first release, because changing them later breaks saved songs.

## Steps
1. **Skeleton.** Both plugins build and make a steady tone. *Done when:* both pass pluginval at strictness 10 and load in Cubase.
2. **Side-chain trial in Cubase.** *Done when:* we know whether Cubase 14 feeds side-chains to the instrument. If not, the instrument loses those inputs and the effect keeps them.
3. **Oscillator, dial and increment.** *Done when:* pitch is within 0.01 c/s at 44.1, 48 and 96 kHz, sweeps have no clicks, and distortion matches p. 54 within 20%.
4. **Wobble.** *Done when:* all rate and deviation steps measure correctly, and the 100 ± 250 case passes through zero smoothly.
5. **Keyboard, glide, Stop, scan.** *Done when:* a science fiction alarm can be played and automated, with no clicks on fast notes.
6. **External modulation and compressor.** *Done when:* full input gives ± 250 c/s, the four speeds measure correctly, and a drum loop ducks the tone.
7. **Window.** *Done when:* everything works by mouse, and it is sharp at 100%, 150% and 200% scaling.
8. **Presets and release.** Alarm, room warble, slow sweep, zero-beat clicks, voice-ducked tone. README, licence, installer zip as a draft release. *Done when:* a Cubase song reopens correctly and two exports are identical.
9. **Done 2026-12-25: back into the Studio** (`dsp/bfo` there; keys, compressor and outside modulation are not wired up). Copy `dsp/` in and finish phase 10. Existing projects must keep the sine wobble and the 1 c/s floor, so they sound the same.

**First usable version:** steps 1, 3, 4 and 5 with a plain window.

## Risks
- **Side-chains into instruments** (step 2). The effect version is the way round it.
- **Bare tones are harsh.** Hence the safe starting level and the gate on every start and stop.
- **Name.** "1022" is a model number of a company that still trades. Fine for personal use; check before a public release.

## Questions for Stephen
1. **Instrument and effect both**, or instrument only? Plan assumes both.
2. **Licence:** AGPLv3 with attribution, as Crystal Palace? Plan assumes yes.
3. **Public name:** "1022 Oscillator", or something of our own such as "Wobbulator"? A different plugin called Wobbulator already exists [4].

## Sources
1. *Beat Frequency Oscillator Type 1022*, instruction manual. Read: p. 5-16, 53 and 54. The specification continues on p. 55, not read. https://peel.dk/Bruel&Kjaer/
2. 1022 service manual, valve and transistor versions, same page. Not read (too large for the fetch tool).
3. Wikidelia, *Wobbulator* - https://wikidelia.net/wiki/B_%26_K
4. SPC Plugins Wobbulator, a ring modulator (search summary only) - https://www.kvraudio.com/product/wobbulator-by-spc-plugins
5. Panel drawing: `E:\Claude\Radiophonic\Maida Vale\Oscillator Beat Frequency 1022.jpg`
