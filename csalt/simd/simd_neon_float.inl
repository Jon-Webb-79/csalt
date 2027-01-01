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
#ifndef CSALT_SIMD_NEON_FLOAT_INL
#define CSALT_SIMD_NEON_FLOAT_INL

#include "c_error.h"

#include <arm_neon.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <float.h>
#include <math.h>
// ================================================================================ 
// ================================================================================ 

/**
 * Convert a uint32x4_t comparison mask (lanes are 0x00000000 or 0xFFFFFFFF)
 * into a scalar bitmask with one bit per lane for __builtin_ctzll.
 */
static inline uint64_t _neon_mask_f32(uint32x4_t cmp) {
    uint8x8_t narrow = vshrn_n_u32(cmp, 4);
    uint64_t  mask64;
    vst1_u8((uint8_t*)&mask64, narrow);
    return mask64;
}
 
// ================================================================================
// Public interface
// ================================================================================
 
static size_t simd_lsearch_float(const float* data,
                                 size_t       len,
                                 float        value,
                                 float        tolerance) {
    if (data == NULL || len == 0u) return SIZE_MAX;
 
    const size_t elems_per_reg = 4u;
 
    if (len >= elems_per_reg) {
        float32x4_t target = vdupq_n_f32(value);
        float32x4_t tol    = vdupq_n_f32(tolerance);
 
        size_t i = 0u;
        for (; i + elems_per_reg <= len; i += elems_per_reg) {
            float32x4_t chunk   = vld1q_f32(data + i);
            float32x4_t diff    = vsubq_f32(chunk, target);
            float32x4_t absdiff = vabsq_f32(diff);
            /* vcleq_f32: absdiff <= tol, element-wise */
            uint32x4_t  cmp     = vcleq_f32(absdiff, tol);
 
            /* vmaxvq_u32: returns non-zero if any lane matched */
            if (vmaxvq_u32(cmp) != 0u) {
                uint64_t mask = _neon_mask_f32(cmp);
                return i + (size_t)(__builtin_ctzll(mask) / 8u);
            }
        }
 
        /* Scalar remainder */
        for (; i < len; i++) {
            float diff = data[i] - value;
            if (diff < 0.0f) diff = -diff;
            if (diff <= tolerance) return i;
        }
        return SIZE_MAX;
    }
 
    for (size_t i = 0u; i < len; i++) {
        float diff = data[i] - value;
        if (diff < 0.0f) diff = -diff;
        if (diff <= tolerance) return i;
    }
    return SIZE_MAX;
}
// -------------------------------------------------------------------------------- 

