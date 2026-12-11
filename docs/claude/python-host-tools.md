# python/ — host tools — working notes

Scope: repo-root **`python/`**. Host-side NDT (non-destructive testing) stack:
drive a pic0rick over serial, capture ADC traces, detect back-wall echoes,
estimate thickness, and store to HDF5. Full user-facing description lives in
`python/Readme.md` (created 2026-09-12).

## What targets what (important)

`python/` drives the unified `firmware/` in two ways:
- **stdio (non-DSP) build:** text commands `write dac` / `start acq` / `read`
  via `Pic0rick.dac()` / `pulse_adc_trigger()` / `read()`.
- **DSP (`-DDSP`) build:** binary framed protocol via `pic0rick/dsp.py` +
  `Pic0rick.status()/capture()/read_fft()/read_raw()` and the gain/pulse helpers
  `set_gain()/configure_pulse()/arm_pulser()/disarm_pulser()`.

As of 2026-09-14 `example_simple.ipynb` and `ndt_acquisition.from_probe()` use
the **DSP-build** path (`set_gain` + `configure_pulse` + `arm_pulser` +
`read_raw`).

Since py 0.1.9 (2026-10-24) those helpers **work on both builds**: on connect
`Pic0rick` probes `status` (`self.is_dsp`; stdio answers "Unknown command") and
routes `set_gain`/`configure_pulse`/`arm_pulser`/`read_raw` to the matching CLI
(stdio: pulse timings stored and sent with `start acq`, pos-first only). It also
sets `self.uid` from the fw >= 0.1.12 connect banner or `version()["uid"]`.

## Files

- `pic0rick/__init__.py` — exposes `pic0rick.__version__` / `__changes__`, parsed
  from `pic0rick/version.yaml` (A.B.C, mirrors the firmware scheme). No pyserial
  import at package import time (kept lightweight).
- `pic0rick/version.yaml` — library version + `changes`. **Bump rule:** Claude
  bumps only the **patch (C)** on changes to `python/` files; maintainer owns
  major/minor. Independent of the firmware version.
- `pic0rick/device.py` — `Pic0rick` serial driver. `_find_port()` auto-detects
  the CDC port per-OS; methods `dac(N)`, `pulse_adc_trigger(pon,poff,damp)`,
  `read()`, and `write_mux(v)` / `set_mux()` / `clear_mux()` (match firmware,
  MUX builds). 115200 baud, `Fech=60e6`.
  - `version()` sends the firmware `version` command and parses the reply into a
    dict (`version`, `changes`, `board`, `chip`, `mux`, `mux_enabled`, `build`,
    `release`, `raw`); tolerates REPL echo/prompt lines.
  - **DSP-build gain/pulse helpers:** `set_gain(n)` (`dac write`),
    `configure_pulse(neg,damp,pos,order)`, `arm_pulser()`, `disarm_pulser()` —
    used by `example_simple.ipynb` and `ndt_acquisition.from_probe()`.
  - **Mux-sequence streaming (py 0.1.10, fw >= 0.1.13, DSP+MUX):**
    `load_mux_sequence(steps)` (one word per chained MAX14866 per step, device 0
    first; sends `mux chain` + `mux seq clear` + `mux seq add`),
    `mux_seq_info()`, `mux_seq_get(i)`, `start_stream(payload, rate_hz,
    mux=False)` → `read_stream_frame()` → `stop_stream()` (skips frames still in
    flight until `OK stream stopped`). Each frame's `header.mux_step` indexes
    `steps`. `write_mux(*words)` writes a whole chain (stdio fw: one word).
- `pic0rick/ndt_acquisition.py` — the real logic. `UltrasonicAcquisition`
  dataclass + `from_probe`, `detect_echoes`, `calibrate`, `amplitude`, `plot`,
  `info`, and HDF5 `save_h5`/`load_h5`. Hardware import is **lazy** (`get_probe`)
  so the module works offline for pure analysis.
- `example_acquisition.ipynb` — live-hardware workflow (gain sweep, calibrate
  best pon/poff, multi-thickness echo detection on a 1018-steel step block,
  5 MHz probe).
- `example_process.ipynb` — offline: `load_h5` a capture, pulse + autocorrelation
  analysis. No board needed.

## Notable details

- Signal decode in `from_probe` (2026-09-14): uses the DSP build — `set_gain`,
  `configure_pulse(negative_ns=poff, damp_ns=damp, positive_ns=pon, pos-first)`,
  `arm_pulser`, then `read_raw()` → `frame.samples()` (uint16 0..1023), mapped to
  `(x - 512) / 512` → normalized `[-1, 1]` float32 (8000 samples).
- HDF5 dedup key: `(gain, pon, poff, damp, target, piezo_id)`. A cache hit in
  `from_probe(h5_path=...)` skips the hardware unless `overwrite=True`.
- Notebooks read `../docs/data/calibration_block_5steps_1018steel.h5`.
- Deps: pyserial, numpy, scipy, h5py, matplotlib. No `requirements.txt` in
  `python/` yet.

## Work log

- 2026-09-12: Surveyed the folder and wrote `python/Readme.md` (points at both
  notebooks and both modules). No code changes.
- 2026-09-13: Added `write_mux`/`set_mux`/`clear_mux` to `Pic0rick` (firmware
  parity); added versioning (`__init__.py` + `version.yaml`, v0.1.0).
- 2026-09-13: v0.1.1 — added `Pic0rick.version()` parsing the firmware `version`
  report into a dict.
- 2026-09-14: v0.1.7 — example_dsp.ipynb reworked: pulser armed from start,
  A-law capture+decode plot, DSP self-test, pulser-order check, per-capture file
  saving (captures/<name>/); added dsp.SELFTEST_NAMES. Hardware-verified.
- 2026-09-14: v0.1.6 — surface Pico text replies: `dsp.describe_status()`,
  `status()['raw']`, `capture().last_reply`; DSP notebook prints replies + DSP µs
  stage times. Hardware-verified.
- 2026-09-13: v0.1.5 — added `python/example_dsp.ipynb` (step-by-step notebook;
  executed via nbconvert against the RP2350A) and fixed the DAC command in
  `example_dsp.py` (DSP build uses `dac write`, not `write dac`).
- 2026-09-13: v0.1.4 — added `python/example_dsp.py` (end-to-end DSP example) +
  `docs/dsp_test_guide.md`; hardware-tested. (v0.1.3 = docs-only after onboard_dsp
  retirement.)
- 2026-09-13: v0.1.2 — added `pic0rick/dsp.py` (DSP-build binary frame protocol:
  FrameReader+CRC, A-law decode, parse_status; length-agnostic for read_raw 8000
  / read_fft 4096) and `Pic0rick.status()/capture()/read_fft()/read_raw()`.
  Dropped the onboard tool's hard EXPECTED_FIRMWARE gate. Verified on hardware.
- 2026-12-11: v0.1.10 — mux-sequence streaming (fw >= 0.1.13):
  `Pic0rick.load_mux_sequence(steps)` / `mux_seq_info()` / `mux_seq_get(i)`,
  `start_stream(payload, rate_hz, mux=False)` / `read_stream_frame()` /
  `stop_stream()`, `write_mux(*words)` for a MAX14866 daisy chain, and
  `dsp.FrameHeader.mux_step` (flag bit 5 + bits 8–15). Tested against a fake
  serial port emulating the firmware replies; not on hardware.
