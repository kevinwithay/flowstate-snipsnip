# SNIPSNIP

**Flowstate Core** · mastering peak cutter — clip, limit or hybrid — built to feel instant.

A mastering peak cutter built around three controls — threshold, shape, output — with
oversampling, true-peak safety, delta monitoring, auto gain, dither, a DC filter and presets.
The interface is drawn on the CPU, with no GPU, OpenGL or web view in the path, so moving a knob
never lags behind the mouse.

![SNIPSNIP](SNIPSNIP_UI.png)

---

## What it does

Three peak-control engines on one threshold:

| Mode | What happens |
|------|--------------|
| **CLIP** | The clipper. Everything over the threshold is reshaped by a C1-continuous soft clip. SHAPE moves it from a hard chop (0 %) to a soft, euphonic saturation (100 %). This is the "push a converter" sound. |
| **LIMIT** | A 90s-style brickwall: lookahead limiter at the threshold, with RELEASE. Punch is controlled, distortion is not introduced. |
| **HYBRID** | Transients are clipped, steady-state is left for the limiter. The split is decided by a fast/slow envelope pair — ENVELOPE sets how long the detector holds "this is sustain". Punch of clipping, distortion resistance of limiting. |

Everything runs inside the oversampled domain, and a second base-rate true-peak guard catches the
ringing the polyphase down-sampler adds after hard clipping, so the ceiling you set is the ceiling
that leaves the plugin.

### Controls

- **THRESHOLD** — where the ceiling sits (-36 … 0 dBFS). Lower = more work.
- **SHAPE** — knee / hardness of the clipper.
- **OUTPUT** — post gain (-18 … +18 dB), bipolar.
- **RELEASE** — limiter release (LIMIT and HYBRID).
- **ENVELOPE** — transient/sustain split (HYBRID).
- **MIX** — parallel blend.
- **LINK** — stereo linking of the hybrid detector.
- **OVERSAMPLING** — 1× to 128×, chained polyphase IIR, integer latency, rebuilt up front so
  switching never allocates on the audio thread.
- **DELTA** — hear only what is being removed (exactly `wet − aligned dry`).
- **SAFECLIP** — true-peak margin and guard stage.
- **AUTO GAIN** — loudness-match the output to the input so A/B is honest.
- **DC FILTER** — 5 Hz DC blocker.
- **DITHER** — TPDF at 16 or 24 bit.
- **Presets** — 14 factory settings, from MASTER CLEAN to DRUM CRUSH to HYBRID PUNCH.

### Metering

Waveform scope with the input ghosted behind the output, the over-ceiling zone shaded, and clipped
edges marked in orange. Peak in / peak out / true peak / peak reduction / reported latency, plus
ITU-R BS.1770-4 loudness — momentary, short-term and gated integrated — against a selectable
streaming target (Spotify, Apple, YouTube, club, CD, broadcast).

---

## Formats

AU on macOS; VST3 and Standalone on macOS, Windows and Linux. `.github/workflows/build.yml`
builds all three on every push.

## Build

Requires CMake 3.22+, Xcode command line tools, and JUCE 8. Clone it into `JUCE/` at the repo
root (gitignored) or pass `-DJUCE_PATH=/path/to/JUCE`.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 10
```

Artefacts land in `build/SNIPSNIP_artefacts/Release/`:

- `AU/SNIPSNIP.component` — registered as `FlSt / Snip`, "Flowstate Core: SNIPSNIP"
- `VST3/SNIPSNIP.vst3` — bundle `com.flowstatedotcore.snipsnip`
- `Standalone/SNIPSNIP.app`

The faceplate follows the house identity: ink/panel field, petrol cyan UI accent, the acid
wave-cut diamond as the mark, signal red reserved for clipping. Icons are generated with
`Tools/make_plugin_icon.py`.

## Install

```sh
./scripts/install_mac.sh
```

Copies the AU and VST3 to `~/Library/Audio/Plug-Ins/` and runs `auval` on the AU.

If a host does not see a freshly built AU, kick the component registrar:

```sh
killall -9 AudioComponentRegistrar
```

---

## Verification

`SNIPSNIPPreview` (built automatically) runs the DSP offscreen and renders the UI to a PNG — no DAW
and no audio device required.

```sh
./build/SNIPSNIPPreview SNIPSNIP_UI.png
```

It checks, for every mode at 1× / 4× / 16× / 64× / 128× and two thresholds:

- output stays finite and inside the ceiling (true-peak guard included),
- delta equals `wet − delayed input` sample for sample at 4×, 16× and 128× (residual 0.000),
- latency is reported and stable,
- plugin state round-trips through `getStateInformation` / `setStateInformation`.

Current results: all PASS. AU validation: `auval -v aufx Snip Kevn` → **AU VALIDATION SUCCEEDED**,
including the mono render test and 11.025 / 22.05 / 44.1 / 48 / 96 / 192 kHz.

### UI cost

The scope is the only thing that repaints while audio runs (30 fps); the rest of the editor is a
cached background image and only redraws on interaction. On this M1, a scope frame measures
~1.5–3 ms (≈5–9 % of one core at 30 fps) and a *full* editor repaint ~4–12 ms. Nothing is drawn
through OpenGL, Metal or a web view.

---

## Layout

```
Source/
  DSP/
    SnipSnipEngine.h     oversampling chain, clipper, lookahead limiter, true-peak guard,
                         auto gain, dither, scope feed
    LoudnessMeter.h      BS.1770-4 K-weighting, momentary / short-term / gated integrated
  UI/
    Theme.h              palette + typography
    LookAndFeel.h/.cpp   rotary arcs, combo box, popup
    Widgets.h/.cpp       scope, stats bar, loudness panel, knobs, segmented controls, pills
  PluginProcessor.*      parameters, presets, state, block dispatch
  PluginEditor.*         layout, cached background, projections
Test/
  PreviewMain.cpp        offscreen DSP checks + UI PNG render
```

## Notes

- Latency is `2 ms` limiter lookahead + `1.5 ms` true-peak guard + oversampling latency
  (≈174 samples at 48 kHz), reported to the host, with the dry path delayed to match exactly.
- Oversampling above 16× is built by chaining two JUCE oversamplers (16×8 = 128×), because JUCE's
  own `Oversampling` class caps at 16×.
- The scope renders min/max columns with pixel-snapped solid fills: gradient fills and large image
  blits are roughly 2–6× more expensive per frame on this machine, which is exactly the kind of
  cost that makes a plugin UI feel sluggish.
