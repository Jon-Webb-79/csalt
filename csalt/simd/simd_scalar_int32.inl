// ================================================================================
// ================================================================================
// - File:    simd_scalar_min_int32.inl
// - Purpose: Scalar fallback for finding the minimum int32_t in a contiguous
//            buffer.  Early-exits when the global minimum (INT32_MIN) is
//            encountered.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_SCALAR_MIN_INT32_INL
#define SIMD_SCALAR_MIN_INT32_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>

static inline error_code_t simd_min_int32(const int32_t* data,
                                          size_t         len,
                                          int32_t*       out) {
    int32_t cur_min = *out;              /* caller seeds with INT32_MAX */

    for (size_t i = 0u; i < len; i++) {
        if (data[i] < cur_min) {
            cur_min = data[i];
            if (cur_min == INT32_MIN) {
                *out = INT32_MIN;
                return NO_ERROR;
            }
        }
    }

    *out = cur_min;
    return NO_ERROR;
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_int32(const int32_t* data,
                                         size_t len,
                                         int32_t* out) {
    int32_t max_val = *out;

    if (max_val == INT32_MAX) return NO_ERROR;

    for (size_t i = 0u; i < len; i++) {
        if (data[i] > max_val) {
            max_val = data[i];

            if (max_val == INT32_MAX) {
                *out = max_val;
                return NO_ERROR;
            }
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

static inline error_code_t simd_sum_int32(
    const int32_t* data,
    size_t len,
    int32_t* value
) {
    int32_sum_accumulator_t acc = {0u, 0u};

    return _sum_int32_tail(data, 0u, len, acc, value);
}

#endif /* SIMD_SCALAR_MIN_INT32_INL */
// ================================================================================
// ================================================================================
// eof
