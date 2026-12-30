// ================================================================================
// ================================================================================
// - File:    simd_avx512_min_int16.inl
// - Purpose: AVX-512BW fast path for finding the minimum int16_t in a
//            contiguous buffer.  Processes 32 elements per iteration using
//            _mm512_min_epi16.  Folds to 128 bits and uses XOR-biased
//            _mm_minpos_epu16 for the horizontal reduction.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_AVX512_MIN_INT16_INL
#define SIMD_AVX512_MIN_INT16_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>
#include <immintrin.h>   /* AVX-512 */

static inline error_code_t simd_min_int16(const int16_t* data,
                                          size_t         len,
                                          int16_t*       out) {
    int16_t cur_min = *out;
    size_t  i       = 0u;

    if (len >= 32u) {
        __m512i vmin = _mm512_set1_epi16((short)0x7FFF);   /* INT16_MAX */

        for (; i + 32u <= len; i += 32u) {
            __m512i v = _mm512_loadu_si512((const void*)(data + i));
            vmin = _mm512_min_epi16(vmin, v);
        }

        /* Fold 512 → 256 → 128 */
        __m256i lo256 = _mm512_castsi512_si256(vmin);
        __m256i hi256 = _mm512_extracti64x4_epi64(vmin, 1);
        __m256i v32   = _mm256_min_epi16(lo256, hi256);

        __m128i lo128 = _mm256_castsi256_si128(v32);
        __m128i hi128 = _mm256_extracti128_si256(v32, 1);
        __m128i v16   = _mm_min_epi16(lo128, hi128);

        __m128i bias   = _mm_set1_epi16((short)0x8000);
        __m128i biased = _mm_xor_si128(v16, bias);
        __m128i minpos = _mm_minpos_epu16(biased);
        int16_t lane_min = (int16_t)((uint16_t)_mm_extract_epi16(minpos, 0) ^ 0x8000u);

        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == INT16_MIN) { *out = INT16_MIN; return NO_ERROR; }
    }

    /* Handle 16-element chunk */
    if (i + 16u <= len) {
        __m256i vmin = _mm256_set1_epi16((short)cur_min);
        __m256i v    = _mm256_loadu_si256((const __m256i*)(data + i));
        vmin = _mm256_min_epi16(vmin, v);
        i += 16u;

        __m128i lo  = _mm256_castsi256_si128(vmin);
        __m128i hi  = _mm256_extracti128_si256(vmin, 1);
        __m128i v16 = _mm_min_epi16(lo, hi);

        __m128i bias   = _mm_set1_epi16((short)0x8000);
        __m128i biased = _mm_xor_si128(v16, bias);
        __m128i minpos = _mm_minpos_epu16(biased);
        int16_t lane_min = (int16_t)((uint16_t)_mm_extract_epi16(minpos, 0) ^ 0x8000u);

        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == INT16_MIN) { *out = INT16_MIN; return NO_ERROR; }
    }

    /* Handle 8-element chunk */
    if (i + 8u <= len) {
        __m128i vmin = _mm_set1_epi16((short)cur_min);
        __m128i v    = _mm_loadu_si128((const __m128i*)(data + i));
        vmin = _mm_min_epi16(vmin, v);
        i += 8u;

        __m128i bias   = _mm_set1_epi16((short)0x8000);
        __m128i biased = _mm_xor_si128(vmin, bias);
        __m128i minpos = _mm_minpos_epu16(biased);
        int16_t lane_min = (int16_t)((uint16_t)_mm_extract_epi16(minpos, 0) ^ 0x8000u);

        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == INT16_MIN) { *out = INT16_MIN; return NO_ERROR; }
    }

    /* Scalar tail */
    for (; i < len; i++) {
        if (data[i] < cur_min) {
            cur_min = data[i];
            if (cur_min == INT16_MIN) { *out = INT16_MIN; return NO_ERROR; }
        }
    }

    *out = cur_min;
    return NO_ERROR;
}

static inline error_code_t simd_max_int16(const int16_t* data,
                                         size_t len,
                                         int16_t* out) {
    size_t i = 0u;
    int16_t max_val = *out;

    if (max_val == INT16_MAX) return NO_ERROR;

    const __m512i min_vec = _mm512_set1_epi16(INT16_MIN);
    __m512i vmax = min_vec;

    /* Process 32 elements per iteration. */
    for (; len - i >= 32u; i += 32u) {
        __m512i v = _mm512_loadu_si512(
            (const void*)(data + i));

        vmax = _mm512_max_epi16(vmax, v);
    }

    /* Process remaining elements using a masked load. */
    size_t remaining = len - i;

    if (remaining > 0u) {
        __mmask32 mask = (__mmask32)(
            (UINT32_C(1) << remaining) - UINT32_C(1));

        /* Inactive lanes must contain INT16_MIN, not zero. */
        __m512i v = _mm512_mask_loadu_epi16(
            min_vec,
            mask,
            (const void*)(data + i));

        vmax = _mm512_max_epi16(vmax, v);
    }

    /* Extract the four 128-bit lanes. */
    __m128i v0 = _mm512_castsi512_si128(vmax);
    __m128i v1 = _mm512_extracti32x4_epi32(vmax, 1);
    __m128i v2 = _mm512_extracti32x4_epi32(vmax, 2);
    __m128i v3 = _mm512_extracti32x4_epi32(vmax, 3);

    /* Fold the four lanes into one 128-bit vector. */
    __m128i max01 = _mm_max_epi16(v0, v1);
    __m128i max23 = _mm_max_epi16(v2, v3);
    __m128i max128 = _mm_max_epi16(max01, max23);

    /* Horizontal signed maximum reduction. */
    max128 = _mm_max_epi16(
        max128, _mm_srli_si128(max128, 8));

    max128 = _mm_max_epi16(
        max128, _mm_srli_si128(max128, 4));

    max128 = _mm_max_epi16(
        max128, _mm_srli_si128(max128, 2));

    /* Extract and interpret the lowest signed 16-bit lane. */
    int lane = _mm_extract_epi16(max128, 0);
    int16_t vec_max = (int16_t)(
        lane > INT16_MAX ? lane - 65536 : lane);

    if (vec_max > max_val) max_val = vec_max;

    *out = max_val;
    return NO_ERROR;
}

#endif /* SIMD_AVX512_MIN_INT16_INL */
// ================================================================================
// ================================================================================
// eof
