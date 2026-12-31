// ================================================================================
// ================================================================================
// - File:    simd_avx2_min_int32.inl
// - Purpose: AVX2 fast path for finding the minimum int32_t in a contiguous
//            buffer.  Processes 8 elements per iteration using
//            _mm256_min_epi32.  Folds to 128 bits for horizontal reduction.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_AVX2_MIN_INT32_INL
#define SIMD_AVX2_MIN_INT32_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>
#include <immintrin.h>   /* AVX2 */

static inline error_code_t simd_min_int32(const int32_t* data,
                                          size_t         len,
                                          int32_t*       out) {
    int32_t cur_min = *out;
    size_t  i       = 0u;

    if (len >= 8u) {
        __m256i vmin = _mm256_set1_epi32(INT32_MAX);

        for (; i + 8u <= len; i += 8u) {
            __m256i v = _mm256_loadu_si256((const __m256i*)(data + i));
            vmin = _mm256_min_epi32(vmin, v);
        }

        /* Fold 256 → 128 */
        __m128i lo  = _mm256_castsi256_si128(vmin);
        __m128i hi  = _mm256_extracti128_si256(vmin, 1);
        __m128i v16 = _mm_min_epi32(lo, hi);

        /* Horizontal reduction: 4 → 2 → 1 */
        __m128i shifted = _mm_srli_si128(v16, 8);
        v16 = _mm_min_epi32(v16, shifted);
        shifted = _mm_srli_si128(v16, 4);
        v16 = _mm_min_epi32(v16, shifted);

        int32_t lane_min = _mm_cvtsi128_si32(v16);
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == INT32_MIN) { *out = INT32_MIN; return NO_ERROR; }
    }

    /* Handle 4-element chunk if remaining tail >= 4 */
    if (i + 4u <= len) {
        __m128i vmin = _mm_set1_epi32(cur_min);
        __m128i v    = _mm_loadu_si128((const __m128i*)(data + i));
        vmin = _mm_min_epi32(vmin, v);
        i += 4u;

        __m128i shifted = _mm_srli_si128(vmin, 8);
        vmin = _mm_min_epi32(vmin, shifted);
        shifted = _mm_srli_si128(vmin, 4);
        vmin = _mm_min_epi32(vmin, shifted);

        int32_t lane_min = _mm_cvtsi128_si32(vmin);
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == INT32_MIN) { *out = INT32_MIN; return NO_ERROR; }
    }

    /* Scalar tail */
    for (; i < len; i++) {
        if (data[i] < cur_min) {
            cur_min = data[i];
            if (cur_min == INT32_MIN) { *out = INT32_MIN; return NO_ERROR; }
        }
    }

    *out = cur_min;
    return NO_ERROR;
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_int32(const int32_t* data,
                                         size_t len,
                                         int32_t* out) {
    size_t i = 0u;
    int32_t max_val = *out;

    if (max_val == INT32_MAX) return NO_ERROR;

    __m256i vmax = _mm256_set1_epi32(INT32_MIN);

    /* Process 8 elements per iteration. */
    for (; len - i >= 8u; i += 8u) {
        __m256i v = _mm256_loadu_si256(
            (const __m256i*)(data + i));

        vmax = _mm256_max_epi32(vmax, v);
    }

    /* Fold the 256-bit accumulator into 128 bits. */
    __m128i lo = _mm256_castsi256_si128(vmax);
    __m128i hi = _mm256_extracti128_si256(vmax, 1);
    __m128i max128 = _mm_max_epi32(lo, hi);

    /* Process one additional 128-bit vector if available. */
    if (len - i >= 4u) {
        __m128i v = _mm_loadu_si128(
            (const __m128i*)(data + i));

        max128 = _mm_max_epi32(max128, v);
        i += 4u;
    }

    /* Horizontal signed maximum reduction. */
    max128 = _mm_max_epi32(
        max128, _mm_srli_si128(max128, 8));

    max128 = _mm_max_epi32(
        max128, _mm_srli_si128(max128, 4));

    int32_t vec_max = _mm_cvtsi128_si32(max128);

    if (vec_max > max_val) max_val = vec_max;

    if (max_val == INT32_MAX) {
        *out = max_val;
        return NO_ERROR;
    }

    /* Process remaining elements. */
    for (; i < len; i++) {
        if (data[i] > max_val) {
            max_val = data[i];

            if (max_val == INT32_MAX) break;
        }
    }

    *out = max_val;
    return NO_ERROR;
}

