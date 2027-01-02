
// ================================================================================
// - File:    simd_sse2_lsearch_uint16.inl
// - Purpose: SSE2 implementation of simd_lsearch_uint16.
//            Searches for the first occurrence of value in an array of
//            uint16_t elements using SSE2 128-bit integer comparisons.
//
//            SSE2 provides _mm_cmpeq_epi16 which compares 8 uint16_t
//            lanes simultaneously.  _mm_movemask_epi8 extracts a 16-bit
//            byte mask from the comparison result; the position of the
//            first set bit divided by 2 gives the element index within
//            the current chunk.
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
#ifndef CSALT_SIMD_SSE2_DOUBLE_INL
#define CSALT_SIMD_SSE2_DOUBLE_INL

#include <emmintrin.h>   /* SSE2 */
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
 
    const size_t elems_per_reg = 2u;   /* 128 bits / 64 bits per double */
 
#if defined(__SSE2__)
    if (len >= elems_per_reg) {
        __m128d target   = _mm_set1_pd(value);
        __m128d tol      = _mm_set1_pd(tolerance);
        /* Mask to clear the IEEE 754 sign bit of a 64-bit double */
        __m128d abs_mask = _mm_castsi128_pd(
                               _mm_set_epi32(0x7FFFFFFF, 0xFFFFFFFF,
                                             0x7FFFFFFF, 0xFFFFFFFF));
 
        size_t i = 0u;
        for (; i + elems_per_reg <= len; i += elems_per_reg) {
            __m128d chunk   = _mm_loadu_pd(data + i);
            __m128d diff    = _mm_sub_pd(chunk, target);
            __m128d absdiff = _mm_and_pd(diff, abs_mask);
            __m128d cmp     = _mm_cmple_pd(absdiff, tol);
 
            /* _mm_movemask_pd: one bit per lane, no divide needed */
            int mask = _mm_movemask_pd(cmp);
            if (mask != 0) {
                return i + (size_t)__builtin_ctz((unsigned)mask);
            }
        }
 
        /* Scalar remainder for the last < 2 elements */
        for (; i < len; i++) {
            double diff = data[i] - value;
            if (diff < 0.0) diff = -diff;
            if (diff <= tolerance) return i;
        }
        return SIZE_MAX;
    }
#endif
 
    for (size_t i = 0u; i < len; i++) {
        double diff = data[i] - value;
        if (diff < 0.0) diff = -diff;
        if (diff <= tolerance) return i;
    }
    return SIZE_MAX;
// -------------------------------------------------------------------------------- 

