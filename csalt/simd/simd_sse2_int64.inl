// ================================================================================
// ================================================================================
// - File:    simd_sse2_min_int64.inl
// - Purpose: SSE2 path for finding the minimum int64_t in a contiguous
//            buffer.  SSE2 lacks any 64-bit compare or min intrinsic, and
//            a 128-bit vector holds only 2 int64 elements, making emulation
//            slower than scalar.  Uses the scalar loop; exists for the
//            per-ISA dispatch convention.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_SSE2_MIN_INT64_INL
#define SIMD_SSE2_MIN_INT64_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>
#include <emmintrin.h>   /* SSE2 */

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
 * @brief Emulates a signed 64-bit SIMD maximum using SSE2.
 */
static inline __m128i simd_max_epi64_sse2(__m128i a, __m128i b) {
    /* Transform only the lower 32 bits of each 64-bit lane. */
    const __m128i sign = _mm_set_epi32(
        0, INT32_MIN,
        0, INT32_MIN);

    __m128i a_cmp = _mm_xor_si128(a, sign);
    __m128i b_cmp = _mm_xor_si128(b, sign);

    /* Signed upper-half and unsigned lower-half comparisons. */
    __m128i gt = _mm_cmpgt_epi32(a_cmp, b_cmp);
    __m128i eq = _mm_cmpeq_epi32(a, b);

    /* Replicate upper-half comparisons within each 64-bit lane. */
    __m128i gt_hi = _mm_shuffle_epi32(
        gt, _MM_SHUFFLE(3, 3, 1, 1));

    __m128i eq_hi = _mm_shuffle_epi32(
        eq, _MM_SHUFFLE(3, 3, 1, 1));

    /* Replicate lower-half comparisons within each 64-bit lane. */
    __m128i gt_lo = _mm_shuffle_epi32(
        gt, _MM_SHUFFLE(2, 2, 0, 0));

    /* a > b if high_a > high_b, or high_a == high_b
       and low_a > low_b. */
    __m128i mask = _mm_or_si128(
        gt_hi, _mm_and_si128(eq_hi, gt_lo));

    /* Select the larger original signed 64-bit operand. */
    return _mm_or_si128(
        _mm_and_si128(mask, a),
        _mm_andnot_si128(mask, b));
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

        vmax = simd_max_epi64_sse2(vmax, v);
    }

    /* Horizontal signed maximum reduction. */
    vmax = simd_max_epi64_sse2(
        vmax, _mm_srli_si128(vmax, 8));

    /* Extract the lowest 64-bit lane. */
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

#endif /* SIMD_SSE2_MIN_INT64_INL */
// ================================================================================
// ================================================================================
// eof
