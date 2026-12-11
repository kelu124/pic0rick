//!
//! \file       mux_seq.c
//!
//! \brief      MAX14866 daisy-chain scan sequence (pure logic, no hardware).
//!

#include "mux_seq.h"

#include <stddef.h>
#include <string.h>

void mux_seq_init(mux_seq_t *seq)
{
    memset(seq, 0, sizeof(*seq));
    seq->chain = 1u;
}

bool mux_seq_set_chain(mux_seq_t *seq, uint32_t chain)
{
    if (chain < 1u || chain > MUX_SEQ_MAX_CHAIN) {
        return false;
    }
    if (chain != seq->chain) {
        seq->chain = chain;
        mux_seq_clear(seq);
    }
    return true;
}

void mux_seq_clear(mux_seq_t *seq)
{
    seq->step_count = 0u;
}

bool mux_seq_add(mux_seq_t *seq, const uint16_t *words, uint32_t count)
{
    if (words == NULL || count != seq->chain ||
        seq->step_count >= MUX_SEQ_MAX_STEPS) {
        return false;
    }
    memcpy(seq->words[seq->step_count], words, count * sizeof(uint16_t));
    ++seq->step_count;
    return true;
}

const uint16_t *mux_seq_step(const mux_seq_t *seq, uint32_t index)
{
    if (index >= seq->step_count) {
        return NULL;
    }
    return seq->words[index];
}

uint32_t mux_seq_next(const mux_seq_t *seq, uint32_t index)
{
    if (seq->step_count == 0u) {
        return 0u;
    }
    return (index + 1u) % seq->step_count;
}
