// ================================================================================
// ================================================================================
// - File:    simd_avx_min_int16.inl
// - Purpose: AVX fast path for finding the minimum int16_t in a contiguous
//            buffer.  AVX (without AVX2) provides no 256-bit integer min.
//            Since AVX implies SSE4.1, this uses 128-bit _mm_min_epi16 with
//            PHMINPOSUW-based horizontal reduction.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_AVX_MIN_INT16_INL
#define SIMD_AVX_MIN_INT16_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>
#include <immintrin.h>   /* AVX — implies SSE4.1 */

static inline error_code_t simd_min_int16(const int16_t* data,
                                          size_t         len,
                                          int16_t*       out) {
    int16_t cur_min = *out;
    size_t  i       = 0u;

    if (len >= 8u) {
        __m128i vmin = _mm_set1_epi16((short)0x7FFF);

        for (; i + 8u <= len; i += 8u) {
            __m128i v = _mm_loadu_si128((const __m128i*)(data + i));
            vmin = _mm_min_epi16(vmin, v);
        }

        __m128i bias   = _mm_set1_epi16((short)0x8000);
        __m128i biased = _mm_xor_si128(vmin, bias);
        __m128i minpos = _mm_minpos_epu16(biased);
        int16_t lane_min = (int16_t)((uint16_t)_mm_extract_epi16(minpos, 0) ^ 0x8000u);

        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == INT16_MIN) { *out = INT16_MIN; return NO_ERROR; }
    }

    for (; i < len; i++) {
        if (data[i] < cur_min) {
            cur_min = data[i];
            if (cur_min == INT16_MIN) { *out = INT16_MIN; return NO_ERROR; }
        }
    }

    *out = cur_min;
    return NO_ERROR;
}

static inline error_code_t simd_max_int16(const int16_t* data,
                                         size_t len,
                                         int16_t* out) {
    size_t i = 0u;
    int16_t max_val = *out;

    if (max_val == INT16_MAX) return NO_ERROR;

    __m128i vmax0 = _mm_set1_epi16(INT16_MIN);
    __m128i vmax1 = _mm_set1_epi16(INT16_MIN);

    /* Process 16 elements per iteration. */
    for (; len - i >= 16u; i += 16u) {
        __m128i v0 = _mm_loadu_si128(
            (const __m128i*)(data + i));

        __m128i v1 = _mm_loadu_si128(
            (const __m128i*)(data + i + 8u));

        vmax0 = _mm_max_epi16(vmax0, v0);
        vmax1 = _mm_max_epi16(vmax1, v1);
    }

    /* Combine the two accumulators. */
    __m128i vmax = _mm_max_epi16(vmax0, vmax1);

    /* Process one additional 128-bit vector if available. */
    if (len - i >= 8u) {
        __m128i v = _mm_loadu_si128(
            (const __m128i*)(data + i));

        vmax = _mm_max_epi16(vmax, v);
        i += 8u;
    }

    /* Horizontal signed maximum reduction. */
    vmax = _mm_max_epi16(vmax, _mm_srli_si128(vmax, 8));
    vmax = _mm_max_epi16(vmax, _mm_srli_si128(vmax, 4));
    vmax = _mm_max_epi16(vmax, _mm_srli_si128(vmax, 2));

    /* Extract and interpret the lowest signed 16-bit lane. */
    int lane = _mm_extract_epi16(vmax, 0);
    int16_t vec_max = (int16_t)(
        lane > INT16_MAX ? lane - 65536 : lane);

    if (vec_max > max_val) max_val = vec_max;

    if (max_val == INT16_MAX) {
        *out = max_val;
        return NO_ERROR;
    }

    /* Process remaining elements. */
    for (; i < len; i++) {
        if (data[i] > max_val) {
            max_val = data[i];

            if (max_val == INT16_MAX) break;
        }
    }

    *out = max_val;
    return NO_ERROR;
}

#endif /* SIMD_AVX_MIN_INT16_INL */
// ================================================================================
// ================================================================================
// eof
