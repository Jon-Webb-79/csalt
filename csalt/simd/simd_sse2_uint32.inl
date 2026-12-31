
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
#ifndef CSALT_SIMD_SSE2_UINT32_INL
#define CSALT_SIMD_SSE2_UINT32_INL
// ================================================================================ 
// ================================================================================ 

#include "c_error.h"

#include <emmintrin.h>   /* SSE2 */
#include <stdint.h>
#include <stddef.h>
// ================================================================================ 
// ================================================================================ 

static size_t simd_lsearch_uint32(const uint32_t* data,
                                  size_t          len,
                                  uint32_t        value) {
    if (data == NULL || len == 0u) return SIZE_MAX;
 
    const size_t elems_per_reg = 4u;   /* 128 bits / 32 bits per uint32_t */
 
#if defined(__SSE2__)
    if (len >= elems_per_reg) {
        __m128i target = _mm_set1_epi32((int32_t)value);
 
        size_t i = 0u;
        for (; i + elems_per_reg <= len; i += elems_per_reg) {
            __m128i chunk = _mm_loadu_si128((const __m128i*)(data + i));
            __m128i cmp   = _mm_cmpeq_epi32(chunk, target);
 
            /* movemask produces one bit per byte — 16 bits for 16 bytes.
             * Each uint32_t match sets four consecutive bits. */
            int mask = _mm_movemask_epi8(cmp);
            if (mask != 0) {
                /* __builtin_ctz finds lowest set bit (byte offset).
                 * Divide by 4 to convert byte offset to element offset. */
                return i + (size_t)(__builtin_ctz((unsigned)mask) / 4u);
            }
        }
 
        /* Scalar remainder for the last < 4 elements */
        for (; i < len; i++) {
            if (data[i] == value) return i;
        }
        return SIZE_MAX;
    }
#endif
 
    /* Scalar fallback */
    for (size_t i = 0u; i < len; i++) {
        if (data[i] == value) return i;
    }
    return SIZE_MAX;
}
// -------------------------------------------------------------------------------- 

static inline __m128i _sse2_min_epu32(__m128i a, __m128i b, __m128i bias) {
    __m128i a_biased = _mm_xor_si128(a, bias);
    __m128i b_biased = _mm_xor_si128(b, bias);
    __m128i mask     = _mm_cmplt_epi32(a_biased, b_biased); /* -1 where a < b */
    return _mm_or_si128(_mm_and_si128(mask, a),
                        _mm_andnot_si128(mask, b));
}
 
