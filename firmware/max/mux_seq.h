//!
//! \file       mux_seq.h
//!
//! \brief      MAX14866 daisy-chain scan sequence (pure logic, no hardware).
//!
//! A sequence is a list of steps. Each step holds one 16-bit word per
//! MAX14866 in the daisy chain: word i is for device i, device 0 being the one
//! whose DIN is driven by the Pico (the last device is the furthest one down
//! the DOUT -> DIN chain). The DSP build walks the sequence during a
//! `stream start ... mux` stream, latching step i before capture i (see
//! main_dsp.c). Built only with -DMUX -DDSP.
//!

#ifndef MUX_SEQ_H
#define MUX_SEQ_H

#include <stdbool.h>
#include <stdint.h>

//---------------------------------------------------------------------------
// CONSTANTS
//---------------------------------------------------------------------------

/* Devices in one daisy chain. 16 devices x 16 bits shift in ~256 us at the
 * driver's 1 Mbit/s, well inside the >= 10 ms stream period. */
#define MUX_SEQ_MAX_CHAIN 16u

/* Steps in one sequence. The step index travels in the 8 high bits of the
 * frame header flags (U4RK_FLAG_MUX_STEP_SHIFT), hence 256. */
#define MUX_SEQ_MAX_STEPS 256u

//---------------------------------------------------------------------------
// TYPES
//---------------------------------------------------------------------------

typedef struct {
    uint32_t chain;       /* devices in the chain, 1..MUX_SEQ_MAX_CHAIN */
    uint32_t step_count;  /* loaded steps, 0..MUX_SEQ_MAX_STEPS */
    uint16_t words[MUX_SEQ_MAX_STEPS][MUX_SEQ_MAX_CHAIN];
} mux_seq_t;

//---------------------------------------------------------------------------
// FUNCTIONS
//---------------------------------------------------------------------------

/* Empty sequence, chain of one device. */
void mux_seq_init(mux_seq_t *seq);

/* Set the number of devices in the chain (1..MUX_SEQ_MAX_CHAIN). Changing it
 * clears the loaded steps, since every step must hold `chain` words. */
bool mux_seq_set_chain(mux_seq_t *seq, uint32_t chain);

/* Remove every step (the chain length is kept). */
void mux_seq_clear(mux_seq_t *seq);

/* Append one step. `count` must equal seq->chain; words are in device order
 * (words[0] = device 0, nearest the Pico). False if full or count mismatch. */
bool mux_seq_add(mux_seq_t *seq, const uint16_t *words, uint32_t count);

/* The `chain` words of step `index`, or NULL if out of range. */
const uint16_t *mux_seq_step(const mux_seq_t *seq, uint32_t index);

/* Index of the step after `index`, wrapping to 0 after the last one. */
uint32_t mux_seq_next(const mux_seq_t *seq, uint32_t index);

#endif
