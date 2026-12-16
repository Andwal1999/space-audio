# ADR 0009: Parametric equalizers (input and reverb)

Status: accepted (2026-12-16)

## Context

Andrzej asked for a professional parametric EQ: several bands, Frequency / Gain / Q, Bell, Low
Shelf, High Shelf, High Pass, Low Pass and Notch, mouse editing of the curve, a real-time spectrum
analyser and separate correction of the input and of the reverb. It must not change anything when
it is off, must not click, and must be safe on the audio thread.

## Decision

- **DSP in the engine, without JUCE:** `engine/render/ParametricEq` (`space::render`). Each band is
  a cascade of Simper's linear trapezoidal state-variable filters (double precision state). Its
  response is exactly the bilinear transform of the analog prototypes of the RBJ Audio EQ Cookbook
  (checked against the cookbook formulas to 1e-6 dB in `tests/test_parametric_eq.cpp`), and unlike
  direct-form biquads it stays quiet when the coefficients move.
- **One curve function for the UI and the tests:** `eqBandMagnitudeDb()` evaluates the same
  coefficients the audio path uses. The plugin test measures the processor output against it.
- **Slopes:** HP / LP 12, 24, 36, 48 dB/oct as Butterworth cascades; the user Q scales the most
  resonant section, so Q 0.707 is maximally flat at every slope.
- **Smoothing:** frequency (log), gain (dB) and Q (log) glide with two cascaded one-pole stages
  (8 ms each), coefficients every 4 samples while gliding. Band on/off and shape or slope changes
  fade the band between dry and filtered (10 ms); a shape change fades out, swaps, fades in.
  Output gain: one-pole glide.
- **Transparency:** with no band on and 0 dB output the equalizer returns before touching the
  samples (bit-exact). A bell or shelf at 0 dB is also exactly x -> x. Section off = every band off.
- **Two instances in the processor:** INPUT EQ runs in place on the input channels before the mono
  reverb feed is taken (heard in the dry path and in the reverb); REVERB EQ runs on the wet signal
  after the IR crossfade, before the wet level. 6 bands each (the engine supports 8).
- **Parameters:** `eq_in_*` / `eq_wet_*`, automatable, off by default, not scene parameters (they
  never restart the simulation). Built-in presets carry no EQ values and leave the EQ as it is;
  user presets store and restore it.
- **Analyser:** four taps (input before/after, reverb before/after). The audio thread writes the
  mono sum into a preallocated lock-free SPSC FIFO (`juce::AbstractFifo`) only while the analyser is
  on screen; when the reader falls behind, samples are dropped. FFT 8192 (Hann), peak hold with
  ~36 dB/s release and a +3 dB/oct display tilt run on the message thread (editor timer, 30 Hz).

## Consequences

- No latency, no allocation and no locks in `processBlock` (probed by `SpaceReverbEqTest`).
- CPU (Linux container, one core, both equalizers fully loaded: 2 x 6 bands with 4 x 48 dB/oct,
  one band always gliding, stereo): ~0.8 % at 48 kHz, ~1.5 % at 96 kHz, ~3.3 % at 192 kHz
  (`SpaceReverbEqTest`). Typical settings (bells and shelves) cost a fraction of that.
- The EQ is not part of the physical simulation: it is a mixing tool after / before it.
