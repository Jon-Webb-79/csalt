// ================================================================================
// ================================================================================
// - File:    simd_avx512_lsearch_uint16.inl
// - Purpose: AVX-512 implementation of simd_lsearch_uint16.
//            Searches for the first occurrence of value in an array of
//            uint16_t elements using AVX-512BW 512-bit integer comparisons.
//
//            AVX-512BW provides _mm512_cmpeq_epi16_mask which compares
//            32 uint16_t lanes simultaneously and writes the result
//            directly into a 32-bit k-register mask, eliminating the
//            movemask step required by AVX2.  _tzcnt_u32 on the mask
//            gives the element index of the first match directly without
//            the divide-by-2 needed for byte masks.
//
//            Requires: AVX-512F + AVX-512BW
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
#ifndef CSALT_SIMD_AVX512_UINT32_INL
#define CSALT_SIMD_AVX512_UINT32_INL

#include "c_error.h"

#include <immintrin.h>   /* AVX-512 */
#include <stdint.h>
#include <stddef.h>
// ================================================================================ 
// ================================================================================ 

static size_t simd_lsearch_uint32(const uint32_t* data,
                                  size_t          len,
                                  uint32_t        value) {
    if (data == NULL || len == 0u) return SIZE_MAX;
 
    const size_t elems_per_reg = 16u;  /* 512 bits / 32 bits per uint32_t */
 
#if defined(__AVX512F__)
    if (len >= elems_per_reg) {
        __m512i target = _mm512_set1_epi32((int32_t)value);
 
        size_t i = 0u;
        for (; i + elems_per_reg <= len; i += elems_per_reg) {
            __m512i   chunk = _mm512_loadu_si512((const __m512i*)(data + i));
            /* k-register mask: bit N set if lane N matched.
             * No divide needed — bit directly maps to element index. */
            __mmask16 mask  = _mm512_cmpeq_epi32_mask(chunk, target);
            if (mask != 0u) {
                return i + (size_t)_tzcnt_u32((uint32_t)mask);
            }
        }
 
        /* Handle remaining full AVX2 chunks (8 elements) */
        if (i + 8u <= len) {
            __m256i target256 = _mm256_set1_epi32((int32_t)value);
            for (; i + 8u <= len; i += 8u) {
                __m256i chunk = _mm256_loadu_si256((const __m256i*)(data + i));
                __m256i cmp   = _mm256_cmpeq_epi32(chunk, target256);
                int     mask  = _mm256_movemask_epi8(cmp);
                if (mask != 0) {
                    return i + (size_t)(__builtin_ctz((unsigned)mask) / 4u);
                }
            }
        }
 
        /* Handle remaining full SSE2 chunks (4 elements) */
        __m128i target128 = _mm_set1_epi32((int32_t)value);
        for (; i + 4u <= len; i += 4u) {
            __m128i chunk = _mm_loadu_si128((const __m128i*)(data + i));
            __m128i cmp   = _mm_cmpeq_epi32(chunk, target128);
            int     mask  = _mm_movemask_epi8(cmp);
            if (mask != 0) {
                return i + (size_t)(__builtin_ctz((unsigned)mask) / 4u);
            }
        }
 
        /* Scalar remainder */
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
 
    if (len >= 16u) {
        __m512i vmin = _mm512_set1_epi32((int)0xFFFFFFFF);
 
        for (; i + 16u <= len; i += 16u) {
            __m512i v = _mm512_loadu_si512((const void*)(data + i));
            vmin = _mm512_min_epu32(vmin, v);
        }
 
        /* Fold 512 → 256 → 128 */
        __m256i lo256 = _mm512_castsi512_si256(vmin);
        __m256i hi256 = _mm512_extracti64x4_epi64(vmin, 1);
        __m256i v32   = _mm256_min_epu32(lo256, hi256);
 
        __m128i lo128 = _mm256_castsi256_si128(v32);
        __m128i hi128 = _mm256_extracti128_si256(v32, 1);
        __m128i v16   = _mm_min_epu32(lo128, hi128);
 
        /* Horizontal reduction: 4 → 2 → 1 */
        __m128i shifted = _mm_srli_si128(v16, 8);
        v16 = _mm_min_epu32(v16, shifted);
        shifted = _mm_srli_si128(v16, 4);
        v16 = _mm_min_epu32(v16, shifted);
 
        uint32_t lane_min = (uint32_t)_mm_cvtsi128_si32(v16);
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == 0u) { *out = 0u; return NO_ERROR; }
    }
 
    /* Handle 8-element chunk */
    if (i + 8u <= len) {
        __m256i vmin = _mm256_set1_epi32((int)cur_min);
        __m256i v    = _mm256_loadu_si256((const __m256i*)(data + i));
        vmin = _mm256_min_epu32(vmin, v);
        i += 8u;
 
        __m128i lo  = _mm256_castsi256_si128(vmin);
        __m128i hi  = _mm256_extracti128_si256(vmin, 1);
        __m128i v16 = _mm_min_epu32(lo, hi);
 
        __m128i shifted = _mm_srli_si128(v16, 8);
        v16 = _mm_min_epu32(v16, shifted);
        shifted = _mm_srli_si128(v16, 4);
        v16 = _mm_min_epu32(v16, shifted);
 
        uint32_t lane_min = (uint32_t)_mm_cvtsi128_si32(v16);
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == 0u) { *out = 0u; return NO_ERROR; }
    }
 
    /* Handle 4-element chunk */
    if (i + 4u <= len) {
        __m128i vmin = _mm_set1_epi32((int)cur_min);
        __m128i v    = _mm_loadu_si128((const __m128i*)(data + i));
        vmin = _mm_min_epu32(vmin, v);
        i += 4u;
 
        __m128i shifted = _mm_srli_si128(vmin, 8);
        vmin = _mm_min_epu32(vmin, shifted);
        shifted = _mm_srli_si128(vmin, 4);
        vmin = _mm_min_epu32(vmin, shifted);
 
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

static inline error_code_t simd_max_uint32(const uint32_t* data,
                                          size_t len,
                                          uint32_t* out) {
    size_t i = 0u;
    uint32_t max_val = *out;

    if (max_val == UINT32_MAX) return NO_ERROR;

    __m512i vmax = _mm512_setzero_si512();

    /* Process 16 elements per iteration. */
    for (; len - i >= 16u; i += 16u) {
        __m512i v = _mm512_loadu_si512(
            (const void*)(data + i));

        vmax = _mm512_max_epu32(vmax, v);
    }

    /* Process remaining elements using a masked load. */
    size_t remaining = len - i;

    if (remaining > 0u) {
        __mmask16 mask = (__mmask16)(
            (UINT32_C(1) << remaining) - UINT32_C(1));

        __m512i v = _mm512_maskz_loadu_epi32(
            mask,
            (const void*)(data + i));

        vmax = _mm512_max_epu32(vmax, v);
    }

    /* Horizontal unsigned maximum reduction. */
    uint32_t vec_max = _mm512_reduce_max_epu32(vmax);

    if (vec_max > max_val) max_val = vec_max;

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

    const size_t lanes = 16u;

    while (len - i >= lanes) {
        size_t vectors = (len - i) / lanes;

        if (vectors > UINT32_SUM_BATCH_VECTORS) {
            vectors = UINT32_SUM_BATCH_VECTORS;
        }

        __m512i acc_lo = _mm512_setzero_si512();
        __m512i acc_hi = _mm512_setzero_si512();

        for (size_t j = 0u; j < vectors; ++j) {
            __m256i lo = _mm256_loadu_si256(
                (const __m256i*)(data + i)
            );

            __m256i hi = _mm256_loadu_si256(
                (const __m256i*)(data + i + 8u)
            );

            acc_lo = _mm512_add_epi64(
                acc_lo,
                _mm512_cvtepu32_epi64(lo)
            );

            acc_hi = _mm512_add_epi64(
                acc_hi,
                _mm512_cvtepu32_epi64(hi)
            );

            i += lanes;
        }

        __m512i acc = _mm512_add_epi64(acc_lo, acc_hi);

        sum += (uint64_t)_mm512_reduce_add_epi64(acc);

        if (sum > UINT32_MAX) {
            return NUMERIC_OVERFLOW;
        }
    }

    return _sum_uint32_tail(data, i, len, sum, value);
}
// ================================================================================ 
// ================================================================================ 
#endif /* CSALT_SIMD_AVX512_UINT32_INL */

