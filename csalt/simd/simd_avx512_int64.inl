// ================================================================================
// ================================================================================
// - File:    simd_avx512_min_int64.inl
// - Purpose: AVX-512F fast path for finding the minimum int64_t in a
//            contiguous buffer.  AVX-512F provides native _mm512_min_epi64.
//            Processes 8 elements per iteration.  Uses
//            _mm512_reduce_min_epi64 for horizontal reduction.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_AVX512_MIN_INT64_INL
#define SIMD_AVX512_MIN_INT64_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>
#include <immintrin.h>   /* AVX-512 */

static inline error_code_t simd_min_int64(const int64_t* data,
                                          size_t         len,
                                          int64_t*       out) {
    int64_t cur_min = *out;
    size_t  i       = 0u;

    if (len >= 8u) {
        __m512i vmin = _mm512_set1_epi64(INT64_MAX);

        for (; i + 8u <= len; i += 8u) {
            __m512i v = _mm512_loadu_si512((const void*)(data + i));
            vmin = _mm512_min_epi64(vmin, v);
        }

        int64_t lane_min = _mm512_reduce_min_epi64(vmin);
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == INT64_MIN) { *out = INT64_MIN; return NO_ERROR; }
    }

    /* Handle 4-element AVX2 chunk */
    if (i + 4u <= len) {
        __m256i vmin = _mm256_set1_epi64x(cur_min);
        __m256i v    = _mm256_loadu_si256((const __m256i*)(data + i));

        __m256i vmin_gt = _mm256_cmpgt_epi64(vmin, v);
        vmin = _mm256_blendv_epi8(vmin, v, vmin_gt);
        i += 4u;

        /* Scalar extract from 4 lanes */
        int64_t tmp[4];
        _mm256_storeu_si256((__m256i*)tmp, vmin);
        for (int k = 0; k < 4; k++) {
            if (tmp[k] < cur_min) cur_min = tmp[k];
        }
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

static inline error_code_t simd_max_int64(const int64_t* data,
                                         size_t len,
                                         int64_t* out) {
    size_t i = 0u;
    int64_t max_val = *out;

    if (max_val == INT64_MAX) return NO_ERROR;

    const __m512i min_vec = _mm512_set1_epi64(INT64_MIN);
    __m512i vmax = min_vec;

    /* Process 8 elements per iteration. */
    for (; len - i >= 8u; i += 8u) {
        __m512i v = _mm512_loadu_si512(
            (const void*)(data + i));

        vmax = _mm512_max_epi64(vmax, v);
    }

    /* Process remaining elements using a masked load. */
    size_t remaining = len - i;

    if (remaining > 0u) {
        __mmask8 mask = (__mmask8)(
            (UINT32_C(1) << remaining) - UINT32_C(1));

        /* Inactive lanes must contain INT64_MIN, not zero. */
        __m512i v = _mm512_mask_loadu_epi64(
            min_vec,
            mask,
            (const void*)(data + i));

        vmax = _mm512_max_epi64(vmax, v);
    }

    /* Horizontal signed maximum reduction. */
    int64_t vec_max = _mm512_reduce_max_epi64(vmax);

    if (vec_max > max_val) max_val = vec_max;

    *out = max_val;
    return NO_ERROR;
}

#define INT64_SUM_BATCH_VECTORS 256u
// ================================================================================

typedef struct {
    uint64_t low;
    uint64_t high;
} int64_sum_accumulator_t;
// ================================================================================

static inline void _sum_int64_accumulate_words(
    int64_sum_accumulator_t* acc,
    uint64_t low,
    uint64_t high
) {
    const uint64_t previous = acc->low;

    acc->low += low;
    acc->high += high;

    if (acc->low < previous) {
        ++acc->high;
    }
}
// ================================================================================

static inline void _sum_int64_accumulate(
    int64_sum_accumulator_t* acc,
    int64_t value
) {
    const uint64_t low = (uint64_t)value;

    const uint64_t high =
        (value < 0) ? UINT64_MAX : UINT64_C(0);

    _sum_int64_accumulate_words(acc, low, high);
}
// ================================================================================

static inline error_code_t _sum_int64_finalize(
    const int64_sum_accumulator_t* acc,
    int64_t* value
) {
    /*
     * Non-negative result within the signed
     * 64-bit numerical range.
     */
    if (acc->high == UINT64_C(0) &&
        acc->low <= (uint64_t)INT64_MAX) {

        *value = (int64_t)acc->low;

        return NO_ERROR;
    }

    /*
     * Negative result within the signed
     * 64-bit numerical range.
     */
    if (acc->high == UINT64_MAX &&
        acc->low >= UINT64_C(0x8000000000000000)) {

        /*
         * Convert the negative two's complement
         * representation without relying on an
         * implementation-defined unsigned-to-signed
         * conversion or overflowing INT64_MIN.
         */
        *value = -(int64_t)(~acc->low) - INT64_C(1);

        return NO_ERROR;
    }

    return NUMERIC_OVERFLOW;
}
// ================================================================================

static inline error_code_t _sum_int64_tail(
    const int64_t* data,
    size_t i,
    size_t len,
    int64_sum_accumulator_t acc,
    int64_t* value
) {
    for (; i < len; ++i) {
        _sum_int64_accumulate(&acc, data[i]);
    }

    return _sum_int64_finalize(&acc, value);
}

#include <immintrin.h>
// ================================================================================

static inline error_code_t simd_sum_int64(
    const int64_t* data,
    size_t len,
    int64_t* value
) {
    const size_t lanes = 8u;

    const __m512i zero = _mm512_setzero_si512();
    const __m512i one = _mm512_set1_epi64(1);

    int64_sum_accumulator_t sum = {
        UINT64_C(0),
        UINT64_C(0)
    };

    size_t i = 0u;

    while (len - i >= lanes) {
        __m512i acc_low = zero;
        __m512i acc_high = zero;

        size_t vectors = (len - i) / lanes;

        if (vectors > INT64_SUM_BATCH_VECTORS) {
            vectors = INT64_SUM_BATCH_VECTORS;
        }

        for (size_t j = 0u; j < vectors; ++j) {
            __m512i v = _mm512_loadu_si512(
                (const void*)(data + i)
            );

            /*
             * Accumulate the lower 64-bit words.
             */
            __m512i next = _mm512_add_epi64(
                acc_low,
                v
            );

            /*
             * Native unsigned carry detection.
             */
            __mmask8 carry = _mm512_cmplt_epu64_mask(
                next,
                acc_low
            );

            /*
             * Sign-extend each signed 64-bit
             * input element.
             */
            __m512i sign = _mm512_srai_epi64(
                v,
                63
            );

            /*
             * Accumulate the sign extension.
             */
            acc_high = _mm512_add_epi64(
                acc_high,
                sign
            );

            /*
             * Increment only those upper words
             * whose corresponding lower words
             * generated an unsigned carry.
             */
            acc_high = _mm512_mask_add_epi64(
                acc_high,
                carry,
                acc_high,
                one
            );

            acc_low = next;

            i += lanes;
        }

        /*
         * Extract the eight independent
         * 128-bit accumulator lanes.
         */
        uint64_t partial_low[8];
        uint64_t partial_high[8];

        _mm512_storeu_si512(
            (void*)partial_low,
            acc_low
        );

        _mm512_storeu_si512(
            (void*)partial_high,
            acc_high
        );

        /*
         * Perform an exact horizontal reduction.
         */
        for (size_t k = 0u; k < lanes; ++k) {
            _sum_int64_accumulate_words(
                &sum,
                partial_low[k],
                partial_high[k]
            );
        }
    }

    return _sum_int64_tail(data, i, len, sum, value);
}



#endif /* SIMD_AVX512_MIN_INT64_INL */
// ================================================================================
// ================================================================================
// eof
