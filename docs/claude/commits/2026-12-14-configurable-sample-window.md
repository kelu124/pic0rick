# 2026-12-14 — Configurable acquisition window (fw 0.1.14, py 0.1.11)

## What
- firmware 0.1.14: `set samples <1..24000>` / `samples` on both builds; default
  unchanged (8000). One setting for every mode; envelope / A-law use at most 4096
  samples, so their default is unchanged too.
- DSP build: envelope / A-law windows below 4096 use the next power-of-two FFT
  (32..4096), zero-padded. Checked against a NumPy reference on the host.
- DSP build: stream limits scale with the frame size and FFT length, capped at
  1 kHz (were fixed at raw 100 / envelope 50 / A-law 70 Hz). Never lower than
  before up to 8000 samples; raw 17 Hz at 24000. `status` gains `raw_samples` and
  `raw_max_rate`; the response buffer grew to 768 B to fit the longer lines.
- `hw/acquisition.c`: a capture only reports DONE once the pulse + damp sequence
  is over. Otherwise a window shorter than the pulse would let the caller disarm
  the pulser mid-sequence. Bounded by the 8000-sample window, so the behaviour at
  the default window is unchanged.
- The 24000 maximum comes from the DSP build's RAM: ~14 B per sample over the
  capture, work, legacy-read and output buffers.
- python 0.1.11: `Pic0rick.set_samples/get_samples/set_window_us`,
  `from_probe(samples=...)`. `_stdio_read_raw` stops at the firmware's final line
  instead of waiting for the 0.2 s serial timeout.

## Why
A shorter window allows a higher repetition rate (USB transfer dominates the cycle
time, not the capture); a longer one reaches deeper echoes. Versions skip
fw 0.1.13 / py 0.1.10, which PR #8 uses.

## Not done
- Not run on hardware (no board available); see `TODO.md`.
- The prebuilt `firmware/rp2040.uf2` / `rp2350.uf2` were not refreshed.
