// ================================================================================
// ================================================================================
// - File:    simd_ssse3_min_int64.inl
// - Purpose: SSSE3 path for finding the minimum int64_t in a contiguous
//            buffer.  SSSE3 still lacks any 64-bit compare or min intrinsic.
//            Uses the scalar loop; exists for the per-ISA dispatch convention.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_SSSE3_MIN_INT64_INL
#define SIMD_SSSE3_MIN_INT64_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>
#include <tmmintrin.h>   /* SSSE3 */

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

#define INT64_SUM_BATCH_VECTORS 256u
// ================================================================================

typedef struct {
    uint64_t low;
    uint64_t high;
} int64_sum_accumulator_t;
// ================================================================================

static inline void _sum_int64_accumulate_words(
    int64_sum_accumulator_t* acc,
    uint64_t low,
    uint64_t high
) {
    const uint64_t previous = acc->low;

    acc->low += low;
    acc->high += high;

    if (acc->low < previous) {
        ++acc->high;
    }
}
// ================================================================================

static inline void _sum_int64_accumulate(
    int64_sum_accumulator_t* acc,
    int64_t value
) {
    const uint64_t low = (uint64_t)value;

    const uint64_t high =
        (value < 0) ? UINT64_MAX : UINT64_C(0);

    _sum_int64_accumulate_words(acc, low, high);
}
// ================================================================================

static inline error_code_t _sum_int64_finalize(
    const int64_sum_accumulator_t* acc,
    int64_t* value
) {
    /*
     * Non-negative result within the signed
     * 64-bit numerical range.
     */
    if (acc->high == UINT64_C(0) &&
        acc->low <= (uint64_t)INT64_MAX) {

        *value = (int64_t)acc->low;

        return NO_ERROR;
    }

    /*
     * Negative result within the signed
     * 64-bit numerical range.
     */
    if (acc->high == UINT64_MAX &&
        acc->low >= UINT64_C(0x8000000000000000)) {

        /*
         * Convert the negative two's complement
         * representation without relying on an
         * implementation-defined unsigned-to-signed
         * conversion or overflowing INT64_MIN.
         */
        *value = -(int64_t)(~acc->low) - INT64_C(1);

        return NO_ERROR;
    }

    return NUMERIC_OVERFLOW;
}
// ================================================================================

static inline error_code_t _sum_int64_tail(
    const int64_t* data,
    size_t i,
    size_t len,
    int64_sum_accumulator_t acc,
    int64_t* value
) {
    for (; i < len; ++i) {
        _sum_int64_accumulate(&acc, data[i]);
    }

    return _sum_int64_finalize(&acc, value);
}

#include <emmintrin.h>
// ================================================================================

static inline __m128i _sum_int64_carry_sse2(
    __m128i a,
    __m128i b,
    __m128i result
) {
    __m128i ab_and = _mm_and_si128(a, b);
    __m128i ab_or = _mm_or_si128(a, b);

    __m128i carry = _mm_or_si128(
        ab_and,
        _mm_andnot_si128(result, ab_or)
    );

    /*
     * Extract the carry-out bit of each
     * unsigned 64-bit accumulator lane.
     */
    return _mm_srli_epi64(carry, 63);
}
// ================================================================================

static inline __m128i _sum_int64_sign_sse2(
    __m128i value
) {
    /*
     * Perform an arithmetic right shift on each
     * signed 32-bit component.
     */
    __m128i sign = _mm_srai_epi32(value, 31);

    /*
     * Replicate the sign of the upper 32-bit
     * component into both halves of each
     * 64-bit lane.
     */
    return _mm_shuffle_epi32(
        sign,
        _MM_SHUFFLE(3, 3, 1, 1)
    );
}

static inline error_code_t simd_sum_int64(
    const int64_t* data,
    size_t len,
    int64_t* value
) {
    const size_t lanes = 2u;

    int64_sum_accumulator_t sum = {
        UINT64_C(0),
        UINT64_C(0)
    };

    size_t i = 0u;

    while (len - i >= lanes) {
        __m128i acc_low = _mm_setzero_si128();
        __m128i acc_high = _mm_setzero_si128();

        size_t vectors = (len - i) / lanes;

        if (vectors > INT64_SUM_BATCH_VECTORS) {
            vectors = INT64_SUM_BATCH_VECTORS;
        }

        for (size_t j = 0u; j < vectors; ++j) {
            __m128i v = _mm_loadu_si128(
                (const __m128i*)(data + i)
            );

            /*
             * Accumulate the lower 64-bit words.
             */
            __m128i next = _mm_add_epi64(acc_low, v);

            /*
             * Determine unsigned carry propagation.
             */
            __m128i carry = _sum_int64_carry_sse2(
                acc_low,
                v,
                next
            );

            /*
             * Sign-extend the signed input elements.
             */
            __m128i sign = _sum_int64_sign_sse2(v);

            /*
             * Accumulate the upper 64-bit words.
             */
            acc_high = _mm_add_epi64(acc_high, sign);
            acc_high = _mm_add_epi64(acc_high, carry);

            acc_low = next;

            i += lanes;
        }

        /*
         * Extract the independent 128-bit
         * accumulator lanes.
         */
        uint64_t partial_low[2];
        uint64_t partial_high[2];

        _mm_storeu_si128(
            (__m128i*)partial_low,
            acc_low
        );

        _mm_storeu_si128(
            (__m128i*)partial_high,
            acc_high
        );

        /*
         * Perform an exact horizontal reduction.
         */
        for (size_t k = 0u; k < lanes; ++k) {
            _sum_int64_accumulate_words(
                &sum,
                partial_low[k],
                partial_high[k]
            );
        }
    }

    return _sum_int64_tail(data, i, len, sum, value);
}

#endif /* SIMD_SSSE3_MIN_INT64_INL */
// ================================================================================
// ================================================================================
// eof
