// ================================================================================
// ================================================================================
// - File:    simd_scalar_min_int64.inl
// - Purpose: Scalar fallback for finding the minimum int64_t in a contiguous
//            buffer.  Early-exits when the global minimum (INT64_MIN) is
//            encountered.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_SCALAR_MIN_INT64_INL
#define SIMD_SCALAR_MIN_INT64_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>

static inline error_code_t simd_min_int64(const int64_t* data,
                                          size_t         len,
                                          int64_t*       out) {
    int64_t cur_min = *out;              /* caller seeds with INT64_MAX */

    for (size_t i = 0u; i < len; i++) {
        if (data[i] < cur_min) {
            cur_min = data[i];
            if (cur_min == INT64_MIN) {
                *out = INT64_MIN;
                return NO_ERROR;
            }
        }
    }

    *out = cur_min;
    return NO_ERROR;
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_int64(const int64_t* data,
                                         size_t len,
                                         int64_t* out) {
    int64_t max_val = *out;

    if (max_val == INT64_MAX) return NO_ERROR;

    for (size_t i = 0u; i < len; i++) {
        if (data[i] > max_val) {
            max_val = data[i];

            if (max_val == INT64_MAX) {
                *out = max_val;
                return NO_ERROR;
            }
        }
    }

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

static inline error_code_t simd_sum_int64(
    const int64_t* data,
    size_t len,
    int64_t* value
) {
    int64_sum_accumulator_t acc = {
        UINT64_C(0),
        UINT64_C(0)
    };

    return _sum_int64_tail(
        data,
        0u,
        len,
        acc,
        value
    );
}

#endif /* SIMD_SCALAR_MIN_INT64_INL */
// ================================================================================
// ================================================================================
// eof
