// ================================================================================
// ================================================================================
// - File:    simd_neon_min_int64.inl
// - Purpose: ARM NEON path for finding the minimum int64_t in a contiguous
//            buffer.  AArch64 NEON provides int64x2_t but lacks vminq_s64
//            and vminvq_s64 (there is no pairwise min for 64-bit lanes).
//            With only 2 elements per vector, emulation is not faster than
//            scalar.  Uses the scalar loop; exists for the per-ISA dispatch
//            convention.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_NEON_MIN_INT64_INL
#define SIMD_NEON_MIN_INT64_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>
#include <arm_neon.h>

static inline error_code_t simd_min_int64(const int64_t* data,
                                          size_t         len,
                                          int64_t*       out) {
    int64_t cur_min = *out;

    for (size_t i = 0u; i < len; i++) {
        if (data[i] < cur_min) {
            cur_min = data[i];
            if (cur_min == INT64_MIN) { *out = INT64_MIN; return NO_ERROR; }
        }
    }

    *out = cur_min;
    return NO_ERROR;
}

// --------------------------------------------------------------------------------

#if defined(__aarch64__)

/**
 * @brief Emulates a signed 64-bit SIMD maximum using NEON.
 */
static inline int64x2_t simd_max_epi64_neon(int64x2_t a,
                                          int64x2_t b) {
    uint64x2_t mask = vcgtq_s64(a, b);

    return vbslq_s64(mask, a, b);
}

#endif

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_int64(const int64_t* data,
                                         size_t len,
                                         int64_t* out) {
    size_t i = 0u;
    int64_t max_val = *out;

    if (max_val == INT64_MAX) return NO_ERROR;

#if defined(__aarch64__)

    int64x2_t vmax = vdupq_n_s64(INT64_MIN);

    /* Process 2 elements per iteration. */
    for (; len - i >= 2u; i += 2u) {
        int64x2_t v = vld1q_s64(data + i);

        vmax = simd_max_epi64_neon(vmax, v);
    }

    /* Horizontal signed maximum reduction. */
    int64_t lo = vgetq_lane_s64(vmax, 0);
    int64_t hi = vgetq_lane_s64(vmax, 1);

    int64_t vec_max = (lo > hi) ? lo : hi;

    if (vec_max > max_val) max_val = vec_max;

    if (max_val == INT64_MAX) {
        *out = max_val;
        return NO_ERROR;
    }

#endif

    /* Process remaining elements, or use scalar fallback
       for 32-bit ARM targets. */
    for (; i < len; i++) {
        if (data[i] > max_val) {
            max_val = data[i];

            if (max_val == INT64_MAX) break;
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

#include <arm_neon.h>
// ================================================================================

static inline uint64x2_t _sum_int64_carry_neon(
    uint64x2_t previous,
    uint64x2_t input,
    uint64x2_t result
) {
#if defined(__aarch64__) || defined(_M_ARM64)

    (void)input;

    uint64x2_t carry = vcltq_u64(
        result,
        previous
    );

#else

    uint64x2_t ab_and = vandq_u64(
        previous,
        input
    );

    uint64x2_t ab_or = vorrq_u64(
        previous,
        input
    );

    uint64x2_t carry = vorrq_u64(
        ab_and,
        vbicq_u64(ab_or, result)
    );

#endif

    /*
     * Extract the carry-out bit from each lane.
     */
    return vshrq_n_u64(carry, 63);
}

static inline error_code_t simd_sum_int64(
    const int64_t* data,
    size_t len,
    int64_t* value
) {
    const size_t lanes = 2u;

    int64_sum_accumulator_t sum = {
        UINT64_C(0),
        UINT64_C(0)
    };

    size_t i = 0u;

    while (len - i >= lanes) {
        uint64x2_t acc_low = vdupq_n_u64(0);
        uint64x2_t acc_high = vdupq_n_u64(0);

        size_t vectors = (len - i) / lanes;

        if (vectors > INT64_SUM_BATCH_VECTORS) {
            vectors = INT64_SUM_BATCH_VECTORS;
        }

        for (size_t j = 0u; j < vectors; ++j) {
            int64x2_t v_signed = vld1q_s64(
                data + i
            );

            uint64x2_t v = vreinterpretq_u64_s64(
                v_signed
            );

            /*
             * Accumulate the lower 64-bit words.
             */
            uint64x2_t next = vaddq_u64(
                acc_low,
                v
            );

            /*
             * Determine unsigned carry propagation.
             */
            uint64x2_t carry = _sum_int64_carry_neon(
                acc_low,
                v,
                next
            );

            /*
             * Sign-extend the signed input elements.
             */
            uint64x2_t sign = vreinterpretq_u64_s64(
                vshrq_n_s64(v_signed, 63)
            );

            /*
             * Accumulate the upper 64-bit words.
             */
            acc_high = vaddq_u64(
                acc_high,
                sign
            );

            acc_high = vaddq_u64(
                acc_high,
                carry
            );

            acc_low = next;

            i += lanes;
        }

        /*
         * Perform an exact horizontal reduction.
         */
        _sum_int64_accumulate_words(
            &sum,
            vgetq_lane_u64(acc_low, 0),
            vgetq_lane_u64(acc_high, 0)
        );

        _sum_int64_accumulate_words(
            &sum,
            vgetq_lane_u64(acc_low, 1),
            vgetq_lane_u64(acc_high, 1)
        );
    }

    return _sum_int64_tail(data, i, len, sum, value);
}

#endif /* SIMD_NEON_MIN_INT64_INL */
// ================================================================================
// ================================================================================
// eof
