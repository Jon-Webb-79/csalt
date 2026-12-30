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

#endif /* SIMD_NEON_MIN_INT64_INL */
// ================================================================================
// ================================================================================
// eof
