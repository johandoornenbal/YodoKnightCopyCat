# YodoKnightCopyCat

A stereo VST3 wrapper for the installed [Knightcat](https://github.com/knightsnare/knightcat) tape echo. It embeds Knightcat’s live editor and passes audio to Knightcat’s own DSP. A side panel adds YODO’s learned LUFS matching and blind comparison.

## Install on an Apple Silicon Mac

The installer reuses a compatible Knightcat VST3 from the standard user or system folders. On a fresh setup, it builds the original Knightcat VST3 from a pinned upstream revision and installs it beside YodoKnightCopyCat.

Close REAPER or your DAW before installing. With Xcode Command Line Tools and CMake 3.22+ installed, open a native Apple Silicon terminal:

```bash
git clone https://github.com/johandoornenbal/YodoKnightCopyCat.git
cd YodoKnightCopyCat
bash scripts/build-sign-install-mac.sh
```

The installer builds and tests the wrapper, then ad-hoc signs and verifies the bundles before installing them to `~/Library/Audio/Plug-Ins/VST3`. Building Knightcat requires Git and internet access. Rescan plugins or reopen the DAW when installation finishes.

If you have a prebuilt wrapper bundle, use `bash scripts/build-sign-install-mac.sh --install-only "/path/to/YodoKnightCopyCat.vst3"`. This also builds and installs Knightcat if needed. Run the installer with `--help` for path overrides. If you install to a nonstandard folder, use **Locate Knightcat…** in the wrapper.

## Compare settings

1. Insert **YodoKnightCopyCat**. Dial in Knightcat settings and click **Save A**. Repeat for **B** and optionally **C**. Use **A**, **B** and **C** to recall the snapshots.
2. Loop a representative section. Click **Learn A**, play at least three seconds of audible material and click **Finish Learning**, or let the measurement finish automatically. Repeat for the other slots using the same passage and playback level. Saving over a slot clears its previous LUFS reading.
3. **LUFS Match** attenuates learned snapshots to the quietest measured slot, up to 24 dB. The measurement is taken from Knightcat’s output before this gain adjustment. **Listen to Original** passes the latency-aligned input for a quick check.
4. Save at least two slots and click **Blind Compare**. The wrapper hides the editor and randomizes the saved slots into **1**, **2** and, when three slots are saved, **3**. Each number maps to a different slot for the duration of the trial. **Reveal** highlights the selected slot. Close any separate Knightcat windows before starting.

![Blind Compare with three numbered choices and a Reveal button](docs/blind-compare.png)

*Blind Compare with three saved slots.*

The DAW project saves the current Knightcat settings, snapshots and their LUFS readings. Keep Knightcat installed to reopen that state. If the bundle moves, use **Locate Knightcat…** to reconnect it. If Knightcat is unavailable, the wrapper passes audio through while retaining the saved data.

## Verification and attribution

`ctest --output-on-failure` in the build directory runs the loudness, state, editor and comparison tests. For an integration smoke test, run `plugin_checks "/absolute/path/to/Knightcat.vst3"` to load a separately built Knightcat and exercise its embedded editor and blind switching.

The wrapper reuses the hosting and comparison code from [YodoPluginWrap](https://github.com/johandoornenbal/YodoPluginWrap/tree/79b50d2c3e9d4f6fbfe15399dbff6d6c69b0e39e). Knightcat is developed by Knightsnare and distributed separately under its [source and artwork licenses](https://github.com/knightsnare/knightcat#licence). JUCE is licensed under AGPLv3 or commercial terms. The libebur128 test reference retains its [MIT license](third_party/libebur128/LICENSE).
