// ================================================================================
// ================================================================================
// - File:    simd_avx2_min_int64.inl
// - Purpose: AVX2 fast path for finding the minimum int64_t in a contiguous
//            buffer.  AVX2 provides _mm256_cmpgt_epi64 which is natively
//            signed — no bias trick is needed (unlike uint64).  Uses
//            cmpgt + blendv to emulate signed 64-bit min.  Processes 4
//            elements per iteration.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_AVX2_MIN_INT64_INL
#define SIMD_AVX2_MIN_INT64_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>
#include <immintrin.h>   /* AVX2 */

/**
 * Emulated signed 64-bit min for AVX2.
 * _mm256_cmpgt_epi64 is natively signed — no bias needed.
 * mask = -1 where a > b, so select b where mask is set, else a.
 */
static inline __m256i _avx2_min_epi64(__m256i a, __m256i b) {
    __m256i a_gt_b = _mm256_cmpgt_epi64(a, b);
    return _mm256_blendv_epi8(a, b, a_gt_b);
}

static inline error_code_t simd_min_int64(const int64_t* data,
                                          size_t         len,
                                          int64_t*       out) {
    int64_t cur_min = *out;
    size_t  i       = 0u;

    if (len >= 4u) {
        __m256i vmin = _mm256_set1_epi64x(INT64_MAX);

        for (; i + 4u <= len; i += 4u) {
            __m256i v = _mm256_loadu_si256((const __m256i*)(data + i));
            vmin = _avx2_min_epi64(vmin, v);
        }

        /* Horizontal reduction: 4 → 2 using 128-bit SSE4.2 _mm_cmpgt_epi64 */
        __m128i lo = _mm256_castsi256_si128(vmin);
        __m128i hi = _mm256_extracti128_si256(vmin, 1);

        __m128i lo_gt_hi = _mm_cmpgt_epi64(lo, hi);
        __m128i v2       = _mm_blendv_epi8(lo, hi, lo_gt_hi);

        /* 2 → 1 */
        __m128i upper   = _mm_srli_si128(v2, 8);
        __m128i v2_gt   = _mm_cmpgt_epi64(v2, upper);
        __m128i v1      = _mm_blendv_epi8(v2, upper, v2_gt);

        int64_t lane_min = (int64_t)_mm_extract_epi64(v1, 0);
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == INT64_MIN) { *out = INT64_MIN; return NO_ERROR; }
    }

    /* Scalar tail */
    for (; i < len; i++) {
        if (data[i] < cur_min) {
            cur_min = data[i];
            if (cur_min == INT64_MIN) { *out = INT64_MIN; return NO_ERROR; }
        }
    }

    *out = cur_min;
    return NO_ERROR;
}

// --------------------------------------------------------------------------------

/**
 * @brief Emulates a signed 64-bit maximum across 256 bits.
 */
static inline __m256i simd_max_epi64_avx2(__m256i a, __m256i b) {
    __m256i mask = _mm256_cmpgt_epi64(a, b);

    return _mm256_blendv_epi8(b, a, mask);
}

// --------------------------------------------------------------------------------

/**
 * @brief Emulates a signed 64-bit maximum across 128 bits.
 */
static inline __m128i simd_max_epi64_avx2_128(__m128i a, __m128i b) {
    __m128i mask = _mm_cmpgt_epi64(a, b);

    return _mm_blendv_epi8(b, a, mask);
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_int64(const int64_t* data,
                                         size_t len,
                                         int64_t* out) {
    size_t i = 0u;
    int64_t max_val = *out;

    if (max_val == INT64_MAX) return NO_ERROR;

    __m256i vmax = _mm256_set1_epi64x(INT64_MIN);

    /* Process 4 elements per iteration. */
    for (; len - i >= 4u; i += 4u) {
        __m256i v = _mm256_loadu_si256(
            (const __m256i*)(data + i));

        vmax = simd_max_epi64_avx2(vmax, v);
    }

    /* Fold the 256-bit accumulator into 128 bits. */
    __m128i lo = _mm256_castsi256_si128(vmax);
    __m128i hi = _mm256_extracti128_si256(vmax, 1);

    __m128i max128 = simd_max_epi64_avx2_128(lo, hi);

    /* Process one additional 128-bit vector if available. */
    if (len - i >= 2u) {
        __m128i v = _mm_loadu_si128(
            (const __m128i*)(data + i));

        max128 = simd_max_epi64_avx2_128(max128, v);
        i += 2u;
    }

    /* Horizontal signed maximum reduction. */
    max128 = simd_max_epi64_avx2_128(
        max128, _mm_srli_si128(max128, 8));

    int64_t vec_max;
    _mm_storel_epi64((__m128i*)&vec_max, max128);

    if (vec_max > max_val) max_val = vec_max;

    if (max_val == INT64_MAX) {
        *out = max_val;
        return NO_ERROR;
    }

    /* Process remaining elements. */
    for (; i < len; i++) {
        if (data[i] > max_val) {
            max_val = data[i];

            if (max_val == INT64_MAX) break;
        }
    }

    *out = max_val;
    return NO_ERROR;
}

#endif /* SIMD_AVX2_MIN_INT64_INL */
// ================================================================================
// ================================================================================
// eof
