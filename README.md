# Grawmatonic 1.0

**[Download for Windows (free)](https://github.com/Flourishnoursa/Grawmatonic/releases/latest/download/Grawmatonic-Windows-x64.zip)** · Made by [Sawdat](https://soundcloud.com/sawdat)

Vinyl-style detune plugin (VST3, Windows 64-bit) with saturation, color and a
scale filter that removes out-of-key notes without retuning anything.

## Build on Windows (one time setup, ~30-60 min)

1. Install **Visual Studio 2022 Community** (free). In the installer tick
   **"Desktop development with C++"**. This also installs CMake.
2. Unzip this folder somewhere simple, e.g. `C:\dev\Grawmatonic`.
3. Double-click **`build_windows.bat`**.
   - The first build downloads JUCE (the audio framework, ~100 MB) and takes
     5-15 minutes. Later builds take under a minute.
4. When it says `BUILD OK`, the plugin is at:
   `build\Grawmatonic_artefacts\Release\VST3\Grawmatonic.vst3`
5. Copy that whole `Grawmatonic.vst3` folder to
   `C:\Program Files\Common Files\VST3\`
   then rescan plugins in your DAW (FL Studio, Ableton, Reaper...).

There is also a standalone app for quick testing without a DAW:
`build\Grawmatonic_artefacts\Release\Standalone\Grawmatonic.exe`

If the build fails, copy the **first** lines that contain `error` and send
them to me.

## Controls

| Control | What it does |
|---|---|
| 33 / 45 | Record speed. Sets how often the "bump" happens (0.55 or 0.75 per second). |
| ACTIVE / BYPASS | Bypass (smooth, keeps timing). |
| WOW | Slow, smooth pitch drift (up to about +/-30 cents). |
| DRIFT | Makes the wow wander in speed and depth, and adds a slow random pitch walk. |
| BUMP | One small pitch bump per record rotation, plus light flutter. |
| SATURATE | Warm soft clipping. |
| COLOR | Aged vinyl tone: thinner lows, softer highs, slight mid push. |
| MIX | Dry/wet. Around 50 % gives a chorus-like doubled sound. |
| KEY FILTER switch | Turns the scale filter on/off (blue = on, crimson = off). |
| Key / Scale boxes | Quick presets that set the 12 note buttons. |
| Note buttons | Click to keep/remove each note (all octaves). |
| TOLERANCE | How far (cents) sound may sit from a kept note and still pass. Raise it if the wobble gets eaten by the filter. |
| STRENGTH | How much out-of-key sound is removed (100 % = fully). |

## Good to know

- The pitch wobble always swings evenly around the original pitch, so the
  track stays in its key on average.
- Latency is about 135 ms at 48 kHz (40 ms wobble + 4096-sample filter). Your
  DAW compensates automatically; it's only noticeable when playing live
  through the plugin.
- The scale filter leaves everything below ~150-300 Hz untouched: low notes
  are too close together to separate cleanly.
- Instruments' overtones that fall outside the key get removed too, so heavy
  settings can sound hollow or glassy. Lower STRENGTH or raise TOLERANCE.

## Files

- `Source/VinylDSP.*` - wow / drift / bump, saturation, color
- `Source/ScaleFilter.*` - the key filter (FFT based)
- `Source/PluginProcessor.*` - parameters and signal flow
- `Source/PluginEditor.*` - the HUD interface (black, blue / crimson / green line style)
- `Resources/Barlow-*.ttf` - Barlow font (SIL Open Font License, see `Resources/OFL-Barlow.txt`)