static bool simd_doubles_equal(const double* a,
                                const double* b,
                                size_t        len,
                                double        tolerance) {
    if (a == NULL || b == NULL) return false;
    if (len == 0u)              return true;
    if (a == b)                 return true;
 
#if defined(__SSE2__)
    __m128d tol      = _mm_set1_pd(tolerance);
    __m128d abs_mask = _mm_castsi128_pd(
                           _mm_set_epi32(0x7FFFFFFF, 0xFFFFFFFF,
                                         0x7FFFFFFF, 0xFFFFFFFF));
 
    size_t i = 0u;
    for (; i + 2u <= len; i += 2u) {
        __m128d va      = _mm_loadu_pd(a + i);
        __m128d vb      = _mm_loadu_pd(b + i);
        __m128d diff    = _mm_sub_pd(va, vb);
        __m128d absdiff = _mm_and_pd(diff, abs_mask);
        __m128d cmp     = _mm_cmple_pd(absdiff, tol);
        if (_mm_movemask_pd(cmp) != 0x3) return false;
    }
 
    for (; i < len; i++) {
        double diff = a[i] - b[i];
        if (diff != diff)     return false;
        if (diff < 0.0)       diff = -diff;
        if (diff > tolerance) return false;
    }
    return true;
#endif
 
    for (size_t i = 0u; i < len; i++) {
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
    size_t i       = 0u;
 
    if (len >= 2u) {
        __m128d vmin    = _mm_set1_pd(*out);
        __m128d has_nan = _mm_setzero_pd();
 
        for (; i + 2u <= len; i += 2u) {
            __m128d v = _mm_loadu_pd(data + i);
            has_nan = _mm_or_pd(has_nan, _mm_cmpunord_pd(v, v));
            vmin = _mm_min_pd(vmin, v);
            if (_mm_movemask_pd(has_nan)) { *out = NAN; return NO_ERROR; }
        }
 
        /* Horizontal reduction: 2 → 1 */
        __m128d hi = _mm_unpackhi_pd(vmin, vmin);
        vmin = _mm_min_pd(vmin, hi);
        _mm_store_sd(&cur_min, vmin);
 
        if (isinf(cur_min) && cur_min < 0.0) { *out = -INFINITY; return NO_ERROR; }
    }
 
    /* Scalar tail (at most 1 element) */
    for (; i < len; i++) {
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

/**
 * @brief Computes a packed double-precision maximum using SSE2.
 *
 * Ignores NaN values in the second operand and prefers positive
 * zero over negative zero when both are present.
 *
 * The first operand must not contain NaN values.
 */
static inline __m128d simd_max_pd_sse2(__m128d a, __m128d b) {
    /* Identify non-NaN elements in the second operand. */
    __m128d ordered = _mm_cmpord_pd(b, b);

    /* Replace NaN elements with the corresponding accumulator. */
    b = _mm_or_pd(
        _mm_and_pd(ordered, b),
        _mm_andnot_pd(ordered, a));

    /* Compute maximum in both operand orders. */
    __m128d ab = _mm_max_pd(a, b);
    __m128d ba = _mm_max_pd(b, a);

    /* Resolve signed-zero ties in favor of positive zero. */
    return _mm_and_pd(ab, ba);
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_double(const double* data,
                                           size_t len,
                                           double* out) {
    size_t i = 0u;
    double max_val = *out;

    if (max_val == INFINITY) return NO_ERROR;

    __m128d vmax = _mm_set1_pd(-INFINITY);

    /* Process 2 elements per iteration. */
    for (; len - i >= 2u; i += 2u) {
        __m128d v = _mm_loadu_pd(data + i);

        vmax = simd_max_pd_sse2(vmax, v);
    }

    /* Horizontal maximum reduction. */
    vmax = simd_max_pd_sse2(
        vmax,
        _mm_shuffle_pd(vmax, vmax, 0x1));

    double vec_max = _mm_cvtsd_f64(vmax);

    if (vec_max > max_val ||
        (vec_max == 0.0 && max_val == 0.0 &&
         !signbit(vec_max))) {
        max_val = vec_max;
    }

    if (max_val == INFINITY) {
        *out = max_val;
        return NO_ERROR;
    }

    /* Process remaining elements. */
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

static inline bool _sum_double_overflow_sse2(
    __m128d a,
    __m128d b,
    __m128d result
) {
    const __m128d sign_mask = _mm_set1_pd(-0.0);

    const __m128d max_finite = _mm_set1_pd(DBL_MAX);
    const __m128d infinity   = _mm_set1_pd(INFINITY);

    /*
     * Remove the sign bits.
     */
    const __m128d abs_a = _mm_andnot_pd(
        sign_mask,
        a
    );

    const __m128d abs_b = _mm_andnot_pd(
        sign_mask,
        b
    );

    const __m128d abs_result = _mm_andnot_pd(
        sign_mask,
        result
    );

    /*
     * Identify finite operands.
     */
    const __m128d finite_a = _mm_cmple_pd(
        abs_a,
        max_finite
    );

    const __m128d finite_b = _mm_cmple_pd(
        abs_b,
        max_finite
    );

    /*
     * Identify infinite results.
     */
    const __m128d infinite_result = _mm_cmpeq_pd(
        abs_result,
        infinity
    );

    /*
     * Numerical overflow requires two finite
     * operands and an infinite result.
     */
    const __m128d overflow = _mm_and_pd(
        _mm_and_pd(finite_a, finite_b),
        infinite_result
    );

    return _mm_movemask_pd(overflow) != 0;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_double(
    const double* data,
    size_t len,
    double* value
) {
    const size_t lanes = 2u;

    __m128d acc = _mm_setzero_pd();

    size_t i = 0u;

    for (; len - i >= lanes; i += lanes) {
        const __m128d v = _mm_loadu_pd(data + i);

        const __m128d next = _mm_add_pd(acc, v);

        if (_sum_double_overflow_sse2(acc, v, next)) {
            return NUMERIC_OVERFLOW;
        }

        acc = next;
    }

    /*
     * Store accumulator lanes for checked
     * horizontal reduction.
     */
    double partial[2];

    _mm_storeu_pd(partial, acc);

    double sum = 0.0;

    if (!_sum_double_reduce(partial, lanes, &sum)) {
        return NUMERIC_OVERFLOW;
    }

    /*
     * Process remaining elements and write
     * the output upon successful completion.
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

static inline bool _stdev_double_sse2_overflow(
    __m128d a,
    __m128d b,
    __m128d result
) {
    const __m128d sign = _mm_set1_pd(-0.0);
    const __m128d infinity = _mm_set1_pd(INFINITY);

    const __m128d abs_a =
        _mm_andnot_pd(sign, a);

    const __m128d abs_b =
        _mm_andnot_pd(sign, b);

    const __m128d abs_result =
        _mm_andnot_pd(sign, result);

    const __m128d finite_a =
        _mm_cmplt_pd(abs_a, infinity);

    const __m128d finite_b =
        _mm_cmplt_pd(abs_b, infinity);

    const __m128d infinite_result =
        _mm_cmpeq_pd(abs_result, infinity);

    const __m128d overflow = _mm_and_pd(
        _mm_and_pd(finite_a, finite_b),
        infinite_result
    );

    return _mm_movemask_pd(overflow) != 0;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_squared_dev_double(
    const double* data,
    size_t len,
    double mean,
    double* value
) {
    const size_t lanes = 2u;

    size_t i = 0u;

    const __m128d vmean = _mm_set1_pd(mean);

    __m128d vsum = _mm_setzero_pd();

    for (; (len - i) >= lanes; i += lanes) {
        const __m128d elements =
            _mm_loadu_pd(data + i);

        const __m128d deviation =
            _mm_sub_pd(elements, vmean);

        if (_stdev_double_sse2_overflow(
                elements,
                vmean,
                deviation)) {
            return NUMERIC_OVERFLOW;
        }

        const __m128d squared =
            _mm_mul_pd(deviation, deviation);

        if (_stdev_double_sse2_overflow(
                deviation,
                deviation,
                squared)) {
            return NUMERIC_OVERFLOW;
        }

        const __m128d next =
            _mm_add_pd(vsum, squared);

        if (_stdev_double_sse2_overflow(
                vsum,
                squared,
                next)) {
            return NUMERIC_OVERFLOW;
        }

        vsum = next;
    }

    double partial[2];

    _mm_storeu_pd(partial, vsum);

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
#endif /* CSALT_SIMD_SSE2_DOUBLE_INL */

