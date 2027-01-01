// ================================================================================
// ================================================================================
// - File:    simd_sve_lsearch_uint16.inl
// - Purpose: ARM SVE implementation of simd_lsearch_uint16.
//            Searches for the first occurrence of value in an array of
//            uint16_t elements using SVE scalable vector comparisons.
//
//            SVE provides svcmpeq_u16 which compares all active lanes
//            simultaneously and returns a predicate register.  The
//            vector length is determined at runtime via svcnth() (number
//            of uint16_t elements per vector).  svptest_first checks
//            whether the first active true lane exists, and
//            svlasta_u16 with a first-true predicate extracts its index
//            via the lane position computed from the predicate.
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
#ifndef CSALT_SIMD_SVE_FLOAT_INL
#define CSALT_SIMD_SVE_FLOAT_INL

#include "c_error.h"

#include <arm_sve.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <float.h>
#include <math.h>
// ================================================================================ 
// ================================================================================ 

static size_t simd_lsearch_float(const float* data,
                                 size_t       len,
                                 float        value,
                                 float        tolerance) {
    if (data == NULL || len == 0u) return SIZE_MAX;
 
    size_t vl = svcntw();   /* number of float elements per SVE vector */
 
    if (len >= vl) {
        svfloat32_t target = svdup_n_f32(value);
        svfloat32_t tol    = svdup_n_f32(tolerance);
 
        size_t i = 0u;
        for (; i + vl <= len; i += vl) {
            svbool_t    pg      = svwhilelt_b32((uint64_t)i, (uint64_t)len);
            svfloat32_t chunk   = svld1_f32(pg, data + i);
            svfloat32_t diff    = svsub_f32_z(pg, chunk, target);
            svfloat32_t absdiff = svabs_f32_z(pg, diff);
            svbool_t    match   = svcmple_f32(pg, absdiff, tol);
 
            if (svptest_any(pg, match)) {
                svuint32_t lane_idx   = svindex_u32(0u, 1u);
                svbool_t   first_match = svbrka_b_z(match, match);
                uint32_t   lane = svlasta_u32(first_match, lane_idx);
                return i + (size_t)lane;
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
 
    size_t      vl  = svcntw();
    svfloat32_t tol = svdup_n_f32(tolerance);
 
    size_t i = 0u;
    for (; i + vl <= len; i += vl) {
        svbool_t    pg      = svwhilelt_b32((uint64_t)i, (uint64_t)len);
        svfloat32_t va      = svld1_f32(pg, a + i);
        svfloat32_t vb      = svld1_f32(pg, b + i);
        svfloat32_t diff    = svsub_f32_z(pg, va, vb);
        svfloat32_t absdiff = svabs_f32_z(pg, diff);
        svbool_t    pass    = svcmple_f32(pg, absdiff, tol);
        if (svptest_any(pg, svnot_b_z(pg, pass))) return false;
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
    float    cur_min = *out;
    size_t   i       = 0u;
    uint64_t vl      = svcntw();         /* float elements per SVE register */
 
    if (len >= vl) {
        svfloat32_t vmin  = svdup_n_f32(INFINITY);
        svbool_t    ptrue = svptrue_b32();
 
        for (; i + vl <= len; i += vl) {
            svfloat32_t v = svld1_f32(ptrue, data + i);
 
            /* NaN check: svcmpuo is true when either operand is NaN */
            svbool_t nan_pred = svcmpuo_f32(ptrue, v, v);
            if (svptest_any(ptrue, nan_pred)) { *out = NAN; return NO_ERROR; }
 
            vmin = svmin_f32_x(ptrue, vmin, v);
        }
 
        cur_min = svminv_f32(ptrue, vmin);
        if (isinf(cur_min) && cur_min < 0.0f) { *out = -INFINITY; return NO_ERROR; }
    }
 
    /* Predicated tail */
    if (i < len) {
        svbool_t    pred = svwhilelt_b32((uint64_t)i, (uint64_t)len);
        svfloat32_t v    = svld1_f32(pred, data + i);
 
        svbool_t nan_pred = svcmpuo_f32(pred, v, v);
        if (svptest_any(pred, nan_pred)) { *out = NAN; return NO_ERROR; }
 
        svfloat32_t vmin = svdup_n_f32(cur_min);
        vmin = svmin_f32_x(pred, vmin, v);
        float tail_min = svminv_f32(pred, vmin);
        if (tail_min < cur_min) cur_min = tail_min;
    }
 
    *out = cur_min;
    return NO_ERROR;
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_float(const float* data,
                                          size_t len,
                                          float* out) {
    size_t i = 0u;
    float max_val = *out;

    if (max_val == INFINITY) return NO_ERROR;

    const size_t vl = svcntw();
    svfloat32_t vmax = svdup_n_f32(-INFINITY);

    /* Process vectors using predication. */
    while (i < len) {
        size_t remaining = len - i;

        svbool_t pg = svwhilelt_b32(
            (uint64_t)0,
            (uint64_t)remaining);

        svfloat32_t v = svld1_f32(pg, data + i);

        /* Exclude NaN elements from the active predicate. */
        svbool_t ordered = svcmpeq_f32(pg, v, v);

        /* Preserve accumulator values in inactive lanes. */
        vmax = svmaxnm_f32_m(ordered, vmax, v);

        if (remaining <= vl) break;

        i += vl;
    }

    /* Horizontal maximum-number reduction. */
    float vec_max = svmaxnmv_f32(svptrue_b32(), vmax);

    if (vec_max > max_val ||
        (vec_max == 0.0f && max_val == 0.0f &&
         !signbit(vec_max))) {
        max_val = vec_max;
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

#define FLOAT_SUM_SVE_MAX_LANES 64u
// ================================================================================

static inline bool _sum_float_overflow_sve(
    svbool_t pg,
    svfloat32_t a,
    svfloat32_t b,
    svfloat32_t result
) {
    /*
     * Remove the sign bits.
     */
    const svfloat32_t abs_a = svabs_f32_x(pg, a);
    const svfloat32_t abs_b = svabs_f32_x(pg, b);

    const svfloat32_t abs_result = svabs_f32_x(
        pg,
        result
    );

    /*
     * Identify finite operands.
     */
    const svbool_t finite_a = svcmple_n_f32(
        pg,
        abs_a,
        FLT_MAX
    );

    const svbool_t finite_b = svcmple_n_f32(
        pg,
        abs_b,
        FLT_MAX
    );

    /*
     * Identify infinite results.
     */
    const svbool_t infinite_result = svcmpeq_n_f32(
        pg,
        abs_result,
        INFINITY
    );

    /*
     * Combine the predicates.
     */
    const svbool_t finite_operands = svand_b_z(
        pg,
        finite_a,
        finite_b
    );

    const svbool_t overflow = svand_b_z(
        pg,
        finite_operands,
        infinite_result
    );

    return svptest_any(pg, overflow);
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_float(
    const float* data,
    size_t len,
    float* value
) {
    const size_t lanes = svcntw();

    const svbool_t pg = svptrue_b32();

    svfloat32_t acc = svdup_n_f32(0.0f);

    size_t i = 0u;

    for (; len - i >= lanes; i += lanes) {
        const svfloat32_t v = svld1_f32(
            pg,
            data + i
        );

        const svfloat32_t next = svadd_f32_x(
            pg,
            acc,
            v
        );

        if (_sum_float_overflow_sve(pg, acc, v, next)) {
            return NUMERIC_OVERFLOW;
        }

        acc = next;
    }

    /*
     * The architectural maximum SVE vector length
     * is 2048 bits, corresponding to 64 floats.
     *
     * A fixed-size array avoids variable-length
     * arrays and dynamic memory allocation.
     */
    float partial[FLOAT_SUM_SVE_MAX_LANES];

    svst1_f32(pg, partial, acc);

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

static inline bool _stdev_float_sve_overflow(
    svbool_t pg,
    svfloat32_t a,
    svfloat32_t b,
    svfloat32_t result
) {
    const svfloat32_t inf =
        svdup_n_f32(INFINITY);

    const svfloat32_t abs_a =
        svabs_f32_x(pg, a);

    const svfloat32_t abs_b =
        svabs_f32_x(pg, b);

    const svfloat32_t abs_result =
        svabs_f32_x(pg, result);

    const svbool_t finite_a =
        svcmplt_f32(pg, abs_a, inf);

    const svbool_t finite_b =
        svcmplt_f32(pg, abs_b, inf);

    const svbool_t infinite_result =
        svcmpeq_f32(pg, abs_result, inf);

    const svbool_t finite_inputs =
        svand_b_z(pg, finite_a, finite_b);

    const svbool_t overflow =
        svand_b_z(
            pg,
            finite_inputs,
            infinite_result
        );

    return svptest_any(pg, overflow);
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_squared_dev_float(
    const float* data,
    size_t len,
    float mean,
    float* value
) {
    const size_t lanes = (size_t)svcntw();
    size_t i = 0u;

    const svbool_t pg = svptrue_b32();

    const svfloat32_t vmean =
        svdup_n_f32(mean);

    svfloat32_t vsum =
        svdup_n_f32(0.0f);

    for (; (len - i) >= lanes; i += lanes) {
        const svfloat32_t elements =
            svld1_f32(pg, data + i);

        const svfloat32_t deviation =
            svsub_f32_x(pg, elements, vmean);

        if (_stdev_float_sve_overflow(
                pg,
                elements,
                vmean,
                deviation)) {

            return NUMERIC_OVERFLOW;
        }

        const svfloat32_t squared =
            svmul_f32_x(
                pg,
                deviation,
                deviation
            );

        if (_stdev_float_sve_overflow(
                pg,
                deviation,
                deviation,
                squared)) {

            return NUMERIC_OVERFLOW;
        }

        const svfloat32_t next =
            svadd_f32_x(pg, vsum, squared);

        if (_stdev_float_sve_overflow(
                pg,
                vsum,
                squared,
                next)) {

            return NUMERIC_OVERFLOW;
        }

        vsum = next;
    }

    /*
     * Maximum SVE vector length:
     *
     * 2048 bits / 32 bits = 64 float elements.
     */
    float partial[64];

    svst1_f32(pg, partial, vsum);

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
#endif /* CSALT_SIMD_SVE_FLOAT_INL */

