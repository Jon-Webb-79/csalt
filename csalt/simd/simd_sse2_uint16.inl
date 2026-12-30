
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
#ifndef CSALT_SIMD_SSE2_UINT16_INL
#define CSALT_SIMD_SSE2_UINT16_INL
// ================================================================================ 
// ================================================================================ 

#include "c_error.h"

#include <emmintrin.h>   /* SSE2 */
#include <stdint.h>
#include <stddef.h>
// ================================================================================ 
// ================================================================================ 

static size_t simd_lsearch_uint16(const uint16_t* data,
                                  size_t          len,
                                  uint16_t        value) {
    if (data == NULL || len == 0u) return SIZE_MAX;
 
    const size_t elems_per_reg = 8u;   /* 128 bits / 16 bits per uint16_t */
 
#if defined(__SSE2__)
    if (len >= elems_per_reg) {
        __m128i target = _mm_set1_epi16((int16_t)value);
 
        size_t i = 0u;
        for (; i + elems_per_reg <= len; i += elems_per_reg) {
            __m128i chunk = _mm_loadu_si128((const __m128i*)(data + i));
            __m128i cmp   = _mm_cmpeq_epi16(chunk, target);
 
            /* movemask produces one bit per byte — 16 bits for 16 bytes.
             * Each uint16_t match sets two consecutive bits. */
            int mask = _mm_movemask_epi8(cmp);
            if (mask != 0) {
                /* __builtin_ctz finds lowest set bit (byte offset).
                 * Divide by 2 to convert byte offset to element offset. */
                return i + (size_t)(__builtin_ctz((unsigned)mask) / 2u);
            }
        }
 
        /* Scalar remainder for the last < 8 elements */
        for (; i < len; i++) {
            if (data[i] == value) return i;
        }
        return SIZE_MAX;
    }
#endif
 
    /* Scalar fallback for short arrays or when SSE2 is unavailable */
    for (size_t i = 0u; i < len; i++) {
        if (data[i] == value) return i;
    }
    return SIZE_MAX;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_min_uint16(const uint16_t* data,
                                           size_t          len,
                                           uint16_t*       out) {
    uint16_t cur_min = *out;             /* caller seeds with UINT16_MAX */
    size_t   i       = 0u;
 
    if (len >= 8u) {
        /* Bias: XOR with 0x8000 maps unsigned [0,65535] → signed [-32768,32767] */
        __m128i bias = _mm_set1_epi16((short)0x8000);
 
        /* Seed: UINT16_MAX ^ 0x8000 = 0x7FFF (signed max) */
        __m128i vmin = _mm_set1_epi16((short)0x7FFF);
 
        for (; i + 8u <= len; i += 8u) {
            __m128i v = _mm_loadu_si128((const __m128i*)(data + i));
            v = _mm_xor_si128(v, bias);
            vmin = _mm_min_epi16(vmin, v);
        }
 
        /* Horizontal reduction: 8 → 4 → 2 → 1 */
        __m128i shifted = _mm_srli_si128(vmin, 8);
        vmin = _mm_min_epi16(vmin, shifted);
        shifted = _mm_srli_si128(vmin, 4);
        vmin = _mm_min_epi16(vmin, shifted);
        shifted = _mm_srli_si128(vmin, 2);
        vmin = _mm_min_epi16(vmin, shifted);
 
        /* Convert back to unsigned */
        uint16_t lane_min = (uint16_t)(_mm_extract_epi16(vmin, 0) ^ 0x8000);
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

    const __m128i sign = _mm_set1_epi16(INT16_MIN);
    __m128i vmax = sign;

    /* Process 8 elements per iteration. */
    for (; len - i >= 8u; i += 8u) {
        __m128i v = _mm_loadu_si128(
            (const __m128i*)(data + i));

        v = _mm_xor_si128(v, sign);
        vmax = _mm_max_epi16(vmax, v);
    }

    /* Horizontal signed maximum reduction. */
    vmax = _mm_max_epi16(vmax, _mm_srli_si128(vmax, 8));
    vmax = _mm_max_epi16(vmax, _mm_srli_si128(vmax, 4));
    vmax = _mm_max_epi16(vmax, _mm_srli_si128(vmax, 2));

    /* Reverse the sign-bit transformation. */
    vmax = _mm_xor_si128(vmax, sign);

    uint16_t vec_max = (uint16_t)_mm_extract_epi16(vmax, 0);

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
#endif /* CSALT_SIMD_SSE2_UINT16_INL */

