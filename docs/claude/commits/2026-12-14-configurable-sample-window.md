# 2026-12-14 — Configurable raw acquisition window (fw 0.1.13, py 0.1.10)

## What
- firmware 0.1.13: `set samples <1..8000>` / `samples` on both builds; default
  unchanged (8000). Envelope / A-law stay at the fixed 4096 FFT length.
- DSP build: the raw stream limit scales with the frame size, capped at 1 kHz
  (was a fixed 100 Hz). Never lower than before. `status` gains `raw_samples` and
  `raw_max_rate`; the response buffer grew to 768 B to fit the longer lines.
- `hw/acquisition.c`: a capture only reports DONE once the pulse + damp sequence
  is over. Otherwise a window shorter than the pulse would let the caller disarm
  the pulser mid-sequence. Bounded by the 8000-sample window, so the behaviour at
  the default window is unchanged.
- python 0.1.10: `Pic0rick.set_samples/get_samples/set_window_us`,
  `from_probe(samples=...)`. `_stdio_read_raw` stops at the firmware's final line
  instead of waiting for the 0.2 s serial timeout.

## Why
A shorter window allows a higher repetition rate. USB transfer dominates the
cycle time, not the capture (133 µs at most).

## Not done
- Not run on hardware (no board available); see `TODO.md`.
- The prebuilt `firmware/rp2040.uf2` / `rp2350.uf2` were not refreshed.
