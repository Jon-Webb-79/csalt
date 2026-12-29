// ================================================================================
// ================================================================================
// - File:    simd_avx_min_int8.inl
// - Purpose: AVX fast path for finding the minimum int8_t in a contiguous
//            buffer.  AVX (without AVX2) provides no 256-bit integer min
//            intrinsic.  Since AVX implies SSE4.1, this variant uses 128-bit
//            _mm_min_epi8.  The file exists to satisfy the per-ISA dispatch
//            convention.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_AVX_MIN_INT8_INL
#define SIMD_AVX_MIN_INT8_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>
#include <immintrin.h>   /* AVX — implies SSE4.1 */

static inline error_code_t simd_min_int8(const int8_t* data,
                                         size_t        len,
                                         int8_t*       out) {
    int8_t cur_min = *out;
    size_t i       = 0u;

    if (len >= 16u) {
        __m128i vmin = _mm_set1_epi8((char)0x7F);   /* INT8_MAX */

        for (; i + 16u <= len; i += 16u) {
            __m128i v = _mm_loadu_si128((const __m128i*)(data + i));
            vmin = _mm_min_epi8(vmin, v);
        }

        __m128i shifted = _mm_srli_si128(vmin, 8);
        vmin = _mm_min_epi8(vmin, shifted);
        shifted = _mm_srli_si128(vmin, 4);
        vmin = _mm_min_epi8(vmin, shifted);
        shifted = _mm_srli_si128(vmin, 2);
        vmin = _mm_min_epi8(vmin, shifted);
        shifted = _mm_srli_si128(vmin, 1);
        vmin = _mm_min_epi8(vmin, shifted);

        int8_t lane_min = (int8_t)(_mm_extract_epi8(vmin, 0));
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == INT8_MIN) { *out = INT8_MIN; return NO_ERROR; }
    }

    for (; i < len; i++) {
        if (data[i] < cur_min) {
            cur_min = data[i];
            if (cur_min == INT8_MIN) { *out = INT8_MIN; return NO_ERROR; }
        }
    }

    *out = cur_min;
    return NO_ERROR;
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_int8(const int8_t* data,
                                        size_t len,
                                        int8_t* out) {
    size_t i = 0u;
    int8_t max_val = *out;

    if (max_val == INT8_MAX) return NO_ERROR;

    __m128i vmax0 = _mm_set1_epi8(INT8_MIN);
    __m128i vmax1 = _mm_set1_epi8(INT8_MIN);

    /* Process 32 elements per iteration. */
    for (; len - i >= 32u; i += 32u) {
        __m128i v0 = _mm_loadu_si128(
            (const __m128i*)(data + i));

        __m128i v1 = _mm_loadu_si128(
            (const __m128i*)(data + i + 16u));

        vmax0 = _mm_max_epi8(vmax0, v0);
        vmax1 = _mm_max_epi8(vmax1, v1);
    }

    /* Combine the two accumulators. */
    __m128i vmax = _mm_max_epi8(vmax0, vmax1);

    /* Process one additional 128-bit vector if available. */
    if (len - i >= 16u) {
        __m128i v = _mm_loadu_si128(
            (const __m128i*)(data + i));

        vmax = _mm_max_epi8(vmax, v);
        i += 16u;
    }

    /* Horizontal signed maximum reduction. */
    vmax = _mm_max_epi8(vmax, _mm_srli_si128(vmax, 8));
    vmax = _mm_max_epi8(vmax, _mm_srli_si128(vmax, 4));
    vmax = _mm_max_epi8(vmax, _mm_srli_si128(vmax, 2));
    vmax = _mm_max_epi8(vmax, _mm_srli_si128(vmax, 1));

    int lane = _mm_extract_epi8(vmax, 0);
    int8_t vec_max = (int8_t)(
        lane > INT8_MAX ? lane - 256 : lane);

    if (vec_max > max_val) max_val = vec_max;

    if (max_val == INT8_MAX) {
        *out = max_val;
        return NO_ERROR;
    }

    /* Process remaining elements. */
    for (; i < len; i++) {
        if (data[i] > max_val) {
            max_val = data[i];

            if (max_val == INT8_MAX) break;
        }
    }

    *out = max_val;
    return NO_ERROR;
}

#endif /* SIMD_AVX_MIN_INT8_INL */
// ================================================================================
// ================================================================================
// eof
