# 2026-12-11 — Mux-sequence streaming (fw 0.1.13, py 0.1.10)

Branch `mux-sequence-stream`, two commits (firmware, then python + logs).

## What
- **firmware 0.1.13 (DSP + MUX builds):**
  - new `max/mux_seq.c/.h`: scan table of ≤ 256 steps × ≤ 16 chained MAX14866;
  - `max14866_write_chain()`: last device's word first, one 10 µs LE pulse;
  - `main_dsp.c`: `mux chain`, `mux seq [clear|add|get]`, `stream start <type>
    <rate> mux`, multi-word `write mux`;
  - the next step is latched in `poll_capture` right after a capture's DMA is
    done (only if the job was queued, else the step is retried), with a 1 ms
    settle guard in `schedule_stream`;
  - frames carry `U4RK_FLAG_MUX_STEP` (bit 5) and the step in bits 8–15;
  - `send_version` is clamped to its 512-byte buffer.
- **python 0.1.10:** `FrameHeader.mux_step`, `dsp.MUX_MAX_CHAIN/STEPS`,
  `Pic0rick.load_mux_sequence/mux_seq_info/mux_seq_get/start_stream/
  read_stream_frame/stop_stream`, `write_mux(*words)`.
- **Docs:** `docs/dsp_output_formats.md` §6, flags, acks, `ERR MUX`;
  `python/Readme.md`; `firmware/CHANGELOG.md`; the `docs/claude/` notes;
  TODO (hardware check) / DONE.

## Why
A user asked to scan several elements through a chain of MAX14866 boards
without losing the DSP stream rate. Writing the chain takes ≈ 16 µs per device
plus the LE pulse, done once per frame between shots, while the stream period
is ≥ 10 ms. So the firmware walks a host-loaded table instead of the host
sending one USB command per frame (that would mean an ms round-trip and an
ambiguous frame ↔ setting mapping). The step travels in the existing flags
field, so the 64-byte header and protocol version 1 stay unchanged.

## Verification
- Built all six variants (`firmware/build.sh`) in a Docker image like CI:
  Ubuntu 24.04 `gcc-arm-none-eabi`, pico-sdk 2.3.0.
- Built rp2350-mux-dsp with `CFLAGS="-Wall -Wextra"` before and after the
  change: no new warnings in `main_dsp.c`, `max14866.c` or `mux_seq.c`. The
  only two (unused `input` in `max14866_set/clear`) are pre-existing.
- Host tests (not committed):
  - C: `mux_seq.c` + flag packing with gcc `-Wall -Wextra -Werror`;
  - Python: against a fake serial port that answers like `main_dsp.c`.
- **Not tested on hardware** (no board): see the TODO item.
