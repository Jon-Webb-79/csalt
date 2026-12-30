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
#ifndef CSALT_SIMD_SSE41_UINT64_INL
#define CSALT_SIMD_SSE41_UINT64_INL

#include "c_error.h"

#include <smmintrin.h>   /* SSE4.1 (includes SSSE3, SSE3, SSE2) */
#include <stdint.h>
#include <stddef.h>
// ================================================================================ 
// ================================================================================ 

static size_t simd_lsearch_uint64(const uint64_t* data,
                                  size_t          len,
                                  uint64_t        value) {
    if (data == NULL || len == 0u) return SIZE_MAX;
 
    const size_t elems_per_reg = 2u;
 
#if defined(__SSE4_1__)
    if (len >= elems_per_reg) {
        __m128i target = _mm_set1_epi64x((int64_t)value);
 
        size_t i = 0u;
        for (; i + elems_per_reg <= len; i += elems_per_reg) {
            __m128i chunk = _mm_loadu_si128((const __m128i*)(data + i));
            __m128i cmp   = _mm_cmpeq_epi64(chunk, target);
 
            /* _mm_test_all_zeros avoids movemask when no lane matched */
            if (!_mm_test_all_zeros(cmp, cmp)) {
                int mask = _mm_movemask_epi8(cmp);
                return i + (size_t)(__builtin_ctz((unsigned)mask) / 8u);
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
 * @brief Emulates an unsigned 64-bit SIMD maximum using SSE4.1.
 */
static inline __m128i simd_max_epu64_sse41(__m128i a, __m128i b) {
    const __m128i sign = _mm_set1_epi32(INT32_MIN);

    __m128i a_signed = _mm_xor_si128(a, sign);
    __m128i b_signed = _mm_xor_si128(b, sign);

    __m128i gt = _mm_cmpgt_epi32(a_signed, b_signed);
    __m128i eq = _mm_cmpeq_epi32(a, b);

    __m128i gt_hi = _mm_shuffle_epi32(
        gt, _MM_SHUFFLE(3, 3, 1, 1));

    __m128i eq_hi = _mm_shuffle_epi32(
        eq, _MM_SHUFFLE(3, 3, 1, 1));

    __m128i gt_lo = _mm_shuffle_epi32(
        gt, _MM_SHUFFLE(2, 2, 0, 0));

    __m128i mask = _mm_or_si128(
        gt_hi, _mm_and_si128(eq_hi, gt_lo));

    /* Select a where mask is set; otherwise select b. */
    return _mm_blendv_epi8(b, a, mask);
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

        vmax = simd_max_epu64_sse41(vmax, v);
    }

    /* Horizontal unsigned maximum reduction. */
    vmax = simd_max_epu64_sse41(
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
// ================================================================================ 
// ================================================================================ 
#endif /* CSALT_SIMD_SSE41_UINT64_INL */

