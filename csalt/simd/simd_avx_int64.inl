// ================================================================================
// ================================================================================
// - File:    simd_avx_min_int64.inl
// - Purpose: AVX path for finding the minimum int64_t in a contiguous
//            buffer.  AVX implies SSE4.2 which provides _mm_cmpgt_epi64,
//            but only 2 int64 elements fit per 128-bit vector (AVX has
//            no 256-bit integer ops), making vectorized min slower than
//            scalar.  Uses the scalar loop; exists for the per-ISA dispatch
//            convention.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_AVX_MIN_INT64_INL
#define SIMD_AVX_MIN_INT64_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>
#include <immintrin.h>   /* AVX */

static inline error_code_t simd_min_int64(const int64_t* data,
                                          size_t         len,
                                          int64_t*       out) {
    int64_t cur_min = *out;

    for (size_t i = 0u; i < len; i++) {
        if (data[i] < cur_min) {
            cur_min = data[i];
            if (cur_min == INT64_MIN) { *out = INT64_MIN; return NO_ERROR; }
        }
    }

    *out = cur_min;
    return NO_ERROR;
}

// --------------------------------------------------------------------------------

/**
 * @brief Emulates a signed 64-bit SIMD maximum using SSE4.2.
 */
static inline __m128i simd_max_epi64_avx(__m128i a, __m128i b) {
    __m128i mask = _mm_cmpgt_epi64(a, b);

    return _mm_blendv_epi8(b, a, mask);
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_int64(const int64_t* data,
                                         size_t len,
                                         int64_t* out) {
    size_t i = 0u;
    int64_t max_val = *out;

    if (max_val == INT64_MAX) return NO_ERROR;

    __m128i vmax0 = _mm_set1_epi64x(INT64_MIN);
    __m128i vmax1 = _mm_set1_epi64x(INT64_MIN);

    /* Process 4 elements per iteration. */
    for (; len - i >= 4u; i += 4u) {
        __m128i v0 = _mm_loadu_si128(
            (const __m128i*)(data + i));

        __m128i v1 = _mm_loadu_si128(
            (const __m128i*)(data + i + 2u));

        vmax0 = simd_max_epi64_avx(vmax0, v0);
        vmax1 = simd_max_epi64_avx(vmax1, v1);
    }

    /* Combine the two accumulators. */
    __m128i vmax = simd_max_epi64_avx(vmax0, vmax1);

    /* Process one additional 128-bit vector if available. */
    if (len - i >= 2u) {
        __m128i v = _mm_loadu_si128(
            (const __m128i*)(data + i));

        vmax = simd_max_epi64_avx(vmax, v);
        i += 2u;
    }

    /* Horizontal signed maximum reduction. */
    vmax = simd_max_epi64_avx(
        vmax, _mm_srli_si128(vmax, 8));

    int64_t vec_max;
    _mm_storel_epi64((__m128i*)&vec_max, vmax);

    if (vec_max > max_val) max_val = vec_max;

    if (max_val == INT64_MAX) {
        *out = max_val;
        return NO_ERROR;
    }

    /* Process remaining elements. */
    for (; i < len; i++) {
        if (data[i] > max_val) {
            max_val = data[i];

            if (max_val == INT64_MAX) break;
        }
    }

    *out = max_val;
    return NO_ERROR;
}

#endif /* SIMD_AVX_MIN_INT64_INL */
// ================================================================================
// ================================================================================
// eof
