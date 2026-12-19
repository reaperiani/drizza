# Drizza

[Official website — beta downloads and visual guide](https://www.glstudio.eu/drizza/) · [Video walkthrough (Italian)](https://youtu.be/cQt11pMCh0A)

Measure your room with a measurement microphone, export a correction profile, and load it in your DAW.

![Drizza visual guide cover, showing two speakers and a measurement microphone at the listening position](docs/images/drizza-visual-guide.png)

- `drizza`: VST3 zero-latency parametric EQ that loads a text JSON profile.
- `Drizza Calibrator`: standalone + VST3 calibration tool that exports filtered brown noise WAV, `drizza-profile.json`, Equalizer APO TXT, and VoiceMeeter BUSEQ XML.

Windows is the reference platform. The macOS build and audio behavior have not been verified. This repository does not build an Audio Unit (AU) target.

## Build

```powershell
cmake -S . -B build
cmake --build build --config Release
```

JUCE is fetched automatically with CMake FetchContent. On Windows, ASIO is optional. Set `-DDRIZZA_ASIO_SDK_DIR=<path>` at configure time to use a local Steinberg ASIO SDK; without the SDK, the standalone app uses WASAPI or DirectSound.

On Windows, the build copies VST3 bundles to the system VST3 folder after compilation. If that step fails with a permission error, close any plugin host that may be using the bundles and check write access to the destination.

## Defaults

- Vendor: `reaperiani`
- Correction range: 25 Hz - 18 kHz
- 16 fixed logarithmic bands per channel
- Max EQ intervention: +/-24 dB
- Auto gain safety margin: 1 dB, scaled by Amount
- Output trim: -24 dB / +12 dB
- Brown noise WAV: stereo, 30 s, -12 dBFS peak, 200 ms fade, HPF 25 Hz / LPF 18 kHz

## Workflow

![Drizza Calibrator standalone app with measurement controls and export buttons](docs/images/drizza-calibrator.png)

1. Open `Drizza Calibrator` standalone or VST3.
2. Select ASIO/WASAPI devices from the JUCE standalone audio settings when using the standalone app.
3. Run the 5 second countdown and learn pass while moving the measurement microphone slowly.
4. Export `Documents/reaperiani/drizza/drizza-profile.json`.
5. Load that JSON from the `drizza` VST3 with `Load Profile`.

The calibrator can also export `drizza-brown-noise-30s.wav` for external playback from a DAW/player. In that case enable `External playback` before learn.
External EQ exports use the same nonlinear Amount mapping as the plugin at displayed `100%`.

## Current Implementation Notes

- Calibrator measurement uses a fixed 16-band spectral estimate and generates a flat-target inverse profile from brown-noise playback; each band is estimated from averaged log-spaced probes to avoid overreacting to random noise at one frequency.
- Stereo default measures both speakers together and writes a linked profile to both channels.
- `Left then Right` splits the learn window in half and emits brown noise first on left, then on right.
- If the audio driver exposes inputs as pairs like `1/2`, use the Pro `Input` selector to choose `Input 1` when the measurement microphone is connected only to channel 1.
- Pro controls are visible by default.
- The smoothing selector is present in the UI for the planned analysis refinement; the current fixed-band estimator already outputs smoothed 16-band correction.

## License

The original Drizza source code is licensed under the [MIT License](LICENSE).
[JUCE 8.0.10](https://github.com/juce-framework/JUCE/blob/8.0.10/LICENSE.md) and other third-party components have their own license terms, which also apply when distributing binaries that include them.
