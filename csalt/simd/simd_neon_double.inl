// ================================================================================
// ================================================================================
// - File:    simd_neon_lsearch_uint16.inl
// - Purpose: ARM NEON implementation of simd_lsearch_uint16.
//            Searches for the first occurrence of value in an array of
//            uint16_t elements using NEON 128-bit integer comparisons.
//
//            NEON provides vceqq_u16 which compares 8 uint16_t lanes
//            simultaneously and produces a uint16x8_t mask vector with
//            0xFFFF in matching lanes and 0x0000 elsewhere.
//
//            To extract the index of the first matching lane efficiently
//            on AArch64, vmaxvq_u16 checks whether any lane matched,
//            and vgetq_lane_u16 with a loop or vshrn_n_u16 + vmovmask
//            narrows the mask to a scalar for __builtin_ctz.
//
//            Returns the zero-based index of the first match, or
//            SIZE_MAX if the value is not found.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    April 27, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================
#ifndef CSALT_SIMD_NEON_DOUBLE_INL
#define CSALT_SIMD_NEON_DOUBLE_INL

#include <arm_neon.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <float.h>
#include <math.h>

// ================================================================================ 
// ================================================================================ 

static size_t simd_lsearch_double(const double* data,
                                  size_t        len,
                                  double        value,
                                  double        tolerance) {
    if (data == NULL || len == 0u) return SIZE_MAX;
 
    const size_t elems_per_reg = 2u;
 
    if (len >= elems_per_reg) {
        float64x2_t target = vdupq_n_f64(value);
        float64x2_t tol    = vdupq_n_f64(tolerance);
 
        size_t i = 0u;
        for (; i + elems_per_reg <= len; i += elems_per_reg) {
            float64x2_t chunk   = vld1q_f64(data + i);
            float64x2_t diff    = vsubq_f64(chunk, target);
            float64x2_t absdiff = vabsq_f64(diff);
            /* vcleq_f64: absdiff <= tol, element-wise */
            uint64x2_t  cmp     = vcleq_f64(absdiff, tol);
 
            /* With only 2 lanes, check each directly */
            if (vgetq_lane_u64(cmp, 0) != 0u) return i;
            if (vgetq_lane_u64(cmp, 1) != 0u) return i + 1u;
        }
 
        /* Scalar remainder */
        for (; i < len; i++) {
            double diff = data[i] - value;
            if (diff < 0.0) diff = -diff;
            if (diff <= tolerance) return i;
        }
        return SIZE_MAX;
    }
 
    for (size_t i = 0u; i < len; i++) {
        double diff = data[i] - value;
        if (diff < 0.0) diff = -diff;
        if (diff <= tolerance) return i;
    }
    return SIZE_MAX;
}
// -------------------------------------------------------------------------------- 

