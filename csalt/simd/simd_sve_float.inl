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
// ================================================================================ 
// ================================================================================ 
#endif /* CSALT_SIMD_SVE_FLOAT_INL */

