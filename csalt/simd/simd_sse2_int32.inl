// ================================================================================
// ================================================================================
// - File:    simd_sse2_min_int32.inl
// - Purpose: SSE2 fast path for finding the minimum int32_t in a contiguous
//            buffer.  SSE2 lacks _mm_min_epi32 (that is SSE4.1), so signed
//            min is emulated with _mm_cmplt_epi32 (which is natively signed)
//            and a bitwise blend.  No bias trick is needed.  Processes 4
//            elements per iteration.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_SSE2_MIN_INT32_INL
#define SIMD_SSE2_MIN_INT32_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>
#include <emmintrin.h>   /* SSE2 */

/**
 * Emulated signed 32-bit min for SSE2.
 * _mm_cmplt_epi32 performs signed comparison natively.
 */
static inline __m128i _sse2_min_epi32(__m128i a, __m128i b) {
    __m128i mask = _mm_cmplt_epi32(a, b);   /* -1 where a < b (signed) */
    return _mm_or_si128(_mm_and_si128(mask, a),
                        _mm_andnot_si128(mask, b));
}

static inline error_code_t simd_min_int32(const int32_t* data,
                                          size_t         len,
                                          int32_t*       out) {
    int32_t cur_min = *out;
    size_t  i       = 0u;

    if (len >= 4u) {
        __m128i vmin = _mm_set1_epi32(INT32_MAX);

        for (; i + 4u <= len; i += 4u) {
            __m128i v = _mm_loadu_si128((const __m128i*)(data + i));
            vmin = _sse2_min_epi32(vmin, v);
        }

        /* Horizontal reduction: 4 → 2 → 1 */
        __m128i shifted = _mm_srli_si128(vmin, 8);
        vmin = _sse2_min_epi32(vmin, shifted);
        shifted = _mm_srli_si128(vmin, 4);
        vmin = _sse2_min_epi32(vmin, shifted);

        int32_t lane_min = _mm_cvtsi128_si32(vmin);
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == INT32_MIN) { *out = INT32_MIN; return NO_ERROR; }
    }

    /* Scalar tail */
    for (; i < len; i++) {
        if (data[i] < cur_min) {
            cur_min = data[i];
            if (cur_min == INT32_MIN) { *out = INT32_MIN; return NO_ERROR; }
        }
    }

    *out = cur_min;
    return NO_ERROR;
}

// --------------------------------------------------------------------------------

/**
 * @brief Emulates a signed 32-bit SIMD maximum using SSE2.
 */
static inline __m128i simd_max_epi32_sse2(__m128i a, __m128i b) {
    __m128i mask = _mm_cmpgt_epi32(a, b);

    return _mm_or_si128(
        _mm_and_si128(mask, a),
        _mm_andnot_si128(mask, b));
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_int32(const int32_t* data,
                                         size_t len,
                                         int32_t* out) {
    size_t i = 0u;
    int32_t max_val = *out;

    if (max_val == INT32_MAX) return NO_ERROR;

    __m128i vmax = _mm_set1_epi32(INT32_MIN);

    /* Process 4 elements per iteration. */
    for (; len - i >= 4u; i += 4u) {
        __m128i v = _mm_loadu_si128(
            (const __m128i*)(data + i));

        vmax = simd_max_epi32_sse2(vmax, v);
    }

    /* Horizontal signed maximum reduction. */
    vmax = simd_max_epi32_sse2(
        vmax, _mm_srli_si128(vmax, 8));

    vmax = simd_max_epi32_sse2(
        vmax, _mm_srli_si128(vmax, 4));

    int32_t vec_max = _mm_cvtsi128_si32(vmax);

    if (vec_max > max_val) max_val = vec_max;

    if (max_val == INT32_MAX) {
        *out = max_val;
        return NO_ERROR;
    }

    /* Process remaining elements. */
    for (; i < len; i++) {
        if (data[i] > max_val) {
            max_val = data[i];

            if (max_val == INT32_MAX) break;
        }
    }

    *out = max_val;
    return NO_ERROR;
}

#define INT32_SUM_BATCH_VECTORS 256u

typedef struct {
    uint64_t low;
    uint64_t high;
} int32_sum_accumulator_t;
// ================================================================================

static inline void _sum_int32_accumulate(
    int32_sum_accumulator_t* acc,
    int64_t value
) {
    const uint64_t previous = acc->low;

    acc->low += (uint64_t)value;

    /*
     * Sign-extend the signed 64-bit value into the
     * upper word of the accumulator.
     */
    if (value < 0) {
        acc->high += UINT64_MAX;
    }

    /*
     * Propagate unsigned carry into the upper word.
     */
    if (acc->low < previous) {
        ++acc->high;
    }
}
// ================================================================================

static inline error_code_t _sum_int32_finalize(
    const int32_sum_accumulator_t* acc,
    int32_t* value
) {
    /*
     * Nonnegative result within the int32_t range.
     */
    if (acc->high == 0u &&
        acc->low <= (uint64_t)INT32_MAX) {

        *value = (int32_t)acc->low;
        return NO_ERROR;
    }

    /*
     * Negative result within the int32_t range.
     */
    if (acc->high == UINT64_MAX &&
        acc->low >= UINT64_MAX - (uint64_t)INT32_MAX) {

        *value = -(int32_t)(~acc->low) - 1;
        return NO_ERROR;
    }

    return NUMERIC_OVERFLOW;
}
// ================================================================================

static inline error_code_t _sum_int32_tail(
    const int32_t* data,
    size_t i,
    size_t len,
    int32_sum_accumulator_t acc,
    int32_t* value
) {
    for (; i < len; ++i) {
        _sum_int32_accumulate(&acc, (int64_t)data[i]);
    }

    return _sum_int32_finalize(&acc, value);
}

#include <emmintrin.h>

static inline error_code_t simd_sum_int32(
    const int32_t* data,
    size_t len,
    int32_t* value
) {
    const size_t lanes = 4u;

    int32_sum_accumulator_t acc = {0u, 0u};

    size_t i = 0u;

    while (len - i >= lanes) {
        __m128i acc_lo = _mm_setzero_si128();
        __m128i acc_hi = _mm_setzero_si128();

        size_t vectors = (len - i) / lanes;

        if (vectors > INT32_SUM_BATCH_VECTORS) {
            vectors = INT32_SUM_BATCH_VECTORS;
        }

        for (size_t j = 0u; j < vectors; ++j) {
            __m128i v = _mm_loadu_si128(
                (const __m128i*)(data + i)
            );

            __m128i sign = _mm_srai_epi32(v, 31);

            __m128i lo = _mm_unpacklo_epi32(v, sign);
            __m128i hi = _mm_unpackhi_epi32(v, sign);

            acc_lo = _mm_add_epi64(acc_lo, lo);
            acc_hi = _mm_add_epi64(acc_hi, hi);

            i += lanes;
        }

        __m128i total = _mm_add_epi64(acc_lo, acc_hi);

        total = _mm_add_epi64(
            total,
            _mm_srli_si128(total, 8)
        );

        int64_t batch_sum;

        _mm_storel_epi64(
            (__m128i*)&batch_sum,
            total
        );

        _sum_int32_accumulate(&acc, batch_sum);
    }

    return _sum_int32_tail(data, i, len, acc, value);
}

#endif /* SIMD_SSE2_MIN_INT32_INL */
// ================================================================================
// ================================================================================
// eof
