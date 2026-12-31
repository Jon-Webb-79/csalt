
// ================================================================================
// - File:    simd_sse2_lsearch_uint16.inl
// - Purpose: SSE2 implementation of simd_lsearch_uint16.
//            Searches for the first occurrence of value in an array of
//            uint16_t elements using SSE2 128-bit integer comparisons.
//
//            SSE2 provides _mm_cmpeq_epi16 which compares 8 uint16_t
//            lanes simultaneously.  _mm_movemask_epi8 extracts a 16-bit
//            byte mask from the comparison result; the position of the
//            first set bit divided by 2 gives the element index within
//            the current chunk.
//
//            Returns the zero-based index of the first match, or
//            SIZE_MAX if the value is not found.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    April 27, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================
#ifndef CSALT_SIMD_SSE2_UINT64_INL
#define CSALT_SIMD_SSE2_UINT64_INL
// ================================================================================ 
// ================================================================================ 

#include "c_error.h"

#include <emmintrin.h>   /* SSE2 */
#include <stdint.h>
#include <stddef.h>
// ================================================================================ 
// ================================================================================ 

/**
 * Compare 2 uint64_t lanes for equality using SSE2 32-bit comparisons.
 * Returns a mask vector with 0xFFFFFFFFFFFFFFFF in matching lanes and
 * 0x0000000000000000 in non-matching lanes.
 */
static inline __m128i _sse2_cmpeq_epi64(__m128i a, __m128i b) {
    /* Compare both 32-bit halves of each 64-bit lane */
    __m128i cmp32 = _mm_cmpeq_epi32(a, b);
    /* AND each lane with its neighbour: both halves must match.
     * _mm_and_si128(cmp32, _mm_shuffle_epi32(cmp32, 0xB1)) swaps the
     * two 32-bit words within each 64-bit lane (0xB1 = 10110001b) and
     * ANDs them so the result is all-ones only when both halves matched. */
    return _mm_and_si128(cmp32, _mm_shuffle_epi32(cmp32, 0xB1));
}
 
// ================================================================================
// Public interface
// ================================================================================
 
