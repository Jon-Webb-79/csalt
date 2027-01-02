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
#ifndef CSALT_SIMD_SVE_DOUBLE_INL
#define CSALT_SIMD_SVE_DOUBLE_INL

#include <arm_sve.h>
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
 
    size_t vl = svcntd();   /* number of double elements per SVE vector */
 
    if (len >= vl) {
        svfloat64_t target = svdup_n_f64(value);
        svfloat64_t tol    = svdup_n_f64(tolerance);
 
        size_t i = 0u;
        for (; i + vl <= len; i += vl) {
            svbool_t    pg      = svwhilelt_b64((uint64_t)i, (uint64_t)len);
            svfloat64_t chunk   = svld1_f64(pg, data + i);
            svfloat64_t diff    = svsub_f64_z(pg, chunk, target);
            svfloat64_t absdiff = svabs_f64_z(pg, diff);
            svbool_t    match   = svcmple_f64(pg, absdiff, tol);
 
            if (svptest_any(pg, match)) {
                svuint64_t lane_idx    = svindex_u64(0u, 1u);
                svbool_t   first_match = svbrka_b_z(match, match);
                uint64_t   lane = svlasta_u64(first_match, lane_idx);
                return i + (size_t)lane;
            }
        }
 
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
 
    size_t      vl  = svcntd();
    svfloat64_t tol = svdup_n_f64(tolerance);
 
    size_t i = 0u;
    for (; i + vl <= len; i += vl) {
        svbool_t    pg      = svwhilelt_b64((uint64_t)i, (uint64_t)len);
        svfloat64_t va      = svld1_f64(pg, a + i);
        svfloat64_t vb      = svld1_f64(pg, b + i);
        svfloat64_t diff    = svsub_f64_z(pg, va, vb);
        svfloat64_t absdiff = svabs_f64_z(pg, diff);
        svbool_t    pass    = svcmple_f64(pg, absdiff, tol);
        if (svptest_any(pg, svnot_b_z(pg, pass))) return false;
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
    double   cur_min = *out;
    size_t   i       = 0u;
    uint64_t vl      = svcntd();         /* double elements per SVE register */
 
    if (len >= vl) {
        svfloat64_t vmin  = svdup_n_f64(INFINITY);
        svbool_t    ptrue = svptrue_b64();
 
        for (; i + vl <= len; i += vl) {
            svfloat64_t v = svld1_f64(ptrue, data + i);
 
            svbool_t nan_pred = svcmpuo_f64(ptrue, v, v);
            if (svptest_any(ptrue, nan_pred)) { *out = NAN; return NO_ERROR; }
 
            vmin = svmin_f64_x(ptrue, vmin, v);
        }
 
        cur_min = svminv_f64(ptrue, vmin);
        if (isinf(cur_min) && cur_min < 0.0) { *out = -INFINITY; return NO_ERROR; }
    }
 
    /* Predicated tail */
    if (i < len) {
        svbool_t    pred = svwhilelt_b64((uint64_t)i, (uint64_t)len);
        svfloat64_t v    = svld1_f64(pred, data + i);
 
        svbool_t nan_pred = svcmpuo_f64(pred, v, v);
        if (svptest_any(pred, nan_pred)) { *out = NAN; return NO_ERROR; }
 
        svfloat64_t vmin = svdup_n_f64(cur_min);
        vmin = svmin_f64_x(pred, vmin, v);
        double tail_min = svminv_f64(pred, vmin);
        if (tail_min < cur_min) cur_min = tail_min;
    }
 
    *out = cur_min;
    return NO_ERROR;
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_double(const double* data,
                                           size_t len,
                                           double* out) {
    size_t i = 0u;
    double max_val = *out;

    if (max_val == INFINITY) return NO_ERROR;

    const size_t vl = svcntd();
    svfloat64_t vmax = svdup_n_f64(-INFINITY);

    /* Process vectors using predication. */
    while (i < len) {
        size_t remaining = len - i;

        svbool_t pg = svwhilelt_b64(
            (uint64_t)0,
            (uint64_t)remaining);

        svfloat64_t v = svld1_f64(pg, data + i);

        /* Exclude NaN elements from the active predicate. */
        svbool_t ordered = svcmpeq_f64(pg, v, v);

        /* Preserve accumulator values in inactive lanes. */
        vmax = svmaxnm_f64_m(ordered, vmax, v);

        if (remaining <= vl) break;

        i += vl;
    }

    /* Horizontal maximum-number reduction. */
    double vec_max = svmaxnmv_f64(svptrue_b64(), vmax);

    if (vec_max > max_val ||
        (vec_max == 0.0 && max_val == 0.0 &&
         !signbit(vec_max))) {
        max_val = vec_max;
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

#define DOUBLE_SUM_SVE_MAX_LANES 32u
// ================================================================================

static inline bool _sum_double_overflow_sve(
    svbool_t pg,
    svfloat64_t a,
    svfloat64_t b,
    svfloat64_t result
) {
    /*
     * Remove the sign bits.
     */
    const svfloat64_t abs_a = svabs_f64_x(
        pg,
        a
    );

    const svfloat64_t abs_b = svabs_f64_x(
        pg,
        b
    );

    const svfloat64_t abs_result = svabs_f64_x(
        pg,
        result
    );

    /*
     * Identify finite operands.
     */
    const svbool_t finite_a = svcmple_n_f64(
        pg,
        abs_a,
        DBL_MAX
    );

    const svbool_t finite_b = svcmple_n_f64(
        pg,
        abs_b,
        DBL_MAX
    );

    /*
     * Identify infinite results.
     */
    const svbool_t infinite_result = svcmpeq_n_f64(
        pg,
        abs_result,
        INFINITY
    );

    /*
     * Identify lanes containing two finite operands.
     */
    const svbool_t finite_operands = svand_b_z(
        pg,
        finite_a,
        finite_b
    );

    /*
     * Identify numerical overflow.
     */
    const svbool_t overflow = svand_b_z(
        pg,
        finite_operands,
        infinite_result
    );

    return svptest_any(pg, overflow);
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_double(
    const double* data,
    size_t len,
    double* value
) {
    const size_t lanes = svcntd();

    const svbool_t pg = svptrue_b64();

    svfloat64_t acc = svdup_n_f64(0.0);

    size_t i = 0u;

    for (; len - i >= lanes; i += lanes) {
        const svfloat64_t v = svld1_f64(
            pg,
            data + i
        );

        const svfloat64_t next = svadd_f64_x(
            pg,
            acc,
            v
        );

        if (_sum_double_overflow_sve(pg, acc, v, next)) {
            return NUMERIC_OVERFLOW;
        }

        acc = next;
    }

    /*
     * The maximum SVE vector length is 2048 bits,
     * corresponding to 32 double-precision values.
     *
     * A fixed-size array avoids variable-length
     * arrays and dynamic memory allocation.
     */
    double partial[DOUBLE_SUM_SVE_MAX_LANES];

    svst1_f64(pg, partial, acc);

    double sum = 0.0;

    if (!_sum_double_reduce(partial, lanes, &sum)) {
        return NUMERIC_OVERFLOW;
    }

    /*
     * Use checked scalar arithmetic for the
     * remaining elements.
     */
    return _sum_double_tail(
        data,
        i,
        len,
        sum,
        value
    );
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

static inline bool _stdev_double_sve_overflow(
    svbool_t pg,
    svfloat64_t a,
    svfloat64_t b,
    svfloat64_t result
) {
    const svfloat64_t infinity =
        svdup_n_f64(INFINITY);

    const svfloat64_t abs_a =
        svabs_f64_x(pg, a);

    const svfloat64_t abs_b =
        svabs_f64_x(pg, b);

    const svfloat64_t abs_result =
        svabs_f64_x(pg, result);

    const svbool_t finite_a =
        svcmplt_f64(
            pg,
            abs_a,
            infinity
        );

    const svbool_t finite_b =
        svcmplt_f64(
            pg,
            abs_b,
            infinity
        );

    const svbool_t infinite_result =
        svcmpeq_f64(
            pg,
            abs_result,
            infinity
        );

    const svbool_t finite_operands =
        svand_b_z(
            pg,
            finite_a,
            finite_b
        );

    const svbool_t overflow =
        svand_b_z(
            pg,
            finite_operands,
            infinite_result
        );

    return svptest_any(pg, overflow);
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_squared_dev_double(
    const double* data,
    size_t len,
    double mean,
    double* value
) {
    const size_t lanes = (size_t)svcntd();

    const svbool_t pg = svptrue_b64();

    size_t i = 0u;

    const svfloat64_t vmean =
        svdup_n_f64(mean);

    svfloat64_t vsum =
        svdup_n_f64(0.0);

    for (; (len - i) >= lanes; i += lanes) {
        const svfloat64_t elements =
            svld1_f64(pg, data + i);

        const svfloat64_t deviation =
            svsub_f64_x(
                pg,
                elements,
                vmean
            );

        if (_stdev_double_sve_overflow(
                pg,
                elements,
                vmean,
                deviation)) {
            return NUMERIC_OVERFLOW;
        }

        const svfloat64_t squared =
            svmul_f64_x(
                pg,
                deviation,
                deviation
            );

        if (_stdev_double_sve_overflow(
                pg,
                deviation,
                deviation,
                squared)) {
            return NUMERIC_OVERFLOW;
        }

        const svfloat64_t next =
            svadd_f64_x(
                pg,
                vsum,
                squared
            );

        if (_stdev_double_sve_overflow(
                pg,
                vsum,
                squared,
                next)) {
            return NUMERIC_OVERFLOW;
        }

        vsum = next;
    }

    /*
     * The maximum architectural SVE vector width is
     * 2048 bits, accommodating 32 double elements.
     */

    double partial[32];

    svst1_f64(pg, partial, vsum);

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
}
// ================================================================================ 
// ================================================================================ 
#endif /* CSALT_SIMD_SVE_DOUBLE_INL */

