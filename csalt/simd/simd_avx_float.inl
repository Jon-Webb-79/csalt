// ================================================================================
// ================================================================================
// - File:    simd_avx_lsearch_uint16.inl
// - Purpose: AVX (non-AVX2) implementation of simd_lsearch_uint16.
//            Searches for the first occurrence of value in an array of
//            uint16_t elements.
//
//            Plain AVX provides 256-bit floating-point registers but
//            256-bit integer operations are not available until AVX2.
//            This implementation therefore uses two 128-bit SSE2 passes
//            per 256-byte-wide loop iteration, processing 16 uint16_t
//            elements per iteration (2 x 8) via the lower 128-bit lanes
//            of the AVX registers.  This avoids the AVX-SSE transition
//            penalty while still amortising the loop overhead over more
//            elements than the pure SSE2 version.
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
#ifndef CSALT_SIMD_AVX_FLOAT_INL
#define CSALT_SIMD_AVX_FLOAT_INL

#include "c_error.h"

#include <immintrin.h>   /* AVX */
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
 
    const size_t elems_per_reg = 8u;   /* 256 bits / 32 bits per float */
 
#if defined(__AVX__)
    if (len >= elems_per_reg) {
        __m256 target   = _mm256_set1_ps(value);
        __m256 tol      = _mm256_set1_ps(tolerance);
        __m256 abs_mask = _mm256_castsi256_ps(
                              _mm256_set1_epi32(0x7FFFFFFF));
 
        size_t i = 0u;
        for (; i + elems_per_reg <= len; i += elems_per_reg) {
            __m256 chunk   = _mm256_loadu_ps(data + i);
            __m256 diff    = _mm256_sub_ps(chunk, target);
            __m256 absdiff = _mm256_and_ps(diff, abs_mask);
            /* _CMP_LE_OQ: ordered less-than-or-equal, quiet (no exception
             * on NaN) — NaN inputs produce false, never a spurious match */
            __m256 cmp     = _mm256_cmp_ps(absdiff, tol, _CMP_LE_OQ);
            int    mask    = _mm256_movemask_ps(cmp);
            if (mask != 0) {
                _mm256_zeroupper();
                return i + (size_t)__builtin_ctz((unsigned)mask);
            }
        }
 
        /* Handle remaining full SSE2 chunks (4 elements) */
        __m128 target128   = _mm_set1_ps(value);
        __m128 tol128      = _mm_set1_ps(tolerance);
        __m128 abs_mask128 = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
 
        for (; i + 4u <= len; i += 4u) {
            __m128 chunk   = _mm_loadu_ps(data + i);
            __m128 diff    = _mm_sub_ps(chunk, target128);
            __m128 absdiff = _mm_and_ps(diff, abs_mask128);
            __m128 cmp     = _mm_cmple_ps(absdiff, tol128);
            int    mask    = _mm_movemask_ps(cmp);
            if (mask != 0) {
                _mm256_zeroupper();
                return i + (size_t)__builtin_ctz((unsigned)mask);
            }
        }
 
        _mm256_zeroupper();
 
        /* Scalar remainder */
        for (; i < len; i++) {
            float diff = data[i] - value;
            if (diff < 0.0f) diff = -diff;
            if (diff <= tolerance) return i;
        }
        return SIZE_MAX;
    }
#endif
 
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
 