static bool simd_doubles_equal(const double* a,
                                const double* b,
                                size_t        len,
                                double        tolerance) {
    if (a == NULL || b == NULL) return false;
    if (len == 0u)              return true;
    if (a == b)                 return true;
 
    float64x2_t tol = vdupq_n_f64(tolerance);
 
    size_t i = 0u;
    for (; i + 2u <= len; i += 2u) {
        float64x2_t va      = vld1q_f64(a + i);
        float64x2_t vb      = vld1q_f64(b + i);
        float64x2_t diff    = vsubq_f64(va, vb);
        float64x2_t absdiff = vabsq_f64(diff);
        uint64x2_t  cmp     = vcleq_f64(absdiff, tol);
 
        /* Check each lane directly — only 2 lanes so no reduction needed */
        if (vgetq_lane_u64(cmp, 0) == 0u) return false;
        if (vgetq_lane_u64(cmp, 1) == 0u) return false;
    }
 
    for (; i < len; i++) {
        double diff = a[i] - b[i];
        if (diff != diff)     return false;
        if (diff < 0.0)       diff = -diff;
        if (diff > tolerance) return false;
    }
    return true;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_min_double(const double* data,
                                           size_t        len,
                                           double*       out) {
    double cur_min = *out;
 
    for (size_t i = 0u; i < len; i++) {
        if (isnan(data[i])) { *out = NAN; return NO_ERROR; }
        if (data[i] < cur_min) {
            cur_min = data[i];
            if (isinf(cur_min) && cur_min < 0.0) { *out = -INFINITY; return NO_ERROR; }
        }
    }
 
    *out = cur_min;
    return NO_ERROR;
}

// --------------------------------------------------------------------------------

#if defined(__aarch64__)

/**
 * @brief Computes a packed double-precision maximum using NEON.
 *
 * Ignores NaN values in the second operand and prefers positive
 * zero over negative zero.
 */
static inline float64x2_t simd_max_pd_neon(float64x2_t a,
                                          float64x2_t b) {
    /* NaN values do not compare equal to themselves. */
    uint64x2_t ordered = vceqq_f64(b, b);

    /* Replace NaN elements with the corresponding accumulator. */
    b = vbslq_f64(ordered, b, a);

    return vmaxnmq_f64(a, b);
}

#endif

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_double(const double* data,
                                           size_t len,
                                           double* out) {
    size_t i = 0u;
    double max_val = *out;

    if (max_val == INFINITY) return NO_ERROR;

#if defined(__aarch64__)

    float64x2_t vmax = vdupq_n_f64(-INFINITY);

    /* Process 2 elements per iteration. */
    for (; len - i >= 2u; i += 2u) {
        float64x2_t v = vld1q_f64(data + i);

        vmax = simd_max_pd_neon(vmax, v);
    }

    /* Horizontal maximum-number reduction. */
    double vec_max = vmaxnmvq_f64(vmax);

    if (vec_max > max_val ||
        (vec_max == 0.0 && max_val == 0.0 &&
         !signbit(vec_max))) {
        max_val = vec_max;
    }

    if (max_val == INFINITY) {
        *out = max_val;
        return NO_ERROR;
    }

#endif

    /*
     * Process remaining elements on AArch64.
     * Process all elements on ARMv7.
     */
    for (; i < len; i++) {
        double v = data[i];

        if (isnan(v)) continue;

        if (v > max_val ||
            (v == 0.0 && max_val == 0.0 && !signbit(v))) {
            max_val = v;

            if (max_val == INFINITY) break;
        }
    }

    *out = max_val;
    return NO_ERROR;
}
// -------------------------------------------------------------------------------- 

static inline bool _sum_double_checked_add(
    double* sum,
    double value
) {
    const double result = *sum + value;

    /*
     * An infinite result produced by two finite
     * operands indicates numerical overflow.
     */
    if (isfinite(*sum) &&
        isfinite(value) &&
        isinf(result)) {

        return false;
    }

    *sum = result;

    return true;
}
// ================================================================================

static inline error_code_t _sum_double_tail(
    const double* data,
    size_t i,
    size_t len,
    double sum,
    double* value
) {
    for (; i < len; ++i) {
        if (!_sum_double_checked_add(&sum, data[i])) {
            return NUMERIC_OVERFLOW;
        }
    }

    *value = sum;

    return NO_ERROR;
}
// ================================================================================

static inline bool _sum_double_reduce(
    const double* partial,
    size_t lanes,
    double* sum
) {
    for (size_t i = 0u; i < lanes; ++i) {
        if (!_sum_double_checked_add(sum, partial[i])) {
            return false;
        }
    }

    return true;
}
// -------------------------------------------------------------------------------- 

#if defined(__aarch64__) || defined(_M_ARM64)
// ================================================================================

static inline bool _sum_double_overflow_neon(
    float64x2_t a,
    float64x2_t b,
    float64x2_t result
) {
    const float64x2_t max_finite = vdupq_n_f64(
        DBL_MAX
    );

    const float64x2_t infinity = vdupq_n_f64(
        INFINITY
    );

    /*
     * Remove the sign bits.
     */
    const float64x2_t abs_a = vabsq_f64(a);
    const float64x2_t abs_b = vabsq_f64(b);

    const float64x2_t abs_result = vabsq_f64(
        result
    );

    /*
     * Identify finite operands.
     */
    const uint64x2_t finite_a = vcleq_f64(
        abs_a,
        max_finite
    );

    const uint64x2_t finite_b = vcleq_f64(
        abs_b,
        max_finite
    );

    /*
     * Identify infinite results.
     */
    const uint64x2_t infinite_result = vceqq_f64(
        abs_result,
        infinity
    );

    /*
     * Combine the comparison masks.
     */
    const uint64x2_t overflow = vandq_u64(
        vandq_u64(finite_a, finite_b),
        infinite_result
    );

    /*
     * Check both accumulator lanes.
     */
    return (vgetq_lane_u64(overflow, 0) |
            vgetq_lane_u64(overflow, 1)) != UINT64_C(0);
}

#endif
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_double(
    const double* data,
    size_t len,
    double* value
) {
#if defined(__aarch64__) || defined(_M_ARM64)

    const size_t lanes = 2u;

    float64x2_t acc = vdupq_n_f64(0.0);

    size_t i = 0u;

    for (; len - i >= lanes; i += lanes) {
        const float64x2_t v = vld1q_f64(data + i);

        const float64x2_t next = vaddq_f64(acc, v);

        if (_sum_double_overflow_neon(acc, v, next)) {
            return NUMERIC_OVERFLOW;
        }

        acc = next;
    }

    /*
     * Store accumulator lanes for checked
     * horizontal reduction.
     */
    double partial[2];

    vst1q_f64(partial, acc);

    double sum = 0.0;

    if (!_sum_double_reduce(partial, lanes, &sum)) {
        return NUMERIC_OVERFLOW;
    }

    return _sum_double_tail(
        data,
        i,
        len,
        sum,
        value
    );

#else

    /*
     * ARM32 NEON does not provide native
     * double-precision SIMD arithmetic.
     *
     * Use the portable scalar implementation.
     */
    return _sum_double_tail(
        data,
        0u,
        len,
        0.0,
        value
    );

#endif
}
// -------------------------------------------------------------------------------- 

static inline bool _stdev_double_checked_accumulate(
    double* sum,
    double element,
    double mean
) {
    const double deviation = element - mean;

    if (isfinite(element) &&
        isfinite(mean) &&
        isinf(deviation)) {
        return false;
    }

    const double squared = deviation * deviation;

    if (isfinite(deviation) && isinf(squared)) {
        return false;
    }

    const double next = *sum + squared;

    if (isfinite(*sum) &&
        isfinite(squared) &&
        isinf(next)) {
        return false;
    }

    *sum = next;

    return true;
}

static inline error_code_t _stdev_double_tail(
    const double* data,
    size_t i,
    size_t len,
    double mean,
    double sum,
    double* value
) {
    for (; i < len; ++i) {
        if (!_stdev_double_checked_accumulate(
                &sum,
                data[i],
                mean)) {
            return NUMERIC_OVERFLOW;
        }
    }

    *value = sum;

    return NO_ERROR;
}

static inline bool _stdev_double_reduce(
    const double* partial,
    size_t lanes,
    double* sum
) {
    for (size_t i = 0u; i < lanes; ++i) {
        const double next = *sum + partial[i];

        if (isfinite(*sum) &&
            isfinite(partial[i]) &&
            isinf(next)) {
            return false;
        }

        *sum = next;
    }

    return true;
}
// -------------------------------------------------------------------------------- 

#if defined(__aarch64__) || defined(_M_ARM64)

static inline bool _stdev_double_neon_overflow(
    float64x2_t a,
    float64x2_t b,
    float64x2_t result
) {
    const float64x2_t infinity =
        vdupq_n_f64(INFINITY);

    const float64x2_t abs_a =
        vabsq_f64(a);

    const float64x2_t abs_b =
        vabsq_f64(b);

    const float64x2_t abs_result =
        vabsq_f64(result);

    const uint64x2_t finite_a =
        vcltq_f64(abs_a, infinity);

    const uint64x2_t finite_b =
        vcltq_f64(abs_b, infinity);

    const uint64x2_t infinite_result =
        vceqq_f64(abs_result, infinity);

    const uint64x2_t overflow = vandq_u64(
        vandq_u64(finite_a, finite_b),
        infinite_result
    );

    const uint64_t combined =
        vgetq_lane_u64(overflow, 0) |
        vgetq_lane_u64(overflow, 1);

    return combined != UINT64_C(0);
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_squared_dev_double(
    const double* data,
    size_t len,
    double mean,
    double* value
) {
#if defined(__aarch64__) || defined(_M_ARM64)

    const size_t lanes = 2u;

    size_t i = 0u;

    const float64x2_t vmean =
        vdupq_n_f64(mean);

    float64x2_t vsum =
        vdupq_n_f64(0.0);

    for (; (len - i) >= lanes; i += lanes) {
        const float64x2_t elements =
            vld1q_f64(data + i);

        const float64x2_t deviation =
            vsubq_f64(elements, vmean);

        if (_stdev_double_neon_overflow(
                elements,
                vmean,
                deviation)) {
            return NUMERIC_OVERFLOW;
        }

        const float64x2_t squared =
            vmulq_f64(deviation, deviation);

        if (_stdev_double_neon_overflow(
                deviation,
                deviation,
                squared)) {
            return NUMERIC_OVERFLOW;
        }

        const float64x2_t next =
            vaddq_f64(vsum, squared);

        if (_stdev_double_neon_overflow(
                vsum,
                squared,
                next)) {
            return NUMERIC_OVERFLOW;
        }

        vsum = next;
    }

    double partial[2];

    vst1q_f64(partial, vsum);

    double sum = 0.0;

    if (!_stdev_double_reduce(
            partial,
            lanes,
            &sum)) {
        return NUMERIC_OVERFLOW;
    }

    return _stdev_double_tail(
        data,
        i,
        len,
        mean,
        sum,
        value
    );

#else

    /*
     * AArch32 NEON does not support vectorized
     * double-precision floating-point arithmetic.
     */

    return _stdev_double_tail(
        data,
        0u,
        len,
        mean,
        0.0,
        value
    );

#endif
}
// ================================================================================ 
// ================================================================================ 
#endif /* CSALT_SIMD_NEON_DOUBLE_INL */

