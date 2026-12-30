// ================================================================================
// ================================================================================
// - File:    simd_sse41_min_int64.inl
// - Purpose: SSE4.1 path for finding the minimum int64_t in a contiguous
//            buffer.  SSE4.1 still lacks a 64-bit compare intrinsic
//            (_mm_cmpgt_epi64 is SSE4.2), and only 2 elements fit per
//            vector.  Uses the scalar loop; exists for the per-ISA dispatch
//            convention.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_SSE41_MIN_INT64_INL
#define SIMD_SSE41_MIN_INT64_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>
#include <smmintrin.h>   /* SSE4.1 */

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
 * @brief Emulates a signed 64-bit SIMD maximum using SSE4.1.
 */
static inline __m128i simd_max_epi64_sse41(__m128i a, __m128i b) {
    const __m128i sign = _mm_set_epi32(
        0, INT32_MIN,
        0, INT32_MIN);

    __m128i a_cmp = _mm_xor_si128(a, sign);
    __m128i b_cmp = _mm_xor_si128(b, sign);

    __m128i gt = _mm_cmpgt_epi32(a_cmp, b_cmp);
    __m128i eq = _mm_cmpeq_epi32(a, b);

    __m128i gt_hi = _mm_shuffle_epi32(
        gt, _MM_SHUFFLE(3, 3, 1, 1));

    __m128i eq_hi = _mm_shuffle_epi32(
        eq, _MM_SHUFFLE(3, 3, 1, 1));

    __m128i gt_lo = _mm_shuffle_epi32(
        gt, _MM_SHUFFLE(2, 2, 0, 0));

    __m128i mask = _mm_or_si128(
        gt_hi, _mm_and_si128(eq_hi, gt_lo));

    /* Select a where mask is set; otherwise select b. */
    return _mm_blendv_epi8(b, a, mask);
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_int64(const int64_t* data,
                                         size_t len,
                                         int64_t* out) {
    size_t i = 0u;
    int64_t max_val = *out;

    if (max_val == INT64_MAX) return NO_ERROR;

    __m128i vmax = _mm_set1_epi64x(INT64_MIN);

    /* Process 2 elements per iteration. */
    for (; len - i >= 2u; i += 2u) {
        __m128i v = _mm_loadu_si128(
            (const __m128i*)(data + i));

        vmax = simd_max_epi64_sse41(vmax, v);
    }

    /* Horizontal signed maximum reduction. */
    vmax = simd_max_epi64_sse41(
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

#endif /* SIMD_SSE41_MIN_INT64_INL */
// ================================================================================
// ================================================================================
// eof
