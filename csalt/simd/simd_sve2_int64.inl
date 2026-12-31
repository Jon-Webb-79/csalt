// ================================================================================
// ================================================================================
// - File:    simd_sve2_min_int64.inl
// - Purpose: ARM SVE2 fast path for finding the minimum int64_t in a
//            contiguous buffer.  SVE2 does not add new signed-doubleword
//            min instructions beyond SVE, so the logic is identical to the
//            SVE variant.  This file exists to satisfy the per-ISA dispatch
//            convention.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_SVE2_MIN_INT64_INL
#define SIMD_SVE2_MIN_INT64_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>
#include <arm_sve.h>

static inline error_code_t simd_min_int64(const int64_t* data,
                                          size_t         len,
                                          int64_t*       out) {
    int64_t  cur_min = *out;
    size_t   i       = 0u;
    uint64_t vl      = svcntd();

    if (len >= vl) {
        svint64_t vmin  = svdup_n_s64(INT64_MAX);
        svbool_t  ptrue = svptrue_b64();

        for (; i + vl <= len; i += vl) {
            svint64_t v = svld1_s64(ptrue, data + i);
            vmin = svmin_s64_x(ptrue, vmin, v);
        }

        int64_t lane_min = svminv_s64(ptrue, vmin);
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == INT64_MIN) { *out = INT64_MIN; return NO_ERROR; }
    }

    /* Predicated tail */
    if (i < len) {
        svbool_t  pred = svwhilelt_b64((uint64_t)i, (uint64_t)len);
        svint64_t v    = svld1_s64(pred, data + i);
        svint64_t vmin = svdup_n_s64(cur_min);
        vmin = svmin_s64_x(pred, vmin, v);

        int64_t lane_min = svminv_s64(pred, vmin);
        if (lane_min < cur_min) cur_min = lane_min;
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

    const size_t vl = svcntd();
    svint64_t vmax = svdup_n_s64(INT64_MIN);

    /* Process vectors using predication. */
    while (i < len) {
        size_t remaining = len - i;

        svbool_t pg = svwhilelt_b64(
            (uint64_t)0,
            (uint64_t)remaining);

        svint64_t v = svld1_s64(pg, data + i);

        vmax = svmax_s64_m(pg, vmax, v);

        if (remaining <= vl) break;

        i += vl;
    }

    /* Horizontal signed maximum reduction. */
    int64_t vec_max = svmaxv_s64(svptrue_b64(), vmax);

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

// ================================================================================

static inline error_code_t simd_sum_int64(
    const int64_t* data,
    size_t len,
    int64_t* value
) {
    const size_t lanes = svcntd();
    const svbool_t pg = svptrue_b64();

    int64_sum_accumulator_t sum = {
        UINT64_C(0),
        UINT64_C(0)
    };

    size_t i = 0u;

    /*
     * The maximum architectural SVE vector
     * length is 2048 bits, corresponding to
     * 32 unsigned 64-bit elements.
     */
    uint64_t partial_low[32];
    uint64_t partial_high[32];

    while (len - i >= lanes) {
        svuint64_t acc_low = svdup_n_u64(0);
        svuint64_t acc_high = svdup_n_u64(0);

        size_t vectors = (len - i) / lanes;

        if (vectors > INT64_SUM_BATCH_VECTORS) {
            vectors = INT64_SUM_BATCH_VECTORS;
        }

        for (size_t j = 0u; j < vectors; ++j) {
            svint64_t v_signed = svld1_s64(
                pg,
                data + i
            );

            svuint64_t v = svreinterpret_u64_s64(
                v_signed
            );

            /*
             * Accumulate the lower 64-bit words.
             */
            svuint64_t next = svadd_u64_x(
                pg,
                acc_low,
                v
            );

            /*
             * Native unsigned carry detection.
             */
            svbool_t carry = svcmplt_u64(
                pg,
                next,
                acc_low
            );

            /*
             * Sign-extend the signed input elements.
             */
            svuint64_t sign = svreinterpret_u64_s64(
                svasr_n_s64_x(pg, v_signed, 63)
            );

            /*
             * Accumulate the upper 64-bit words.
             */
            acc_high = svadd_u64_x(
                pg,
                acc_high,
                sign
            );

            /*
             * Increment upper accumulator lanes
             * corresponding to active carry predicates.
             *
             * The merging form preserves lanes
             * where the carry predicate is false.
             */
            acc_high = svadd_n_u64_m(
                carry,
                acc_high,
                UINT64_C(1)
            );

            acc_low = next;

            i += lanes;
        }

        /*
         * Extract the independent 128-bit
         * accumulator lanes.
         */
        svst1_u64(pg, partial_low, acc_low);
        svst1_u64(pg, partial_high, acc_high);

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

    /*
     * Process remaining elements using the
     * exact scalar two-word accumulator.
     */
    return _sum_int64_tail(data, i, len, sum, value);
}

#endif /* SIMD_SVE2_MIN_INT64_INL */
// ================================================================================
// ================================================================================
// eof
