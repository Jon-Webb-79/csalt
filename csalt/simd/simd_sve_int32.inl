// ================================================================================
// ================================================================================
// - File:    simd_sve_min_int32.inl
// - Purpose: ARM SVE fast path for finding the minimum int32_t in a contiguous
//            buffer.  Uses predicated loads and svmin_s32_x for the vertical
//            pass and svminv_s32 for the final horizontal reduction.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_SVE_MIN_INT32_INL
#define SIMD_SVE_MIN_INT32_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>
#include <arm_sve.h>

static inline error_code_t simd_min_int32(const int32_t* data,
                                          size_t         len,
                                          int32_t*       out) {
    int32_t  cur_min = *out;
    size_t   i       = 0u;
    uint64_t vl      = svcntw();         /* int32 elements per SVE register */

    if (len >= vl) {
        svint32_t vmin  = svdup_n_s32(INT32_MAX);
        svbool_t  ptrue = svptrue_b32();

        for (; i + vl <= len; i += vl) {
            svint32_t v = svld1_s32(ptrue, data + i);
            vmin = svmin_s32_x(ptrue, vmin, v);
        }

        int32_t lane_min = svminv_s32(ptrue, vmin);
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == INT32_MIN) { *out = INT32_MIN; return NO_ERROR; }
    }

    /* Predicated tail */
    if (i < len) {
        svbool_t  pred = svwhilelt_b32((uint64_t)i, (uint64_t)len);
        svint32_t v    = svld1_s32(pred, data + i);
        svint32_t vmin = svdup_n_s32(cur_min);
        vmin = svmin_s32_x(pred, vmin, v);

        int32_t lane_min = svminv_s32(pred, vmin);
        if (lane_min < cur_min) cur_min = lane_min;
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

    const size_t vl = svcntw();
    svint32_t vmax = svdup_n_s32(INT32_MIN);

    /* Process vectors using predication. */
    while (i < len) {
        size_t remaining = len - i;

        svbool_t pg = svwhilelt_b32(
            (uint64_t)0,
            (uint64_t)remaining);

        svint32_t v = svld1_s32(pg, data + i);

        vmax = svmax_s32_m(pg, vmax, v);

        if (remaining <= vl) break;

        i += vl;
    }

    /* Horizontal signed maximum reduction. */
    int32_t vec_max = svmaxv_s32(svptrue_b32(), vmax);

    if (vec_max > max_val) max_val = vec_max;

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

#include <arm_sve.h>

static inline error_code_t simd_sum_int32(
    const int32_t* data,
    size_t len,
    int32_t* value
) {
    const size_t lanes = svcntw();

    const svbool_t pg32 = svptrue_b32();
    const svbool_t pg64 = svptrue_b64();

    int32_sum_accumulator_t acc = {0u, 0u};

    size_t i = 0u;

    while (len - i >= lanes) {
        svint64_t acc_lo = svdup_n_s64(0);
        svint64_t acc_hi = svdup_n_s64(0);

        size_t vectors = (len - i) / lanes;

        if (vectors > INT32_SUM_BATCH_VECTORS) {
            vectors = INT32_SUM_BATCH_VECTORS;
        }

        for (size_t j = 0u; j < vectors; ++j) {
            svint32_t v = svld1_s32(pg32, data + i);

            svint64_t lo = svunpklo_s64(v);
            svint64_t hi = svunpkhi_s64(v);

            acc_lo = svadd_s64_x(pg64, acc_lo, lo);
            acc_hi = svadd_s64_x(pg64, acc_hi, hi);

            i += lanes;
        }

        svint64_t total = svadd_s64_x(
            pg64,
            acc_lo,
            acc_hi
        );

        int64_t batch_sum = svaddv_s64(pg64, total);

        _sum_int32_accumulate(&acc, batch_sum);
    }

    /*
     * SVE supports predicated loads, so the remaining
     * elements can be processed without a scalar loop.
     */
    if (i < len) {
        svbool_t pg = svwhilelt_b32(
            (uint64_t)i,
            (uint64_t)len
        );

        svint32_t tail = svld1_s32(pg, data + i);

        int64_t tail_sum = svaddv_s32(pg, tail);

        _sum_int32_accumulate(&acc, tail_sum);
    }

    return _sum_int32_finalize(&acc, value);
}

#endif /* SIMD_SVE_MIN_INT32_INL */
// ================================================================================
// ================================================================================
// eof
