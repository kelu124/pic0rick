# Changelog — pic0rick firmware

All notable changes to the firmware (`firmware/`). Versions follow the `A.B.C`
scheme in `version.yaml` (major.minor.patch); the patch is bumped on every
change to `firmware/` source. Newest first.

This file and `version.yaml` are the version record — editing them does not
itself trigger a version bump. Every firmware version bump must add an entry
here (see `docs/claude/README.md`).

## 0.1.13 — 2026-12-11
- **Mux-sequence streaming (DSP build, MUX):** a stream can now switch the
  MAX14866 mux between shots without losing its frame rate.
  - `mux chain <1..16>` sets the number of daisy-chained MAX14866 (DOUT → DIN,
    shared SCLK/LE); `mux seq clear` / `mux seq add <hex>…` / `mux seq` /
    `mux seq get <i>` manage a scan table of up to 256 steps, one 16-bit word
    per device (device 0 = wired to the Pico). Pure logic in `max/mux_seq.c`.
  - `stream start <type> <rate> mux` latches step 0, then latches step `i+1`
    as soon as capture `i`'s DMA completes (between shots, never during the
    pulse/echo window), with a 1 ms settle guard before the next capture. A
    capture that was not queued is retried on the same step.
  - Frames of such a stream set flag bit 5 (`U4RK_FLAG_MUX_STEP`) and carry
    the step in flag bits 8–15 (shared with the self-test case, never both).
    Protocol version unchanged (`1`): older hosts ignore the bit.
  - `write mux` takes 1–16 words; several words go through the new
    `max14866_write_chain()` (one LE pulse for the whole chain), a single word
    keeps the original `max14866_write()` path. Words are now validated as hex
    (`ERR ARG` instead of silently writing 0).
  - `version` reports the limits: `mux: enabled (MAX14866, seq chain<=16
    steps<=256)`; `help` lists the new commands.
- `send_version` no longer sends past its 512-byte buffer if the text is
  truncated (it used the untruncated `snprintf` length).
- Not yet verified on hardware (compile-tested on all six variants).

## 0.1.11 — 2026-09-13
- **Fix MUX/pulser PIO1 state-machine conflict (no-echo on MUX builds):**
  `max14866_init` hardcoded PIO1 `sm0`, but the shared pulser
  (`u4rk_acquisition_init`) claims PIO1 `sm0`/`sm1` first — so the mux init
  clobbered the pulser drive SM and no transmit pulse fired (only digital
  crosstalk, no echo). `max14866_init` now claims an unused SM. Confirmed on
  hardware: nomux builds already echoed; this restores echoes on MUX builds.

## 0.1.10 — 2026-09-13
- **Pulser fix (echo regression):** fire the bipolar pulse (both polarities
  back-to-back) **then** damp, matching the original stdio firmware (v0.1.0).
  The shared `pulser.pio` path (from P4b) had inserted the PDAMP damp phase
  *between* the negative and positive drive, splitting the bipolar excitation —
  which produced only a weak transmit and no echo. Reordered in
  `hw/acquisition.c` `queue_pulse` (no PIO change).

## 0.1.9 — 2026-09-13
- `build.sh` builds all 6 variants (rp2040 mux/nomux, rp2350 mux/nomux, rp2350
  mux/nomux +DSP) into `dist/`, sharing one CMSIS-DSP clone (`firmware/.deps`).
- CI caches `firmware/.deps` and builds/releases all 6 uf2.

## 0.1.8 — 2026-09-13
- Unified hardware drivers: the stdio and DSP builds now share one acquisition +
  pulser + spi1 DAC in `firmware/hw/`.
- The stdio build's `start acq` / `write dac` / `read` use the shared drivers
  (raw 8000).
- Retired the old PIO pulser (`adc/`) and PIO DAC (`max/dac.c`).

## 0.1.7 — 2026-09-13
- Two-length acquisition: `read_raw` = 8000-sample raw ADC (no FFT),
  `read_fft` = 4096-sample Hilbert envelope. Sample count is per-capture and
  self-described by the frame header. (DSP build.)

## 0.1.6 — 2026-09-13
- First runnable DSP build (`-DDSP`, RP2350): raw-TinyUSB command loop
  (`main_dsp.c`) with the onboard-DSP commands plus `version`, `reboot-dfu`, and
  (with `-DMUX`) `write/set/clear mux`. Non-DSP stdio builds unchanged.

## 0.1.5 — 2026-09-13
- Landed the onboard-DSP modules under `firmware/dsp/` as the `p0rk_dsp` static
  library (compiled only when `-DDSP=ON`). Not yet wired into the command loop.

## 0.1.4 — 2026-09-13
- Added the `-DDSP` build-option scaffolding (RP2350/`pico2`-guarded) that
  fetches CMSIS-DSP; firmware sources wired in later. Default builds unchanged.

## 0.1.3 — 2026-09-13
- Build against Pico SDK 2.3.0 (was 2.2.0), preparing for the onboard-DSP
  unification (needs 2.3.0 + CMSIS-DSP).

## 0.1.2 — 2026-09-13
- Added the `reboot-dfu` CLI command: reboots into the USB bootloader (BOOTSEL)
  so a new UF2 can be flashed without pressing BOOTSEL.

## 0.1.1 — 2026-09-13
- `version` command now also reports board/chip, MUX state, the git build hash
  (with `-dirty`) and the GitHub release URL.
- CI release notes list both the firmware and python library versions.

## 0.1.0 — 2026-09-13
- First versioned firmware: added the `version` CLI command (reads
  `version.yaml`); the MAX14866 MUX board is now optional at compile time via
  `-DMUX`.
