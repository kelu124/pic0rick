# 2026-12-12 — PR #6: keep `start_adc_and_pulser_in_sync` in RAM (fw 0.1.13)

## What
- `firmware/hw/acquisition.c`: `__not_in_flash_func` → `__no_inline_not_in_flash_func`
  on `start_adc_and_pulser_in_sync`. Pushed onto PR #6's branch
  (`walos2czyk:fix/pio-sync-start`) as a maintainer fix-up; no version bump
  (still the unreleased 0.1.13 of that PR).

## Why
- At `-O3` GCC inlined the function into `u4rk_capture_start` (in flash), so the
  section attribute was dropped: no symbol in the ELFs, critical section ran
  from XIP. Harmless on RP2350 (single CTRL write), but on RP2040 with the
  pulser armed the two enables were split by a `b.n` back ~0xE0 bytes into
  flash (~17 instructions, XIP-miss-prone).
- After the change the function sits at `0x200000c0` (rp2040-nomux) /
  `0x20000110` (rp2350-nomux), called via a flash veneer. All six variants build.

## Not done
- No hardware run of the RP2040 path yet (see TODO).
