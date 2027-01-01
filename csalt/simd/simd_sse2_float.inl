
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
#ifndef CSALT_SIMD_SSE2_FLOAT_INL
#define CSALT_SIMD_SSE2_FLOAT_INL

#include "c_error.h"

#include <emmintrin.h>   /* SSE2 */
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <math.h>
#include <float.h>
// ================================================================================ 
// ================================================================================ 

static size_t simd_lsearch_float(const float* data,
                                 size_t       len,
                                 float        value,
                                 float        tolerance) {
    if (data == NULL || len == 0u) return SIZE_MAX;
 
    const size_t elems_per_reg = 4u;   /* 128 bits / 32 bits per float */
 
#if defined(__SSE2__)
    if (len >= elems_per_reg) {
        __m128 target = _mm_set1_ps(value);
        __m128 tol    = _mm_set1_ps(tolerance);
        /* Mask to clear the sign bit and compute absolute value */
        __m128 abs_mask = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
 
        size_t i = 0u;
        for (; i + elems_per_reg <= len; i += elems_per_reg) {
            __m128 chunk   = _mm_loadu_ps(data + i);
            __m128 diff    = _mm_sub_ps(chunk, target);
            __m128 absdiff = _mm_and_ps(diff, abs_mask);
            __m128 cmp     = _mm_cmple_ps(absdiff, tol);
 
            /* _mm_movemask_ps: one bit per lane, no divide needed */
            int mask = _mm_movemask_ps(cmp);
            if (mask != 0) {
                return i + (size_t)__builtin_ctz((unsigned)mask);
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
#endif
 
    /* Scalar fallback */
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
 
#if defined(__SSE2__)
    __m128 tol      = _mm_set1_ps(tolerance);
    __m128 abs_mask = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
 
    size_t i = 0u;
    for (; i + 4u <= len; i += 4u) {
        __m128 va      = _mm_loadu_ps(a + i);
        __m128 vb      = _mm_loadu_ps(b + i);
        __m128 diff    = _mm_sub_ps(va, vb);
        __m128 absdiff = _mm_and_ps(diff, abs_mask);
        __m128 cmp     = _mm_cmple_ps(absdiff, tol);
        if (_mm_movemask_ps(cmp) != 0xF) return false;
    }
 
    for (; i < len; i++) {
        float diff = a[i] - b[i];
        if (diff != diff)        return false;   /* NaN check */
        if (diff < 0.0f)         diff = -diff;
        if (diff > tolerance)    return false;
    }
    return true;
#endif
 
    for (size_t i = 0u; i < len; i++) {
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
    float  cur_min = *out;               /* caller seeds with INFINITY */
    size_t i       = 0u;
 
    if (len >= 4u) {
        __m128 vmin    = _mm_set1_ps(*out);
        __m128 has_nan = _mm_setzero_ps();
 
        for (; i + 4u <= len; i += 4u) {
            __m128 v = _mm_loadu_ps(data + i);
 
            /* Track NaN: cmpunord(v, v) is -1 for NaN lanes */
            has_nan = _mm_or_ps(has_nan, _mm_cmpunord_ps(v, v));
 
            /* MINPS: skips NaN (returns non-NaN operand), but that is
             * correct for the min accumulation — NaN is caught above */
            vmin = _mm_min_ps(vmin, v);
 
            /* Early-exit on NaN detection */
            if (_mm_movemask_ps(has_nan)) {
                *out = NAN;
                return NO_ERROR;
            }
        }
 
        /* Horizontal reduction: 4 → 2 → 1 */
        __m128 shuf = _mm_movehl_ps(vmin, vmin);       /* [2,3,2,3] */
        vmin = _mm_min_ps(vmin, shuf);                  /* [min(0,2), min(1,3), ...] */
        shuf = _mm_shuffle_ps(vmin, vmin, _MM_SHUFFLE(1,1,1,1));
        vmin = _mm_min_ps(vmin, shuf);                  /* [min, ..., ..., ...] */
 
        _mm_store_ss(&cur_min, vmin);
 
        /* Check for -INFINITY after reduction */
        if (isinf(cur_min) && cur_min < 0.0f) {
            *out = -INFINITY;
            return NO_ERROR;
        }
    }
 
    /* Scalar tail */
    for (; i < len; i++) {
        if (isnan(data[i])) { *out = NAN; return NO_ERROR; }
        if (data[i] < cur_min) {
            cur_min = data[i];
            if (isinf(cur_min) && cur_min < 0.0f) {
                *out = -INFINITY;
                return NO_ERROR;
            }
        }
    }
 
    *out = cur_min;
    return NO_ERROR;
}

// --------------------------------------------------------------------------------

/**
 * @brief Computes a packed floating-point maximum using SSE2.
 *
 * Ignores NaN values in the second operand and prefers positive
 * zero over negative zero when both are present.
 *
 * The first operand must not contain NaN values.
 */
static inline __m128 simd_max_ps_sse2(__m128 a, __m128 b) {
    /* Identify non-NaN elements in the second operand. */
    __m128 ordered = _mm_cmpord_ps(b, b);

    /* Replace NaN elements with the corresponding accumulator. */
    b = _mm_or_ps(
        _mm_and_ps(ordered, b),
        _mm_andnot_ps(ordered, a));

    /* Compute maximum in both operand orders. */
    __m128 ab = _mm_max_ps(a, b);
    __m128 ba = _mm_max_ps(b, a);

    /* Resolve signed-zero ties in favor of positive zero. */
    return _mm_and_ps(ab, ba);
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_float(const float* data,
                                          size_t len,
                                          float* out) {
    size_t i = 0u;
    float max_val = *out;

    if (max_val == INFINITY) return NO_ERROR;

    __m128 vmax = _mm_set1_ps(-INFINITY);

    /* Process 4 elements per iteration. */
    for (; len - i >= 4u; i += 4u) {
        __m128 v = _mm_loadu_ps(data + i);

        vmax = simd_max_ps_sse2(vmax, v);
    }

    /* Horizontal maximum reduction. */
    vmax = simd_max_ps_sse2(
        vmax,
        _mm_shuffle_ps(vmax, vmax, _MM_SHUFFLE(1, 0, 3, 2)));

    vmax = simd_max_ps_sse2(
        vmax,
        _mm_shuffle_ps(vmax, vmax, _MM_SHUFFLE(2, 3, 0, 1)));

    float vec_max = _mm_cvtss_f32(vmax);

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

static inline bool _sum_float_overflow_sse2(
    __m128 a,
    __m128 b,
    __m128 result
) {
    const __m128 abs_mask = _mm_castsi128_ps(
        _mm_set1_epi32(INT32_MAX)
    );

    const __m128 max_finite = _mm_set1_ps(FLT_MAX);
    const __m128 infinity   = _mm_set1_ps(INFINITY);

    /*
     * Remove the sign bits.
     */
    const __m128 abs_a = _mm_and_ps(a, abs_mask);
    const __m128 abs_b = _mm_and_ps(b, abs_mask);

    const __m128 abs_result = _mm_and_ps(
        result,
        abs_mask
    );

    /*
     * Identify finite operands.
     * NaN and infinity do not satisfy these comparisons.
     */
    const __m128 finite_a = _mm_cmple_ps(
        abs_a,
        max_finite
    );

    const __m128 finite_b = _mm_cmple_ps(
        abs_b,
        max_finite
    );

    /*
     * Identify infinite results.
     */
    const __m128 infinite_result = _mm_cmpeq_ps(
        abs_result,
        infinity
    );

    /*
     * Overflow requires two finite operands
     * and an infinite result.
     */
    const __m128 overflow = _mm_and_ps(
        _mm_and_ps(finite_a, finite_b),
        infinite_result
    );

    return _mm_movemask_ps(overflow) != 0;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_float(
    const float* data,
    size_t len,
    float* value
) {
    const size_t lanes = 4u;

    __m128 acc = _mm_setzero_ps();

    size_t i = 0u;

    for (; len - i >= lanes; i += lanes) {
        const __m128 v = _mm_loadu_ps(data + i);

        const __m128 next = _mm_add_ps(acc, v);

        if (_sum_float_overflow_sse2(acc, v, next)) {
            return NUMERIC_OVERFLOW;
        }

        acc = next;
    }

    /*
     * Store the accumulator lanes for checked
     * horizontal reduction.
     */
    float partial[4];

    _mm_storeu_ps(partial, acc);

    float sum = 0.0f;

    if (!_sum_float_reduce(partial, lanes, &sum)) {
        return NUMERIC_OVERFLOW;
    }

    /*
     * Process remaining elements and write the
     * output only upon successful completion.
     */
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

static inline bool _stdev_float_sse2_overflow(
    __m128 a,
    __m128 b,
    __m128 result
) {
    const __m128 sign = _mm_set1_ps(-0.0f);
    const __m128 inf = _mm_set1_ps(INFINITY);

    const __m128 abs_a = _mm_andnot_ps(sign, a);
    const __m128 abs_b = _mm_andnot_ps(sign, b);
    const __m128 abs_result = _mm_andnot_ps(sign, result);

    const __m128 finite_a = _mm_cmplt_ps(abs_a, inf);
    const __m128 finite_b = _mm_cmplt_ps(abs_b, inf);
    const __m128 infinite_result =
        _mm_cmpeq_ps(abs_result, inf);

    const __m128 finite_inputs =
        _mm_and_ps(finite_a, finite_b);

    const __m128 overflow =
        _mm_and_ps(finite_inputs, infinite_result);

    return _mm_movemask_ps(overflow) != 0;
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

    const __m128 vmean = _mm_set1_ps(mean);

    __m128 vsum = _mm_setzero_ps();

    for (; (len - i) >= lanes; i += lanes) {
        const __m128 elements =
            _mm_loadu_ps(data + i);

        const __m128 deviation =
            _mm_sub_ps(elements, vmean);

        if (_stdev_float_sse2_overflow(
                elements,
                vmean,
                deviation)) {

            return NUMERIC_OVERFLOW;
        }

        const __m128 squared =
            _mm_mul_ps(deviation, deviation);

        if (_stdev_float_sse2_overflow(
                deviation,
                deviation,
                squared)) {

            return NUMERIC_OVERFLOW;
        }

        const __m128 next =
            _mm_add_ps(vsum, squared);

        if (_stdev_float_sse2_overflow(
                vsum,
                squared,
                next)) {

            return NUMERIC_OVERFLOW;
        }

        vsum = next;
    }

    float partial[4];

    _mm_storeu_ps(partial, vsum);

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
#endif /* CSALT_SIMD_SSE2_FLOAT_INL */

