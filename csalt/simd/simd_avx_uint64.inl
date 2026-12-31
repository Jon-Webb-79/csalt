// ================================================================================
// ================================================================================
// - File:    simd_avx_lsearch_uint16.inl
// - Purpose: AVX (non-AVX2) implementation of simd_lsearch_uint16.
//            Searches for the first occurrence of value in an array of
//            uint16_t elements.
//
//            Plain AVX provides 256-bit floating-point registers but
//            256-bit integer operations are not available until AVX2.
//            This implementation therefore uses two 128-bit SSE2 passes
//            per 256-byte-wide loop iteration, processing 16 uint16_t
//            elements per iteration (2 x 8) via the lower 128-bit lanes
//            of the AVX registers.  This avoids the AVX-SSE transition
//            penalty while still amortising the loop overhead over more
//            elements than the pure SSE2 version.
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
#ifndef CSALT_SIMD_AVX_UINT64_INL
#define CSALT_SIMD_AVX_UINT64_INL

#include "c_error.h"

#include <immintrin.h>   /* AVX */
#include <smmintrin.h>   /* SSE4.1 _mm_cmpeq_epi64 */
#include <stdint.h>
#include <stddef.h>
// ================================================================================ 
// ================================================================================ 

static size_t simd_lsearch_uint64(const uint64_t* data,
                                  size_t          len,
                                  uint64_t        value) {
    if (data == NULL || len == 0u) return SIZE_MAX;
 
    const size_t elems_per_iter = 4u;
    const size_t elems_per_reg  = 2u;
 
#if defined(__AVX__)
    if (len >= elems_per_iter) {
        __m128i target = _mm_set1_epi64x((int64_t)value);
 
        size_t i = 0u;
        for (; i + elems_per_iter <= len; i += elems_per_iter) {
            __m128i lo = _mm_loadu_si128((const __m128i*)(data + i));
            __m128i hi = _mm_loadu_si128((const __m128i*)(data + i + elems_per_reg));
 
            __m128i cmp_lo = _mm_cmpeq_epi64(lo, target);
            __m128i cmp_hi = _mm_cmpeq_epi64(hi, target);
 
            int mask_lo = _mm_movemask_epi8(cmp_lo);
            int mask_hi = _mm_movemask_epi8(cmp_hi);
 
            if (mask_lo != 0) {
                return i + (size_t)(__builtin_ctz((unsigned)mask_lo) / 8u);
            }
            if (mask_hi != 0) {
                return i + elems_per_reg +
                       (size_t)(__builtin_ctz((unsigned)mask_hi) / 8u);
            }
        }
 
        /* Handle remaining full 2-element chunks */
        for (; i + elems_per_reg <= len; i += elems_per_reg) {
            __m128i chunk = _mm_loadu_si128((const __m128i*)(data + i));
            __m128i cmp   = _mm_cmpeq_epi64(chunk, target);
            int     mask  = _mm_movemask_epi8(cmp);
            if (mask != 0) {
                return i + (size_t)(__builtin_ctz((unsigned)mask) / 8u);
            }
        }
 
        /* Scalar remainder */
        for (; i < len; i++) {
            if (data[i] == value) return i;
        }
 
        _mm256_zeroupper();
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
 * @brief Emulates an unsigned 64-bit SIMD maximum using SSE4.2.
 */
static inline __m128i simd_max_epu64_avx(__m128i a, __m128i b) {
    const __m128i sign = _mm_set1_epi64x(INT64_MIN);

    __m128i a_signed = _mm_xor_si128(a, sign);
    __m128i b_signed = _mm_xor_si128(b, sign);

    __m128i mask = _mm_cmpgt_epi64(a_signed, b_signed);

    return _mm_blendv_epi8(b, a, mask);
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_uint64(const uint64_t* data,
                                          size_t len,
                                          uint64_t* out) {
    size_t i = 0u;
    uint64_t max_val = *out;

    if (max_val == UINT64_MAX) return NO_ERROR;

    __m128i vmax0 = _mm_setzero_si128();
    __m128i vmax1 = _mm_setzero_si128();

    /* Process 4 elements per iteration. */
    for (; len - i >= 4u; i += 4u) {
        __m128i v0 = _mm_loadu_si128(
            (const __m128i*)(data + i));

        __m128i v1 = _mm_loadu_si128(
            (const __m128i*)(data + i + 2u));

        vmax0 = simd_max_epu64_avx(vmax0, v0);
        vmax1 = simd_max_epu64_avx(vmax1, v1);
    }

    /* Combine the two accumulators. */
    __m128i vmax = simd_max_epu64_avx(vmax0, vmax1);

    /* Process one additional 128-bit vector if available. */
    if (len - i >= 2u) {
        __m128i v = _mm_loadu_si128(
            (const __m128i*)(data + i));

        vmax = simd_max_epu64_avx(vmax, v);
        i += 2u;
    }

    /* Horizontal unsigned maximum reduction. */
    vmax = simd_max_epu64_avx(
        vmax, _mm_srli_si128(vmax, 8));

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
#endif /* CSALT_SIMD_AVX_UINT64_INL */

