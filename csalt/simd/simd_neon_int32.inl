// ================================================================================
// ================================================================================
// - File:    simd_neon_min_int32.inl
// - Purpose: ARM NEON fast path for finding the minimum int32_t in a
//            contiguous buffer.  Processes 4 elements per iteration using
//            vminq_s32.  Early-exits when the running minimum reaches
//            INT32_MIN.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_NEON_MIN_INT32_INL
#define SIMD_NEON_MIN_INT32_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>
#include <arm_neon.h>

static inline error_code_t simd_min_int32(const int32_t* data,
                                          size_t         len,
                                          int32_t*       out) {
    int32_t cur_min = *out;
    size_t  i       = 0u;

    if (len >= 4u) {
        int32x4_t vmin = vdupq_n_s32(INT32_MAX);

        for (; i + 4u <= len; i += 4u) {
            int32x4_t v = vld1q_s32(data + i);
            vmin = vminq_s32(vmin, v);
        }

        int32_t lane_min = vminvq_s32(vmin);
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

#include <arm_neon.h>

static inline error_code_t simd_sum_int32(
    const int32_t* data,
    size_t len,
    int32_t* value
) {
    const size_t lanes = 4u;

    int32_sum_accumulator_t acc = {0u, 0u};

    size_t i = 0u;

    while (len - i >= lanes) {
        int64x2_t acc0 = vdupq_n_s64(0);
        int64x2_t acc1 = vdupq_n_s64(0);

        size_t vectors = (len - i) / lanes;

        if (vectors > INT32_SUM_BATCH_VECTORS) {
            vectors = INT32_SUM_BATCH_VECTORS;
        }

        size_t j = 0u;

        /*
         * Process two independent vectors per iteration.
         */
        for (; vectors - j >= 2u; j += 2u) {
            int32x4_t v0 = vld1q_s32(data + i);
            int32x4_t v1 = vld1q_s32(data + i + lanes);

            acc0 = vpadalq_s32(acc0, v0);
            acc1 = vpadalq_s32(acc1, v1);

            i += 2u * lanes;
        }

        /*
         * Process a remaining complete vector.
         */
        if (j < vectors) {
            int32x4_t v = vld1q_s32(data + i);

            acc0 = vpadalq_s32(acc0, v);

            i += lanes;
        }

        int64x2_t total = vaddq_s64(acc0, acc1);

#if defined(__aarch64__) || defined(_M_ARM64)

        int64_t batch_sum = vaddvq_s64(total);

#else

        int64_t batch_sum =
            vgetq_lane_s64(total, 0) +
            vgetq_lane_s64(total, 1);

#endif

        _sum_int32_accumulate(&acc, batch_sum);
    }

    return _sum_int32_tail(data, i, len, acc, value);
}

#endif /* SIMD_NEON_MIN_INT32_INL */
// ================================================================================
// ================================================================================
// eof