#if defined(__AVX__)
    __m256 tol256    = _mm256_set1_ps(tolerance);
    __m256 abs256    = _mm256_castsi256_ps(_mm256_set1_epi32(0x7FFFFFFF));
    __m128 tol128    = _mm_set1_ps(tolerance);
    __m128 abs128    = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
 
    size_t i = 0u;
    for (; i + 8u <= len; i += 8u) {
        __m256 va      = _mm256_loadu_ps(a + i);
        __m256 vb      = _mm256_loadu_ps(b + i);
        __m256 diff    = _mm256_sub_ps(va, vb);
        __m256 absdiff = _mm256_and_ps(diff, abs256);
        __m256 cmp     = _mm256_cmp_ps(absdiff, tol256, _CMP_LE_OQ);
        if (_mm256_movemask_ps(cmp) != 0xFF) {
            _mm256_zeroupper();
            return false;
        }
    }
 
    for (; i + 4u <= len; i += 4u) {
        __m128 va      = _mm_loadu_ps(a + i);
        __m128 vb      = _mm_loadu_ps(b + i);
        __m128 diff    = _mm_sub_ps(va, vb);
        __m128 absdiff = _mm_and_ps(diff, abs128);
        __m128 cmp     = _mm_cmple_ps(absdiff, tol128);
        if (_mm_movemask_ps(cmp) != 0xF) {
            _mm256_zeroupper();
            return false;
        }
    }
 
    _mm256_zeroupper();
 
    for (; i < len; i++) {
        float diff = a[i] - b[i];
        if (diff != diff)     return false;
        if (diff < 0.0f)      diff = -diff;
        if (diff > tolerance) return false;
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
    float  cur_min = *out;
    size_t i       = 0u;
 
    if (len >= 8u) {
        __m256 vmin    = _mm256_set1_ps(*out);
        __m256 has_nan = _mm256_setzero_ps();
 
        for (; i + 8u <= len; i += 8u) {
            __m256 v = _mm256_loadu_ps(data + i);
            has_nan = _mm256_or_ps(has_nan,
                                   _mm256_cmp_ps(v, v, _CMP_UNORD_Q));
            vmin = _mm256_min_ps(vmin, v);
            if (_mm256_movemask_ps(has_nan)) { *out = NAN; return NO_ERROR; }
        }
 
        /* Fold 256 → 128 */
        __m128 lo  = _mm256_castps256_ps128(vmin);
        __m128 hi  = _mm256_extractf128_ps(vmin, 1);
        __m128 v4  = _mm_min_ps(lo, hi);
 
        /* Horizontal reduction: 4 → 2 → 1 */
        __m128 shuf = _mm_movehl_ps(v4, v4);
        v4 = _mm_min_ps(v4, shuf);
        shuf = _mm_shuffle_ps(v4, v4, _MM_SHUFFLE(1,1,1,1));
        v4 = _mm_min_ps(v4, shuf);
        _mm_store_ss(&cur_min, v4);
 
        if (isinf(cur_min) && cur_min < 0.0f) { *out = -INFINITY; return NO_ERROR; }
    }
 
    /* Handle 4-element SSE chunk */
    if (i + 4u <= len) {
        __m128 vmin    = _mm_set1_ps(cur_min);
        __m128 v       = _mm_loadu_ps(data + i);
        __m128 nan_chk = _mm_cmpunord_ps(v, v);
        if (_mm_movemask_ps(nan_chk)) { *out = NAN; return NO_ERROR; }
        vmin = _mm_min_ps(vmin, v);
        i += 4u;
 
        __m128 shuf = _mm_movehl_ps(vmin, vmin);
        vmin = _mm_min_ps(vmin, shuf);
        shuf = _mm_shuffle_ps(vmin, vmin, _MM_SHUFFLE(1,1,1,1));
        vmin = _mm_min_ps(vmin, shuf);
        _mm_store_ss(&cur_min, vmin);
 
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
 * @brief Computes a packed floating-point maximum across 256 bits.
 *
 * Ignores NaN values in the second operand and prefers positive
 * zero over negative zero.
 */
static inline __m256 simd_max_ps_avx(__m256 a, __m256 b) {
    __m256 ordered = _mm256_cmp_ps(b, b, _CMP_ORD_Q);

    b = _mm256_blendv_ps(a, b, ordered);

    __m256 ab = _mm256_max_ps(a, b);
    __m256 ba = _mm256_max_ps(b, a);

    return _mm256_and_ps(ab, ba);
}

// --------------------------------------------------------------------------------

/**
 * @brief Computes a packed floating-point maximum across 128 bits.
 */
static inline __m128 simd_max_ps_avx_128(__m128 a, __m128 b) {
    __m128 ordered = _mm_cmp_ps(b, b, _CMP_ORD_Q);

    b = _mm_blendv_ps(a, b, ordered);

    __m128 ab = _mm_max_ps(a, b);
    __m128 ba = _mm_max_ps(b, a);

    return _mm_and_ps(ab, ba);
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_float(const float* data,
                                          size_t len,
                                          float* out) {
    size_t i = 0u;
    float max_val = *out;

    if (max_val == INFINITY) return NO_ERROR;

    __m256 vmax = _mm256_set1_ps(-INFINITY);

    /* Process 8 elements per iteration. */
    for (; len - i >= 8u; i += 8u) {
        __m256 v = _mm256_loadu_ps(data + i);

        vmax = simd_max_ps_avx(vmax, v);
    }

    /* Fold the 256-bit accumulator into 128 bits. */
    __m128 lo = _mm256_castps256_ps128(vmax);
    __m128 hi = _mm256_extractf128_ps(vmax, 1);

    __m128 max128 = simd_max_ps_avx_128(lo, hi);

    /* Process one additional 128-bit vector if available. */
    if (len - i >= 4u) {
        __m128 v = _mm_loadu_ps(data + i);

        max128 = simd_max_ps_avx_128(max128, v);
        i += 4u;
    }

    /* Horizontal maximum reduction. */
    max128 = simd_max_ps_avx_128(
        max128,
        _mm_shuffle_ps(max128, max128, _MM_SHUFFLE(1, 0, 3, 2)));

    max128 = simd_max_ps_avx_128(
        max128,
        _mm_shuffle_ps(max128, max128, _MM_SHUFFLE(2, 3, 0, 1)));

    float vec_max = _mm_cvtss_f32(max128);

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

static inline bool _sum_float_overflow_avx(
    __m256 a,
    __m256 b,
    __m256 result
) {
    /*
     * Negative zero contains only the floating-point
     * sign bit under IEEE 754 representation.
     */
    const __m256 sign_mask = _mm256_set1_ps(-0.0f);

    const __m256 max_finite = _mm256_set1_ps(FLT_MAX);
    const __m256 infinity   = _mm256_set1_ps(INFINITY);

    /*
     * Clear the sign bits.
     */
    const __m256 abs_a = _mm256_andnot_ps(
        sign_mask,
        a
    );

    const __m256 abs_b = _mm256_andnot_ps(
        sign_mask,
        b
    );

    const __m256 abs_result = _mm256_andnot_ps(
        sign_mask,
        result
    );

    /*
     * Ordered, quiet comparisons identify
     * finite operands.
     */
    const __m256 finite_a = _mm256_cmp_ps(
        abs_a,
        max_finite,
        _CMP_LE_OQ
    );

    const __m256 finite_b = _mm256_cmp_ps(
        abs_b,
        max_finite,
        _CMP_LE_OQ
    );

    /*
     * Identify infinite results.
     */
    const __m256 infinite_result = _mm256_cmp_ps(
        abs_result,
        infinity,
        _CMP_EQ_OQ
    );

    const __m256 overflow = _mm256_and_ps(
        _mm256_and_ps(finite_a, finite_b),
        infinite_result
    );

    return _mm256_movemask_ps(overflow) != 0;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_float(
    const float* data,
    size_t len,
    float* value
) {
    const size_t lanes = 8u;

    __m256 acc = _mm256_setzero_ps();

    size_t i = 0u;

    for (; len - i >= lanes; i += lanes) {
        const __m256 v = _mm256_loadu_ps(data + i);

        const __m256 next = _mm256_add_ps(acc, v);

        if (_sum_float_overflow_avx(acc, v, next)) {
            return NUMERIC_OVERFLOW;
        }

        acc = next;
    }

    /*
     * Store accumulator lanes for checked
     * horizontal reduction.
     */
    float partial[8];

    _mm256_storeu_ps(partial, acc);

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

static inline bool _stdev_float_avx_overflow(
    __m256 a,
    __m256 b,
    __m256 result
) {
    const __m256 sign = _mm256_set1_ps(-0.0f);
    const __m256 inf = _mm256_set1_ps(INFINITY);

    const __m256 abs_a =
        _mm256_andnot_ps(sign, a);

    const __m256 abs_b =
        _mm256_andnot_ps(sign, b);

    const __m256 abs_result =
        _mm256_andnot_ps(sign, result);

    const __m256 finite_a =
        _mm256_cmp_ps(abs_a, inf, _CMP_LT_OQ);

    const __m256 finite_b =
        _mm256_cmp_ps(abs_b, inf, _CMP_LT_OQ);

    const __m256 infinite_result =
        _mm256_cmp_ps(abs_result, inf, _CMP_EQ_OQ);

    const __m256 finite_inputs =
        _mm256_and_ps(finite_a, finite_b);

    const __m256 overflow =
        _mm256_and_ps(finite_inputs, infinite_result);

    return _mm256_movemask_ps(overflow) != 0;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_squared_dev_float(
    const float* data,
    size_t len,
    float mean,
    float* value
) {
    const size_t lanes = 8u;
    size_t i = 0u;

    const __m256 vmean = _mm256_set1_ps(mean);

    __m256 vsum = _mm256_setzero_ps();

    for (; (len - i) >= lanes; i += lanes) {
        const __m256 elements =
            _mm256_loadu_ps(data + i);

        const __m256 deviation =
            _mm256_sub_ps(elements, vmean);

        if (_stdev_float_avx_overflow(
                elements,
                vmean,
                deviation)) {

            return NUMERIC_OVERFLOW;
        }

        const __m256 squared =
            _mm256_mul_ps(deviation, deviation);

        if (_stdev_float_avx_overflow(
                deviation,
                deviation,
                squared)) {

            return NUMERIC_OVERFLOW;
        }

        const __m256 next =
            _mm256_add_ps(vsum, squared);

        if (_stdev_float_avx_overflow(
                vsum,
                squared,
                next)) {

            return NUMERIC_OVERFLOW;
        }

        vsum = next;
    }

    float partial[8];

    _mm256_storeu_ps(partial, vsum);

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
#endif /* CSALT_SIMD_AVX_FLOAT_INL */

