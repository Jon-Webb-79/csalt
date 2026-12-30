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
#ifndef CSALT_SIMD_SSE41_UINT16_INL
#define CSALT_SIMD_SSE41_UINT16_INL

#include "c_error.h"

#include <smmintrin.h>   /* SSE4.1 (includes SSSE3, SSE3, SSE2) */
#include <stdint.h>
#include <stddef.h>
// ================================================================================ 
// ================================================================================ 

static size_t simd_lsearch_uint16(const uint16_t* data,
                                  size_t          len,
                                  uint16_t        value) {
    if (data == NULL || len == 0u) return SIZE_MAX;
 
    const size_t elems_per_reg = 8u;
 
#if defined(__SSE4_1__)
    if (len >= elems_per_reg) {
        __m128i target = _mm_set1_epi16((int16_t)value);
        __m128i zero   = _mm_setzero_si128();
 
        size_t i = 0u;
        for (; i + elems_per_reg <= len; i += elems_per_reg) {
            __m128i chunk = _mm_loadu_si128((const __m128i*)(data + i));
            __m128i cmp   = _mm_cmpeq_epi16(chunk, target);
 
            /* _mm_test_all_zeros returns 1 when (cmp & cmp) == 0,
             * i.e. no match in this chunk — avoids movemask when
             * the common case is no match. */
            if (!_mm_test_all_zeros(cmp, cmp)) {
                int mask = _mm_movemask_epi8(cmp);
                return i + (size_t)(__builtin_ctz((unsigned)mask) / 2u);
            }
            (void)zero;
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

static inline error_code_t simd_min_uint16(const uint16_t* data,
                                           size_t          len,
                                           uint16_t*       out) {
    uint16_t cur_min = *out;
    size_t   i       = 0u;
 
    if (len >= 8u) {
        __m128i vmin = _mm_set1_epi16((short)0xFFFF);
 
        for (; i + 8u <= len; i += 8u) {
            __m128i v = _mm_loadu_si128((const __m128i*)(data + i));
            vmin = _mm_min_epu16(vmin, v);
        }
 
        /* PHMINPOSUW: single instruction horizontal min for 8 × uint16 */
        __m128i minpos   = _mm_minpos_epu16(vmin);
        uint16_t lane_min = (uint16_t)_mm_extract_epi16(minpos, 0);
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

static inline error_code_t simd_max_uint16(const uint16_t* data,
                                          size_t len,
                                          uint16_t* out) {
    size_t i = 0u;
    uint16_t max_val = *out;

    if (max_val == UINT16_MAX) return NO_ERROR;

    __m128i vmax = _mm_setzero_si128();

    /* Process 8 elements per iteration. */
    for (; len - i >= 8u; i += 8u) {
        __m128i v = _mm_loadu_si128(
            (const __m128i*)(data + i));

        vmax = _mm_max_epu16(vmax, v);
    }

    /* Horizontal unsigned maximum reduction. */
    vmax = _mm_max_epu16(vmax, _mm_srli_si128(vmax, 8));
    vmax = _mm_max_epu16(vmax, _mm_srli_si128(vmax, 4));
    vmax = _mm_max_epu16(vmax, _mm_srli_si128(vmax, 2));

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
#endif /* CSALT_SIMD_SSE41_UINT16_INL */