static bool simd_floats_equal(const float* a,
                               const float* b,
                               size_t       len,
                               float        tolerance) {
    if (a == NULL || b == NULL) return false;
    if (len == 0u)              return true;
    if (a == b)                 return true;
 
    float32x4_t tol = vdupq_n_f32(tolerance);
 
    size_t i = 0u;
    for (; i + 4u <= len; i += 4u) {
        float32x4_t va      = vld1q_f32(a + i);
        float32x4_t vb      = vld1q_f32(b + i);
        float32x4_t diff    = vsubq_f32(va, vb);
        float32x4_t absdiff = vabsq_f32(diff);
        uint32x4_t  cmp     = vcleq_f32(absdiff, tol);
        if (vminvq_u32(cmp) == 0u) return false;
    }
 
    for (; i < len; i++) {
        float diff = a[i] - b[i];
        if (diff != diff)     return false;
        if (diff < 0.0f)      diff = -diff;
        if (diff > tolerance) return false;
    }
    return true;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_min_float(const float* data,
                                          size_t       len,
                                          float*       out) {
    float  cur_min = *out;
    size_t i       = 0u;
 
    if (len >= 4u) {
        float32x4_t vmin    = vdupq_n_f32(*out);
        uint32x4_t  has_nan = vdupq_n_u32(0u);
 
        for (; i + 4u <= len; i += 4u) {
            float32x4_t v = vld1q_f32(data + i);
 
            /* NaN check: vceqq_f32(v, v) is 0 for NaN lanes */
            uint32x4_t nan_mask = vmvnq_u32(vceqq_f32(v, v));
            has_nan = vorrq_u32(has_nan, nan_mask);
 
            vmin = vminq_f32(vmin, v);
 
            /* Early-exit on NaN */
            if (vmaxvq_u32(has_nan)) { *out = NAN; return NO_ERROR; }
        }
 
        cur_min = vminvq_f32(vmin);
        if (isinf(cur_min) && cur_min < 0.0f) { *out = -INFINITY; return NO_ERROR; }
    }
 
    /* Scalar tail */
    for (; i < len; i++) {
        if (isnan(data[i])) { *out = NAN; return NO_ERROR; }
        if (data[i] < cur_min) {
            cur_min = data[i];
            if (isinf(cur_min) && cur_min < 0.0f) { *out = -INFINITY; return NO_ERROR; }
        }
    }
 
    *out = cur_min;
    return NO_ERROR;
}

// --------------------------------------------------------------------------------

/**
 * @brief Computes a packed floating-point maximum using NEON.
 *
 * Ignores NaN values in the second operand and prefers positive
 * zero over negative zero.
 */
static inline float32x4_t simd_max_ps_neon(float32x4_t a,
                                           float32x4_t b) {
    /* NaN values do not compare equal to themselves. */
    uint32x4_t ordered = vceqq_f32(b, b);

    /* Replace NaN elements with the corresponding accumulator. */
    b = vbslq_f32(ordered, b, a);

    return vmaxq_f32(a, b);
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_float(const float* data,
                                          size_t len,
                                          float* out) {
    size_t i = 0u;
    float max_val = *out;

    if (max_val == INFINITY) return NO_ERROR;

    float32x4_t vmax = vdupq_n_f32(-INFINITY);

    /* Process 4 elements per iteration. */
    for (; len - i >= 4u; i += 4u) {
        float32x4_t v = vld1q_f32(data + i);

        vmax = simd_max_ps_neon(vmax, v);
    }

    /* Horizontal maximum reduction. */
#if defined(__aarch64__)

    float vec_max = vmaxvq_f32(vmax);

#else

    float32x2_t max2 = vmax_f32(
        vget_low_f32(vmax),
        vget_high_f32(vmax));

    max2 = vpmax_f32(max2, max2);

    float vec_max = vget_lane_f32(max2, 0);

#endif

    if (vec_max > max_val ||
        (vec_max == 0.0f && max_val == 0.0f &&
         !signbit(vec_max))) {
        max_val = vec_max;
    }

    if (max_val == INFINITY) {
        *out = max_val;
        return NO_ERROR;
    }

    /* Process remaining elements. */
    for (; i < len; i++) {
        float v = data[i];

        if (isnan(v)) continue;

        if (v > max_val ||
            (v == 0.0f && max_val == 0.0f && !signbit(v))) {
            max_val = v;

            if (max_val == INFINITY) break;
        }
    }

    *out = max_val;
    return NO_ERROR;
}
// -------------------------------------------------------------------------------- 

static inline bool _sum_float_checked_add(
    float* sum,
    float value
) {
    const float result = *sum + value;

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

static inline error_code_t _sum_float_tail(
    const float* data,
    size_t i,
    size_t len,
    float sum,
    float* value
) {
    for (; i < len; ++i) {
        if (!_sum_float_checked_add(&sum, data[i])) {
            return NUMERIC_OVERFLOW;
        }
    }

    *value = sum;

    return NO_ERROR;
}
// ================================================================================

static inline bool _sum_float_reduce(
    const float* partial,
    size_t lanes,
    float* sum
) {
    for (size_t i = 0u; i < lanes; ++i) {
        if (!_sum_float_checked_add(sum, partial[i])) {
            return false;
        }
    }

    return true;
}
// -------------------------------------------------------------------------------- 

#include <arm_neon.h>
// ================================================================================

static inline bool _sum_float_overflow_neon(
    float32x4_t a,
    float32x4_t b,
    float32x4_t result
) {
    const float32x4_t max_finite = vdupq_n_f32(
        FLT_MAX
    );

    const float32x4_t infinity = vdupq_n_f32(
        INFINITY
    );

    /*
     * Remove the sign bits.
     */
    const float32x4_t abs_a = vabsq_f32(a);
    const float32x4_t abs_b = vabsq_f32(b);

    const float32x4_t abs_result = vabsq_f32(
        result
    );

    /*
     * Identify finite operands.
     */
    const uint32x4_t finite_a = vcleq_f32(
        abs_a,
        max_finite
    );

    const uint32x4_t finite_b = vcleq_f32(
        abs_b,
        max_finite
    );

    /*
     * Identify infinite results.
     */
    const uint32x4_t infinite_result = vceqq_f32(
        abs_result,
        infinity
    );

    const uint32x4_t overflow = vandq_u32(
        vandq_u32(finite_a, finite_b),
        infinite_result
    );

#if defined(__aarch64__) || defined(_M_ARM64)

    /*
     * AArch64 provides a native horizontal
     * maximum reduction.
     */
    return vmaxvq_u32(overflow) != UINT32_C(0);

#else

    /*
     * ARM32-compatible reduction.
     */
    const uint32x2_t combined = vorr_u32(
        vget_low_u32(overflow),
        vget_high_u32(overflow)
    );

    return (vget_lane_u32(combined, 0) |
            vget_lane_u32(combined, 1)) != UINT32_C(0);

#endif
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_float(
    const float* data,
    size_t len,
    float* value
) {
    const size_t lanes = 4u;

    float32x4_t acc = vdupq_n_f32(0.0f);

    size_t i = 0u;

    for (; len - i >= lanes; i += lanes) {
        const float32x4_t v = vld1q_f32(data + i);

        const float32x4_t next = vaddq_f32(acc, v);

        if (_sum_float_overflow_neon(acc, v, next)) {
            return NUMERIC_OVERFLOW;
        }

        acc = next;
    }

    float partial[4];

    vst1q_f32(partial, acc);

    float sum = 0.0f;

    if (!_sum_float_reduce(partial, lanes, &sum)) {
        return NUMERIC_OVERFLOW;
    }

    return _sum_float_tail(
        data,
        i,
        len,
        sum,
        value
    );
}
// -------------------------------------------------------------------------------- 

static inline bool _stdev_float_checked_accumulate(
    float* sum,
    float element,
    float mean
) {
    const float deviation = element - mean;

    if (isfinite(element) &&
        isfinite(mean) &&
        isinf(deviation)) {

        return false;
    }

    const float squared = deviation * deviation;

    if (isfinite(deviation) && isinf(squared)) {
        return false;
    }

    const float next = *sum + squared;

    if (isfinite(*sum) &&
        isfinite(squared) &&
        isinf(next)) {

        return false;
    }

    *sum = next;

    return true;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t _stdev_float_tail(
    const float* data,
    size_t i,
    size_t len,
    float mean,
    float sum,
    float* value
) {
    for (; i < len; ++i) {
        if (!_stdev_float_checked_accumulate(
                &sum,
                data[i],
                mean)) {

            return NUMERIC_OVERFLOW;
        }
    }

    *value = sum;

    return NO_ERROR;
}
// -------------------------------------------------------------------------------- 

static inline bool _stdev_float_reduce(
    const float* partial,
    size_t lanes,
    float* sum
) {
    for (size_t i = 0u; i < lanes; ++i) {
        const float next = *sum + partial[i];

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

static inline bool _stdev_float_neon_overflow(
    float32x4_t a,
    float32x4_t b,
    float32x4_t result
) {
    const float32x4_t inf =
        vdupq_n_f32(INFINITY);

    const float32x4_t abs_a =
        vabsq_f32(a);

    const float32x4_t abs_b =
        vabsq_f32(b);

    const float32x4_t abs_result =
        vabsq_f32(result);

    const uint32x4_t finite_a =
        vcltq_f32(abs_a, inf);

    const uint32x4_t finite_b =
        vcltq_f32(abs_b, inf);

    const uint32x4_t infinite_result =
        vceqq_f32(abs_result, inf);

    const uint32x4_t finite_inputs =
        vandq_u32(finite_a, finite_b);

    const uint32x4_t overflow =
        vandq_u32(finite_inputs, infinite_result);

#if defined(__aarch64__)

    return vmaxvq_u32(overflow) != 0u;

#else

    const uint32x2_t low =
        vget_low_u32(overflow);

    const uint32x2_t high =
        vget_high_u32(overflow);

    const uint32x2_t combined =
        vorr_u32(low, high);

    return (
        vget_lane_u32(combined, 0) |
        vget_lane_u32(combined, 1)
    ) != 0u;

#endif
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_squared_dev_float(
    const float* data,
    size_t len,
    float mean,
    float* value
) {
    const size_t lanes = 4u;
    size_t i = 0u;

    const float32x4_t vmean =
        vdupq_n_f32(mean);

    float32x4_t vsum =
        vdupq_n_f32(0.0f);

    for (; (len - i) >= lanes; i += lanes) {
        const float32x4_t elements =
            vld1q_f32(data + i);

        const float32x4_t deviation =
            vsubq_f32(elements, vmean);

        if (_stdev_float_neon_overflow(
                elements,
                vmean,
                deviation)) {

            return NUMERIC_OVERFLOW;
        }

        const float32x4_t squared =
            vmulq_f32(deviation, deviation);

        if (_stdev_float_neon_overflow(
                deviation,
                deviation,
                squared)) {

            return NUMERIC_OVERFLOW;
        }

        const float32x4_t next =
            vaddq_f32(vsum, squared);

        if (_stdev_float_neon_overflow(
                vsum,
                squared,
                next)) {

            return NUMERIC_OVERFLOW;
        }

        vsum = next;
    }

    float partial[4];

    vst1q_f32(partial, vsum);

    float sum = 0.0f;

    if (!_stdev_float_reduce(partial, lanes, &sum)) {
        return NUMERIC_OVERFLOW;
    }

    return _stdev_float_tail(
        data,
        i,
        len,
        mean,
        sum,
        value
    );
}
// ================================================================================ 
// ================================================================================ 
#endif /* CSALT_SIMD_NEON_FLOAT_INL */