static inline error_code_t simd_min_uint32(const uint32_t* data,
                                           size_t          len,
                                           uint32_t*       out) {
    uint32_t cur_min = *out;
    size_t   i       = 0u;
 
    if (len >= 4u) {
        __m128i bias = _mm_set1_epi32((int)0x80000000);
        __m128i vmin = _mm_set1_epi32((int)0xFFFFFFFF);  /* UINT32_MAX */
 
        for (; i + 4u <= len; i += 4u) {
            __m128i v = _mm_loadu_si128((const __m128i*)(data + i));
            vmin = _sse2_min_epu32(vmin, v, bias);
        }
 
        /* Horizontal reduction: 4 → 2 → 1 */
        __m128i shifted = _mm_srli_si128(vmin, 8);
        vmin = _sse2_min_epu32(vmin, shifted, bias);
        shifted = _mm_srli_si128(vmin, 4);
        vmin = _sse2_min_epu32(vmin, shifted, bias);
 
        uint32_t lane_min = (uint32_t)_mm_cvtsi128_si32(vmin);
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == 0u) { *out = 0u; return NO_ERROR; }
    }
 
    /* Scalar tail */
    for (; i < len; i++) {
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
 * @brief Emulates an unsigned 32-bit SIMD maximum using SSE2.
 */
static inline __m128i _simd_max_epu32_sse2(__m128i a, __m128i b) {
    const __m128i sign = _mm_set1_epi32(INT32_MIN);

    __m128i a_signed = _mm_xor_si128(a, sign);
    __m128i b_signed = _mm_xor_si128(b, sign);

    __m128i mask = _mm_cmpgt_epi32(a_signed, b_signed);

    return _mm_or_si128(
        _mm_and_si128(mask, a),
        _mm_andnot_si128(mask, b));
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_uint32(const uint32_t* data,
                                          size_t len,
                                          uint32_t* out) {
    size_t i = 0u;
    uint32_t max_val = *out;

    if (max_val == UINT32_MAX) return NO_ERROR;

    __m128i vmax = _mm_setzero_si128();

    /* Process 4 elements per iteration. */
    for (; len - i >= 4u; i += 4u) {
        __m128i v = _mm_loadu_si128(
            (const __m128i*)(data + i));

        vmax = _simd_max_epu32_sse2(vmax, v);
    }

    /* Horizontal unsigned maximum reduction. */
    vmax = _simd_max_epu32_sse2(
        vmax, _mm_srli_si128(vmax, 8));

    vmax = _simd_max_epu32_sse2(
        vmax, _mm_srli_si128(vmax, 4));

    uint32_t vec_max = (uint32_t)_mm_cvtsi128_si32(vmax);

    if (vec_max > max_val) max_val = vec_max;

    if (max_val == UINT32_MAX) {
        *out = max_val;
        return NO_ERROR;
    }

    /* Process remaining elements. */
    for (; i < len; i++) {
        if (data[i] > max_val) {
            max_val = data[i];

            if (max_val == UINT32_MAX) break;
        }
    }

    *out = max_val;
    return NO_ERROR;
}
// -------------------------------------------------------------------------------- 

#define UINT32_SUM_BATCH_VECTORS 256u

static inline error_code_t _sum_uint32_tail(
    const uint32_t* data,
    size_t i,
    size_t len,
    uint64_t sum,
    uint32_t* out
) {
    if (sum > UINT32_MAX) {
        return NUMERIC_OVERFLOW;
    }

    for (; i < len; ++i) {
        sum += (uint64_t)data[i];

        if (sum > UINT32_MAX) {
            return NUMERIC_OVERFLOW;
        }
    }

    *out = (uint32_t)sum;
    return NO_ERROR;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_uint32(
    const uint32_t* data,
    size_t len,
    uint32_t* value
) {
    size_t i = 0u;
    uint64_t sum = 0u;

    const size_t lanes = 4u;
    const __m128i zero = _mm_setzero_si128();

    while (len - i >= lanes) {
        size_t vectors = (len - i) / lanes;

        if (vectors > UINT32_SUM_BATCH_VECTORS) {
            vectors = UINT32_SUM_BATCH_VECTORS;
        }

        __m128i acc_lo = _mm_setzero_si128();
        __m128i acc_hi = _mm_setzero_si128();

        for (size_t j = 0u; j < vectors; ++j) {
            __m128i v = _mm_loadu_si128(
                (const __m128i*)(data + i)
            );

            acc_lo = _mm_add_epi64(
                acc_lo,
                _mm_unpacklo_epi32(v, zero)
            );

            acc_hi = _mm_add_epi64(
                acc_hi,
                _mm_unpackhi_epi32(v, zero)
            );

            i += lanes;
        }

        __m128i acc = _mm_add_epi64(acc_lo, acc_hi);

        acc = _mm_add_epi64(
            acc,
            _mm_srli_si128(acc, 8)
        );

        uint64_t partial[2];
        _mm_storeu_si128((__m128i*)partial, acc);

        sum += partial[0];

        if (sum > UINT32_MAX) {
            return NUMERIC_OVERFLOW;
        }
    }

    return _sum_uint32_tail(data, i, len, sum, value);
}
// ================================================================================ 
// ================================================================================ 
#endif /* CSALT_SIMD_SSE2_UINT32_INL */

