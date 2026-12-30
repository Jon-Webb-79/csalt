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
#ifndef CSALT_SIMD_AVX2_UINT16_INL
#define CSALT_SIMD_AVX2_UINT16_INL

#include "c_error.h"

#include <immintrin.h>   /* AVX2 */
#include <stdint.h>
#include <stddef.h>
// ================================================================================ 
// ================================================================================ 

static size_t simd_lsearch_uint16(const uint16_t* data,
                                  size_t          len,
                                  uint16_t        value) {
    if (data == NULL || len == 0u) return SIZE_MAX;
 
    const size_t elems_per_reg = 16u;  /* 256 bits / 16 bits per uint16_t */
 
#if defined(__AVX2__)
    if (len >= elems_per_reg) {
        __m256i target = _mm256_set1_epi16((int16_t)value);
 
        size_t i = 0u;
        for (; i + elems_per_reg <= len; i += elems_per_reg) {
            __m256i chunk = _mm256_loadu_si256((const __m256i*)(data + i));
            __m256i cmp   = _mm256_cmpeq_epi16(chunk, target);
 
            /* movemask produces one bit per byte — 32 bits for 32 bytes.
             * Each uint16_t match sets two consecutive bits. */
            int mask = _mm256_movemask_epi8(cmp);
            if (mask != 0) {
                return i + (size_t)(__builtin_ctz((unsigned)mask) / 2u);
            }
        }
 
        /* Handle any remaining full 8-element SSE2 chunks */
        __m128i target128 = _mm_set1_epi16((int16_t)value);
        for (; i + 8u <= len; i += 8u) {
            __m128i chunk = _mm_loadu_si128((const __m128i*)(data + i));
            __m128i cmp   = _mm_cmpeq_epi16(chunk, target128);
            int     mask  = _mm_movemask_epi8(cmp);
            if (mask != 0) {
                return i + (size_t)(__builtin_ctz((unsigned)mask) / 2u);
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

static inline error_code_t simd_min_uint16(const uint16_t* data,
                                           size_t          len,
                                           uint16_t*       out) {
    uint16_t cur_min = *out;
    size_t   i       = 0u;
 
    if (len >= 16u) {
        __m256i vmin = _mm256_set1_epi16((short)0xFFFF);
 
        for (; i + 16u <= len; i += 16u) {
            __m256i v = _mm256_loadu_si256((const __m256i*)(data + i));
            vmin = _mm256_min_epu16(vmin, v);
        }
 
        /* Fold 256 → 128 */
        __m128i lo  = _mm256_castsi256_si128(vmin);
        __m128i hi  = _mm256_extracti128_si256(vmin, 1);
        __m128i v16 = _mm_min_epu16(lo, hi);
 
        /* PHMINPOSUW: horizontal min across 8 × uint16 */
        __m128i minpos    = _mm_minpos_epu16(v16);
        uint16_t lane_min = (uint16_t)_mm_extract_epi16(minpos, 0);
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == 0u) { *out = 0u; return NO_ERROR; }
    }
 
    /* Handle 8-element chunk if remaining tail >= 8 */
    if (i + 8u <= len) {
        __m128i vmin = _mm_set1_epi16((short)cur_min);
        __m128i v    = _mm_loadu_si128((const __m128i*)(data + i));
        vmin = _mm_min_epu16(vmin, v);
        i += 8u;
 
        __m128i minpos    = _mm_minpos_epu16(vmin);
        uint16_t lane_min = (uint16_t)_mm_extract_epi16(minpos, 0);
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

static inline error_code_t simd_max_uint16(const uint16_t* data,
                                          size_t len,
                                          uint16_t* out) {
    size_t i = 0u;
    uint16_t max_val = *out;

    if (max_val == UINT16_MAX) return NO_ERROR;

    __m256i vmax = _mm256_setzero_si256();

    /* Process 16 elements per iteration. */
    for (; len - i >= 16u; i += 16u) {
        __m256i v = _mm256_loadu_si256(
            (const __m256i*)(data + i));

        vmax = _mm256_max_epu16(vmax, v);
    }

    /* Fold the 256-bit accumulator into 128 bits. */
    __m128i lo = _mm256_castsi256_si128(vmax);
    __m128i hi = _mm256_extracti128_si256(vmax, 1);
    __m128i max128 = _mm_max_epu16(lo, hi);

    /* Process one additional 128-bit vector if available. */
    if (len - i >= 8u) {
        __m128i v = _mm_loadu_si128(
            (const __m128i*)(data + i));

        max128 = _mm_max_epu16(max128, v);
        i += 8u;
    }

    /* Horizontal unsigned maximum reduction. */
    max128 = _mm_max_epu16(
        max128, _mm_srli_si128(max128, 8));

    max128 = _mm_max_epu16(
        max128, _mm_srli_si128(max128, 4));

    max128 = _mm_max_epu16(
        max128, _mm_srli_si128(max128, 2));

    uint16_t vec_max = (uint16_t)_mm_extract_epi16(max128, 0);

    if (vec_max > max_val) max_val = vec_max;

    if (max_val == UINT16_MAX) {
        *out = max_val;
        return NO_ERROR;
    }

    /* Process remaining elements. */
    for (; i < len; i++) {
        if (data[i] > max_val) {
            max_val = data[i];

            if (max_val == UINT16_MAX) break;
        }
    }

    *out = max_val;
    return NO_ERROR;
}
// ================================================================================ 
// ================================================================================ 
#endif /* CSALT_SIMD_AVX2_UINT16_INL */

