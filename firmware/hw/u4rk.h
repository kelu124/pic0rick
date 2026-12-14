#ifndef U4RK_H
#define U4RK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Sample counts are mode-dependent, not build-dependent:
 *   - Raw path (read_raw) captures 8000 by default (the historical mainline
 *     depth); `set samples <n>` changes it at runtime, 1..24000. The upper bound
 *     is set by RAM in the DSP build (about 14 bytes per sample over all buffers).
 *   - FFT/envelope path (read_fft) uses the same setting but at most 4096, the
 *     max power-of-two the CMSIS arm_rfft_fast_f32 supports.
 * Buffers are sized to U4RK_MAX_SAMPLE_COUNT. */
#define U4RK_SAMPLE_COUNT             4096u   /* FFT/envelope length: default + max */
#define U4RK_RAW_SAMPLE_COUNT         8000u   /* raw-only length: default */
#define U4RK_MAX_SAMPLE_COUNT         24000u  /* raw-only length: maximum */
#define U4RK_SAMPLE_RATE_HZ           60000000u
/* Duration of an n-sample window in ns (60 MS/s = 50/3 ns per sample). */
#define U4RK_WINDOW_NS(n)             ((n) * 50u / 3u)
#define U4RK_PROTOCOL_VERSION         1u
#define U4RK_HEADER_SIZE              64u
/* Largest payload across modes: 24000 u16 (48000 B) > 4096 floats (16384 B). */
#define U4RK_MAX_PAYLOAD_SIZE         (U4RK_MAX_SAMPLE_COUNT * sizeof(uint16_t))
#define U4RK_MAX_FRAME_SIZE           (U4RK_HEADER_SIZE + U4RK_MAX_PAYLOAD_SIZE)
#define U4RK_RAW_BUFFER_COUNT         2u
#define U4RK_OUTPUT_SLOT_COUNT        2u
#define U4RK_ALAW_DEFAULT_REFERENCE   512.0f
/* Stream limits. All types share a USB byte rate (that of 4096-sample raw frames
 * at 100 Hz) and a 1 kHz cap. Raw windows up to the default 8000 samples always
 * accept 100 Hz. The envelope / A-law rates below are for a 4096-point FFT and
 * scale up as the FFT gets shorter. */
#define U4RK_RAW_MAX_RATE_HZ          100u
#define U4RK_STREAM_BYTES_PER_S       \
    (U4RK_RAW_MAX_RATE_HZ * (U4RK_HEADER_SIZE + 4096u * 2u))
#define U4RK_STREAM_MAX_RATE_HZ       1000u
#define U4RK_ENVELOPE_MAX_RATE_HZ     50u
#define U4RK_ALAW_MAX_RATE_HZ         70u
#define U4RK_DSP_TARGET_US            4500u

#define U4RK_ADC_CLOCK_PIN            0u
#define U4RK_ADC_DATA_FIRST_PIN       1u
#define U4RK_ADC_DATA_PIN_COUNT       10u
#define U4RK_DAC_CS_PIN               13u
#define U4RK_DAC_SCK_PIN              14u
#define U4RK_DAC_TX_PIN               15u
#define U4RK_PULSER_DRIVE_PIN_BASE    11u
#define U4RK_PULSER_PP_PIN            11u
#define U4RK_PULSER_PN_PIN            12u
#define U4RK_PULSER_GATE_PIN_BASE     16u
#define U4RK_PULSER_PDAMP_PIN         16u
#define U4RK_PULSER_OE_PIN            17u

typedef enum {
    U4RK_PAYLOAD_NONE = 0,
    U4RK_PAYLOAD_RAW = 1,
    U4RK_PAYLOAD_ENVELOPE = 2,
    U4RK_PAYLOAD_ALAW = 3,
} u4rk_payload_type_t;

enum {
    U4RK_FLAG_ALAW_SATURATED = 1u << 0,
    U4RK_FLAG_PROCESSING_DROP = 1u << 1,
    U4RK_FLAG_USB_DROP = 1u << 2,
    U4RK_FLAG_SELFTEST = 1u << 3,
    U4RK_FLAG_PULSER_ARMED = 1u << 4,
    U4RK_FLAG_SELFTEST_CASE_SHIFT = 8,
};

typedef enum {
    U4RK_PULSE_NEGATIVE_FIRST = 0,
    U4RK_PULSE_POSITIVE_FIRST = 1,
} u4rk_pulse_order_t;

typedef struct {
    uint32_t negative_ns;
    uint32_t damp_ns;
    uint32_t positive_ns;
    u4rk_pulse_order_t order;
} u4rk_pulse_config_t;

typedef struct {
    uint8_t raw_index;
    uint8_t payload_type;
    uint16_t flags;
    uint32_t sequence;
    /* Internal USB-session tag; it is not serialized in the wire header. */
    uint32_t session_id;
    uint32_t sample_count;   /* captured length: 1..24000 raw, 1..4096 envelope */
    uint32_t sample_rate_hz;
    uint64_t capture_timestamp_us;
    float alaw_reference;
    u4rk_pulse_config_t pulse;
} u4rk_capture_job_t;

typedef struct {
    uint32_t preprocess_us;
    uint32_t forward_fft_us;
    uint32_t mask_us;
    uint32_t inverse_fft_us;
    uint32_t magnitude_us;
    uint32_t alaw_us;
    uint32_t total_us;
    uint32_t worst_total_us;
    float dc_mean;
    float envelope_peak;
} u4rk_dsp_metrics_t;

#endif