static size_t simd_lsearch_uint64(const uint64_t* data,
                                  size_t          len,
                                  uint64_t        value) {
    if (data == NULL || len == 0u) return SIZE_MAX;
 
    const size_t elems_per_reg = 2u;   /* 128 bits / 64 bits per uint64_t */
 
#if defined(__SSE2__)
    if (len >= elems_per_reg) {
        /* Broadcast target into both 64-bit lanes */
        __m128i target = _mm_set1_epi64x((int64_t)value);
 
        size_t i = 0u;
        for (; i + elems_per_reg <= len; i += elems_per_reg) {
            __m128i chunk = _mm_loadu_si128((const __m128i*)(data + i));
            __m128i cmp   = _sse2_cmpeq_epi64(chunk, target);
 
            /* movemask produces one bit per byte — 16 bits for 16 bytes.
             * Each uint64_t match sets 8 consecutive bits. */
            int mask = _mm_movemask_epi8(cmp);
            if (mask != 0) {
                return i + (size_t)(__builtin_ctz((unsigned)mask) / 8u);
            }
        }
 
        /* Scalar remainder for the last < 2 elements */
        for (; i < len; i++) {
            if (data[i] == value) return i;
        }
        return SIZE_MAX;
    }
#endif
 
    for (size_t i = 0u; i < len; i++) {
        if (data[i] == value) return i;
    }
    return SIZE_MAX;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_min_uint64(const uint64_t* data,
                                           size_t          len,
                                           uint64_t*       out) {
    uint64_t cur_min = *out;
 
    for (size_t i = 0u; i < len; i++) {
        if (data[i] < cur_min) {
            cur_min = data[i];
            if (cur_min == 0u) { *out = 0u; return NO_ERROR; }
        }
    }
 
    *out = cur_min;
    return NO_ERROR;
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Emulates an unsigned 64-bit SIMD maximum using SSE2.
 */
static inline __m128i simd_max_epu64_sse2(__m128i a, __m128i b) {
    const __m128i sign = _mm_set1_epi32(INT32_MIN);

    /* Transform unsigned 32-bit ordering into signed ordering. */
    __m128i a_signed = _mm_xor_si128(a, sign);
    __m128i b_signed = _mm_xor_si128(b, sign);

    /* Compare individual 32-bit portions. */
    __m128i gt = _mm_cmpgt_epi32(a_signed, b_signed);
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

    /* Select the larger original unsigned 64-bit operand. */
    return _mm_or_si128(
        _mm_and_si128(mask, a),
        _mm_andnot_si128(mask, b));
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_uint64(const uint64_t* data,
                                          size_t len,
                                          uint64_t* out) {
    size_t i = 0u;
    uint64_t max_val = *out;

    if (max_val == UINT64_MAX) return NO_ERROR;

    __m128i vmax = _mm_setzero_si128();

    /* Process 2 elements per iteration. */
    for (; len - i >= 2u; i += 2u) {
        __m128i v = _mm_loadu_si128(
            (const __m128i*)(data + i));

        vmax = simd_max_epu64_sse2(vmax, v);
    }

    /* Horizontal unsigned maximum reduction. */
    vmax = simd_max_epu64_sse2(
        vmax, _mm_srli_si128(vmax, 8));

    /* Extract the lowest 64-bit lane portably. */
    uint64_t vec_max;
    _mm_storel_epi64((__m128i*)&vec_max, vmax);

    if (vec_max > max_val) max_val = vec_max;

    if (max_val == UINT64_MAX) {
        *out = max_val;
        return NO_ERROR;
    }

    /* Process remaining elements. */
    for (; i < len; i++) {
        if (data[i] > max_val) {
            max_val = data[i];

            if (max_val == UINT64_MAX) break;
        }
    }

    *out = max_val;
    return NO_ERROR;
}
// -------------------------------------------------------------------------------- 

#define UINT64_SUM_BATCH_VECTORS 256u

static inline bool _sum_uint64_checked_add(
    uint64_t* sum,
    uint64_t value
) {
    if (value > UINT64_MAX - *sum) {
        return false;
    }

    *sum += value;

    return true;
}
// ================================================================================

static inline error_code_t _sum_uint64_tail(
    const uint64_t* data,
    size_t i,
    size_t len,
    uint64_t sum,
    uint64_t* value
) {
    for (; i < len; ++i) {
        if (!_sum_uint64_checked_add(&sum, data[i])) {
            return NUMERIC_OVERFLOW;
        }
    }

    *value = sum;

    return NO_ERROR;
}
// -------------------------------------------------------------------------------- 

#include <emmintrin.h>

static inline __m128i _sum_uint64_carry_sse2(
    __m128i a,
    __m128i b,
    __m128i result
) {
    __m128i ab_and = _mm_and_si128(a, b);
    __m128i ab_or = _mm_or_si128(a, b);

    return _mm_or_si128(
        ab_and,
        _mm_andnot_si128(result, ab_or)
    );
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_uint64(
    const uint64_t* data,
    size_t len,
    uint64_t* value
) {
    const size_t lanes = 2u;

    uint64_t sum = 0u;
    size_t i = 0u;

    while (len - i >= lanes) {
        __m128i acc = _mm_setzero_si128();
        __m128i overflow = _mm_setzero_si128();

        size_t vectors = (len - i) / lanes;

        if (vectors > UINT64_SUM_BATCH_VECTORS) {
            vectors = UINT64_SUM_BATCH_VECTORS;
        }

        for (size_t j = 0u; j < vectors; ++j) {
            __m128i v = _mm_loadu_si128(
                (const __m128i*)(data + i)
            );

            __m128i next = _mm_add_epi64(acc, v);

            __m128i carry = _sum_uint64_carry_sse2(
                acc,
                v,
                next
            );

            overflow = _mm_or_si128(overflow, carry);

            acc = next;
            i += lanes;
        }

        /*
         * Check the accumulated carry-out bits.
         */
        if (_mm_movemask_pd(
                _mm_castsi128_pd(overflow)
            ) != 0) {

            return NUMERIC_OVERFLOW;
        }

        /*
         * Perform a checked horizontal reduction.
         */
        uint64_t partial[2];

        _mm_storeu_si128(
            (__m128i*)partial,
            acc
        );

        for (size_t k = 0u; k < lanes; ++k) {
            if (!_sum_uint64_checked_add(
                    &sum,
                    partial[k]
                )) {

                return NUMERIC_OVERFLOW;
            }
        }
    }

    return _sum_uint64_tail(data, i, len, sum, value);
}
// ================================================================================ 
// ================================================================================ 
#endif /* CSALT_SIMD_SSE2_UINT64_INL */

