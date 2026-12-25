#pragma once
#include <stdint.h>
#define EASYDAW_TAPS 32
#define EASYDAW_PHASES 128
#ifdef __cplusplus
extern "C" {
#endif
void easydaw_match(const float *a, const float *b, uint32_t n, float *sum, uint32_t lags);
void easydaw_quarter(const float *in, float *out, uint32_t n);
void easydaw_windowed(const float *a, const float *w, float *out, uint32_t n);
void easydaw_add_times(float *out, const float *a, const float *w, float level, uint32_t n);
void easydaw_powers(const float *x, float *out, uint32_t n);
void easydaw_turned(const float *x, const float *turn, float *out, uint32_t n);
void easydaw_resampled(const float *x, const float *table, float *out, uint32_t n, float at, float step);
void easydaw_between(const float *a, const float *b, float t, float *out, uint32_t n);
void easydaw_lows(const float *x, float *out, uint32_t n);
float easydaw_highs(const float *x, const float *low, float *out, uint32_t n);
void easydaw_add_level(float *out, const float *x, float level, uint32_t n);
float easydaw_loudest(const float *x, uint32_t n);
void easydaw_bent(const float *x, float *out, uint32_t n, float up, float *was, float *is);
void easydaw_picked(const float *table, float *out, uint32_t n, float step);
// Frames as 16-bit samples (a WAV's), held at full scale.
void easydaw_to_pcm(const float *x, int16_t *out, uint32_t n);
void easydaw_from_pcm(const int16_t *x, float *out, uint32_t n);
// Those samples (each times scale, held at full scale) summed, to know a result again: from `was` on.
uint32_t easydaw_summed(const float *x, uint32_t n, uint32_t was, float scale);

#ifdef __cplusplus
}
#endif