#define INT32_SUM_BATCH_VECTORS 256u

typedef struct {
    uint64_t low;
    uint64_t high;
} int32_sum_accumulator_t;
// ================================================================================

static inline void _sum_int32_accumulate(
    int32_sum_accumulator_t* acc,
    int64_t value
) {
    const uint64_t previous = acc->low;

    acc->low += (uint64_t)value;

    /*
     * Sign-extend the signed 64-bit value into the
     * upper word of the accumulator.
     */
    if (value < 0) {
        acc->high += UINT64_MAX;
    }

    /*
     * Propagate unsigned carry into the upper word.
     */
    if (acc->low < previous) {
        ++acc->high;
    }
}
// ================================================================================

static inline error_code_t _sum_int32_finalize(
    const int32_sum_accumulator_t* acc,
    int32_t* value
) {
    /*
     * Nonnegative result within the int32_t range.
     */
    if (acc->high == 0u &&
        acc->low <= (uint64_t)INT32_MAX) {

        *value = (int32_t)acc->low;
        return NO_ERROR;
    }

    /*
     * Negative result within the int32_t range.
     */
    if (acc->high == UINT64_MAX &&
        acc->low >= UINT64_MAX - (uint64_t)INT32_MAX) {

        *value = -(int32_t)(~acc->low) - 1;
        return NO_ERROR;
    }

    return NUMERIC_OVERFLOW;
}
// ================================================================================

static inline error_code_t _sum_int32_tail(
    const int32_t* data,
    size_t i,
    size_t len,
    int32_sum_accumulator_t acc,
    int32_t* value
) {
    for (; i < len; ++i) {
        _sum_int32_accumulate(&acc, (int64_t)data[i]);
    }

    return _sum_int32_finalize(&acc, value);
}

#include <immintrin.h>

static inline error_code_t simd_sum_int32(
    const int32_t* data,
    size_t len,
    int32_t* value
) {
    const size_t lanes = 8u;

    int32_sum_accumulator_t acc = {0u, 0u};

    size_t i = 0u;

    while (len - i >= lanes) {
        __m256i acc_lo = _mm256_setzero_si256();
        __m256i acc_hi = _mm256_setzero_si256();

        size_t vectors = (len - i) / lanes;

        if (vectors > INT32_SUM_BATCH_VECTORS) {
            vectors = INT32_SUM_BATCH_VECTORS;
        }

        for (size_t j = 0u; j < vectors; ++j) {
            __m128i lo32 = _mm_loadu_si128(
                (const __m128i*)(data + i)
            );

            __m128i hi32 = _mm_loadu_si128(
                (const __m128i*)(data + i + 4u)
            );

            __m256i lo64 = _mm256_cvtepi32_epi64(lo32);
            __m256i hi64 = _mm256_cvtepi32_epi64(hi32);

            acc_lo = _mm256_add_epi64(acc_lo, lo64);
            acc_hi = _mm256_add_epi64(acc_hi, hi64);

            i += lanes;
        }

        __m256i total = _mm256_add_epi64(
            acc_lo,
            acc_hi
        );

        /*
         * Reduce the 256-bit register into a
         * 128-bit register.
         */
        __m128i lo128 = _mm256_castsi256_si128(total);

        __m128i hi128 = _mm256_extracti128_si256(
            total,
            1
        );

        __m128i sum128 = _mm_add_epi64(lo128, hi128);

        /*
         * Reduce the remaining two 64-bit lanes.
         */
        sum128 = _mm_add_epi64(
            sum128,
            _mm_srli_si128(sum128, 8)
        );

        int64_t batch_sum;

        _mm_storel_epi64(
            (__m128i*)&batch_sum,
            sum128
        );

        _sum_int32_accumulate(&acc, batch_sum);
    }

    return _sum_int32_tail(data, i, len, acc, value);
}

#endif /* SIMD_AVX2_MIN_INT32_INL */
// ================================================================================
// ================================================================================
// eof
