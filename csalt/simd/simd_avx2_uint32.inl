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
#ifndef CSALT_SIMD_AVX2_UINT32_INL
#define CSALT_SIMD_AVX2_UINT32_INL

#include "c_error.h" 

#include <immintrin.h>   /* AVX2 */
#include <stdint.h>
#include <stddef.h>
// ================================================================================ 
// ================================================================================ 

static size_t simd_lsearch_uint32(const uint32_t* data,
                                  size_t          len,
                                  uint32_t        value) {
    if (data == NULL || len == 0u) return SIZE_MAX;
 
    const size_t elems_per_reg = 8u;   /* 256 bits / 32 bits per uint32_t */
 
#if defined(__AVX2__)
    if (len >= elems_per_reg) {
        __m256i target = _mm256_set1_epi32((int32_t)value);
 
        size_t i = 0u;
        for (; i + elems_per_reg <= len; i += elems_per_reg) {
            __m256i chunk = _mm256_loadu_si256((const __m256i*)(data + i));
            __m256i cmp   = _mm256_cmpeq_epi32(chunk, target);
 
            /* movemask produces one bit per byte — 32 bits for 32 bytes.
             * Each uint32_t match sets four consecutive bits. */
            int mask = _mm256_movemask_epi8(cmp);
            if (mask != 0) {
                return i + (size_t)(__builtin_ctz((unsigned)mask) / 4u);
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

static inline error_code_t simd_min_uint32(const uint32_t* data,
                                           size_t          len,
                                           uint32_t*       out) {
    uint32_t cur_min = *out;
    size_t   i       = 0u;
 
    if (len >= 8u) {
        __m256i vmin = _mm256_set1_epi32((int)0xFFFFFFFF);
 
        for (; i + 8u <= len; i += 8u) {
            __m256i v = _mm256_loadu_si256((const __m256i*)(data + i));
            vmin = _mm256_min_epu32(vmin, v);
        }
 
        /* Fold 256 → 128 */
        __m128i lo  = _mm256_castsi256_si128(vmin);
        __m128i hi  = _mm256_extracti128_si256(vmin, 1);
        __m128i v16 = _mm_min_epu32(lo, hi);
 
        /* Horizontal reduction: 4 → 2 → 1 */
        __m128i shifted = _mm_srli_si128(v16, 8);
        v16 = _mm_min_epu32(v16, shifted);
        shifted = _mm_srli_si128(v16, 4);
        v16 = _mm_min_epu32(v16, shifted);
 
        uint32_t lane_min = (uint32_t)_mm_cvtsi128_si32(v16);
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == 0u) { *out = 0u; return NO_ERROR; }
    }
 
    /* Handle 4-element chunk if remaining tail >= 4 */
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

    __m256i vmax = _mm256_setzero_si256();

    /* Process 8 elements per iteration. */
    for (; len - i >= 8u; i += 8u) {
        __m256i v = _mm256_loadu_si256(
            (const __m256i*)(data + i));

        vmax = _mm256_max_epu32(vmax, v);
    }

    /* Fold the 256-bit accumulator into 128 bits. */
    __m128i lo = _mm256_castsi256_si128(vmax);
    __m128i hi = _mm256_extracti128_si256(vmax, 1);
    __m128i max128 = _mm_max_epu32(lo, hi);

    /* Process one additional 128-bit vector if available. */
    if (len - i >= 4u) {
        __m128i v = _mm_loadu_si128(
            (const __m128i*)(data + i));

        max128 = _mm_max_epu32(max128, v);
        i += 4u;
    }

    /* Horizontal unsigned maximum reduction. */
    max128 = _mm_max_epu32(
        max128, _mm_srli_si128(max128, 8));

    max128 = _mm_max_epu32(
        max128, _mm_srli_si128(max128, 4));

    uint32_t vec_max = (uint32_t)_mm_cvtsi128_si32(max128);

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

    const size_t lanes = 8u;

    while (len - i >= lanes) {
        size_t vectors = (len - i) / lanes;

        if (vectors > UINT32_SUM_BATCH_VECTORS) {
            vectors = UINT32_SUM_BATCH_VECTORS;
        }

        __m256i acc_lo = _mm256_setzero_si256();
        __m256i acc_hi = _mm256_setzero_si256();

        for (size_t j = 0u; j < vectors; ++j) {
            __m128i lo = _mm_loadu_si128(
                (const __m128i*)(data + i)
            );

            __m128i hi = _mm_loadu_si128(
                (const __m128i*)(data + i + 4u)
            );

            acc_lo = _mm256_add_epi64(
                acc_lo,
                _mm256_cvtepu32_epi64(lo)
            );

            acc_hi = _mm256_add_epi64(
                acc_hi,
                _mm256_cvtepu32_epi64(hi)
            );

            i += lanes;
        }

        /* Combine the two 256-bit accumulators. */
        __m256i acc = _mm256_add_epi64(acc_lo, acc_hi);

        /* Reduce from four lanes to two lanes. */
        __m128i reduced = _mm_add_epi64(
            _mm256_castsi256_si128(acc),
            _mm256_extracti128_si256(acc, 1)
        );

        /* Reduce from two lanes to one lane. */
        reduced = _mm_add_epi64(
            reduced,
            _mm_srli_si128(reduced, 8)
        );

        uint64_t partial[2];
        _mm_storeu_si128((__m128i*)partial, reduced);

        sum += partial[0];

        if (sum > UINT32_MAX) {
            return NUMERIC_OVERFLOW;
        }
    }

    return _sum_uint32_tail(data, i, len, sum, value);
}
// ================================================================================ 
// ================================================================================ 
#endif /* CSALT_SIMD_AVX2_UINT32_INL */

