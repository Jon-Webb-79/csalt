// ================================================================================
// ================================================================================
// - File:    simd_avx2_min_int8.inl
// - Purpose: AVX2 fast path for finding the minimum int8_t in a contiguous
//            buffer.  Processes 32 bytes per iteration using _mm256_min_epi8.
//            Early-exits when the running minimum reaches INT8_MIN (-128).
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_AVX2_MIN_INT8_INL
#define SIMD_AVX2_MIN_INT8_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>
#include <immintrin.h>   /* AVX2 */

static inline error_code_t simd_min_int8(const int8_t* data,
                                         size_t        len,
                                         int8_t*       out) {
    int8_t cur_min = *out;
    size_t i       = 0u;

    if (len >= 32u) {
        __m256i vmin = _mm256_set1_epi8((char)0x7F);   /* INT8_MAX */

        for (; i + 32u <= len; i += 32u) {
            __m256i v = _mm256_loadu_si256((const __m256i*)(data + i));
            vmin = _mm256_min_epi8(vmin, v);
        }

        /* Fold 256 → 128 */
        __m128i lo  = _mm256_castsi256_si128(vmin);
        __m128i hi  = _mm256_extracti128_si256(vmin, 1);
        __m128i v16 = _mm_min_epi8(lo, hi);

        /* Horizontal reduction: 16 → 8 → 4 → 2 → 1 */
        __m128i shifted = _mm_srli_si128(v16, 8);
        v16 = _mm_min_epi8(v16, shifted);
        shifted = _mm_srli_si128(v16, 4);
        v16 = _mm_min_epi8(v16, shifted);
        shifted = _mm_srli_si128(v16, 2);
        v16 = _mm_min_epi8(v16, shifted);
        shifted = _mm_srli_si128(v16, 1);
        v16 = _mm_min_epi8(v16, shifted);

        int8_t lane_min = (int8_t)(_mm_extract_epi8(v16, 0));
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == INT8_MIN) { *out = INT8_MIN; return NO_ERROR; }
    }

    /* Handle 16-byte chunk if remaining tail >= 16 */
    if (i + 16u <= len) {
        __m128i vmin = _mm_set1_epi8((char)cur_min);
        __m128i v    = _mm_loadu_si128((const __m128i*)(data + i));
        vmin = _mm_min_epi8(vmin, v);
        i += 16u;

        __m128i shifted = _mm_srli_si128(vmin, 8);
        vmin = _mm_min_epi8(vmin, shifted);
        shifted = _mm_srli_si128(vmin, 4);
        vmin = _mm_min_epi8(vmin, shifted);
        shifted = _mm_srli_si128(vmin, 2);
        vmin = _mm_min_epi8(vmin, shifted);
        shifted = _mm_srli_si128(vmin, 1);
        vmin = _mm_min_epi8(vmin, shifted);

        int8_t lane_min = (int8_t)(_mm_extract_epi8(vmin, 0));
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == INT8_MIN) { *out = INT8_MIN; return NO_ERROR; }
    }

    /* Scalar tail */
    for (; i < len; i++) {
        if (data[i] < cur_min) {
            cur_min = data[i];
            if (cur_min == INT8_MIN) { *out = INT8_MIN; return NO_ERROR; }
        }
    }

    *out = cur_min;
    return NO_ERROR;
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_int8(const int8_t* data,
                                        size_t len,
                                        int8_t* out) {
    size_t i = 0u;
    int8_t max_val = *out;

    if (max_val == INT8_MAX) return NO_ERROR;

    __m256i vmax = _mm256_set1_epi8(INT8_MIN);

    /* Process 32 elements per iteration. */
    for (; len - i >= 32u; i += 32u) {
        __m256i v = _mm256_loadu_si256(
            (const __m256i*)(data + i));

        vmax = _mm256_max_epi8(vmax, v);
    }

    /* Fold the 256-bit accumulator into 128 bits. */
    __m128i lo = _mm256_castsi256_si128(vmax);
    __m128i hi = _mm256_extracti128_si256(vmax, 1);
    __m128i max128 = _mm_max_epi8(lo, hi);

    /* Process one additional 128-bit vector if available. */
    if (len - i >= 16u) {
        __m128i v = _mm_loadu_si128(
            (const __m128i*)(data + i));

        max128 = _mm_max_epi8(max128, v);
        i += 16u;
    }

    /* Horizontal signed maximum reduction. */
    max128 = _mm_max_epi8(
        max128, _mm_srli_si128(max128, 8));

    max128 = _mm_max_epi8(
        max128, _mm_srli_si128(max128, 4));

    max128 = _mm_max_epi8(
        max128, _mm_srli_si128(max128, 2));

    max128 = _mm_max_epi8(
        max128, _mm_srli_si128(max128, 1));

    int lane = _mm_extract_epi8(max128, 0);
    int8_t vec_max = (int8_t)(
        lane > INT8_MAX ? lane - 256 : lane);

    if (vec_max > max_val) max_val = vec_max;

    if (max_val == INT8_MAX) {
        *out = max_val;
        return NO_ERROR;
    }

    /* Process remaining elements. */
    for (; i < len; i++) {
        if (data[i] > max_val) {
            max_val = data[i];

            if (max_val == INT8_MAX) break;
        }
    }

    *out = max_val;
    return NO_ERROR;
}

#endif /* SIMD_AVX2_MIN_INT8_INL */
// ================================================================================
// ================================================================================
// eof
