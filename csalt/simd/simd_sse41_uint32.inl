// ================================================================================
// ================================================================================
// - File:    simd_sse41_lsearch_uint16.inl
// - Purpose: SSE4.1 implementation of simd_lsearch_uint16.
//            Searches for the first occurrence of value in an array of
//            uint16_t elements.
//
//            SSE4.1 adds _mm_test_all_zeros which can short-circuit the
//            mask check more efficiently on some microarchitectures, and
//            _mm_blendv_epi8 for branchless selection.  For a simple
//            linear search _mm_cmpeq_epi16 + _mm_movemask_epi8 from
//            SSE2 remains the primary mechanism.  The file is provided
//            as a distinct compilation unit for build system dispatch
//            when SSE4.1 is the highest available feature level.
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
#ifndef CSALT_SIMD_SSE41_UINT32_INL
#define CSALT_SIMD_SSE41_UINT32_INL

#include "c_error.h"

#include <smmintrin.h>   /* SSE4.1 (includes SSSE3, SSE3, SSE2) */
#include <stdint.h>
#include <stddef.h>
// ================================================================================ 
// ================================================================================ 

static size_t simd_lsearch_uint32(const uint32_t* data,
                                  size_t          len,
                                  uint32_t        value) {
    if (data == NULL || len == 0u) return SIZE_MAX;
 
    const size_t elems_per_reg = 4u;
 
#if defined(__SSE4_1__)
    if (len >= elems_per_reg) {
        __m128i target = _mm_set1_epi32((int32_t)value);
 
        size_t i = 0u;
        for (; i + elems_per_reg <= len; i += elems_per_reg) {
            __m128i chunk = _mm_loadu_si128((const __m128i*)(data + i));
            __m128i cmp   = _mm_cmpeq_epi32(chunk, target);
 
            /* _mm_test_all_zeros avoids movemask when no lane matched */
            if (!_mm_test_all_zeros(cmp, cmp)) {
                int mask = _mm_movemask_epi8(cmp);
                return i + (size_t)(__builtin_ctz((unsigned)mask) / 4u);
            }
        }
 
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

static inline error_code_t simd_min_uint32(const uint32_t* data,
                                           size_t          len,
                                           uint32_t*       out) {
    uint32_t cur_min = *out;
    size_t   i       = 0u;
 
    if (len >= 4u) {
        __m128i vmin = _mm_set1_epi32((int)0xFFFFFFFF);
 
        for (; i + 4u <= len; i += 4u) {
            __m128i v = _mm_loadu_si128((const __m128i*)(data + i));
            vmin = _mm_min_epu32(vmin, v);
        }
 
        /* Horizontal reduction: 4 → 2 → 1 */
        __m128i shifted = _mm_srli_si128(vmin, 8);
        vmin = _mm_min_epu32(vmin, shifted);
        shifted = _mm_srli_si128(vmin, 4);
        vmin = _mm_min_epu32(vmin, shifted);
 
        uint32_t lane_min = (uint32_t)_mm_cvtsi128_si32(vmin);
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == 0u) { *out = 0u; return NO_ERROR; }
    }
 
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

        vmax = _mm_max_epu32(vmax, v);
    }

    /* Horizontal unsigned maximum reduction. */
    vmax = _mm_max_epu32(vmax, _mm_srli_si128(vmax, 8));
    vmax = _mm_max_epu32(vmax, _mm_srli_si128(vmax, 4));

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
                _mm_cvtepu32_epi64(v)
            );

            acc_hi = _mm_add_epi64(
                acc_hi,
                _mm_cvtepu32_epi64(
                    _mm_srli_si128(v, 8)
                )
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
#endif /* CSALT_SIMD_SSE41_UINT32_INL */

