#ifndef U4RK_DSP_H
#define U4RK_DSP_H

#include "u4rk.h"

bool u4rk_dsp_init(void);
float u4rk_dsp_extract(const uint16_t *dma_samples, uint16_t *raw_out,
                       uint32_t sample_count);
/* FFT length used for a sample_count window: the next power of two, 32..4096. */
uint32_t u4rk_dsp_fft_length(uint32_t sample_count);
/* sample_count must be 1..U4RK_SAMPLE_COUNT. */
void u4rk_dsp_envelope(const uint16_t *dma_samples, uint16_t *raw_out,
                       uint32_t sample_count, float reference,
                       bool make_alaw, float **envelope_out, uint8_t **alaw_out,
                       bool *saturated, u4rk_dsp_metrics_t *metrics);
void u4rk_dsp_make_selftest(uint8_t test_case, uint16_t *dma_samples);
const char *u4rk_dsp_selftest_name(uint8_t test_case);
uint8_t u4rk_dsp_selftest_count(void);

#endif
