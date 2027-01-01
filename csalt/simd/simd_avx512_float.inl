// ================================================================================
// ================================================================================
// - File:    simd_avx512_lsearch_uint16.inl
// - Purpose: AVX-512 implementation of simd_lsearch_uint16.
//            Searches for the first occurrence of value in an array of
//            uint16_t elements using AVX-512BW 512-bit integer comparisons.
//
//            AVX-512BW provides _mm512_cmpeq_epi16_mask which compares
//            32 uint16_t lanes simultaneously and writes the result
//            directly into a 32-bit k-register mask, eliminating the
//            movemask step required by AVX2.  _tzcnt_u32 on the mask
//            gives the element index of the first match directly without
//            the divide-by-2 needed for byte masks.
//
//            Requires: AVX-512F + AVX-512BW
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
#ifndef CSALT_SIMD_AVX512_FLOAT_INL
#define CSALT_SIMD_AVX512_FLOAT_INL

#include "c_error.h"

#include <immintrin.h>   /* AVX-512 */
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
 
    const size_t elems_per_reg = 16u;  /* 512 bits / 32 bits per float */
 
#if defined(__AVX512F__)
    if (len >= elems_per_reg) {
        __m512  target   = _mm512_set1_ps(value);
        __m512  tol      = _mm512_set1_ps(tolerance);
        __m512i sign_mask = _mm512_set1_epi32(0x7FFFFFFF);
 
        size_t i = 0u;
        for (; i + elems_per_reg <= len; i += elems_per_reg) {
            __m512  chunk   = _mm512_loadu_ps(data + i);
            __m512  diff    = _mm512_sub_ps(chunk, target);
            /* Absolute value: AND with sign mask to clear bit 31 */
            __m512  absdiff = _mm512_castsi512_ps(
                                  _mm512_and_epi32(
                                      _mm512_castps_si512(diff),
                                      sign_mask));
            /* k-register mask: bit N set if |data[i+N] - value| <= tol
             * _CMP_LE_OQ: ordered, quiet — NaN produces false */
            __mmask16 mask  = _mm512_cmp_ps_mask(absdiff, tol, _CMP_LE_OQ);
            if (mask != 0u) {
                return i + (size_t)_tzcnt_u32((uint32_t)mask);
            }
        }
 
        /* Handle remaining full AVX chunks (8 elements) */
        __m256 target256   = _mm256_set1_ps(value);
        __m256 tol256      = _mm256_set1_ps(tolerance);
        __m256 abs256      = _mm256_castsi256_ps(
                                 _mm256_set1_epi32(0x7FFFFFFF));
 
        for (; i + 8u <= len; i += 8u) {
            __m256 chunk   = _mm256_loadu_ps(data + i);
            __m256 diff    = _mm256_sub_ps(chunk, target256);
            __m256 absdiff = _mm256_and_ps(diff, abs256);
            __m256 cmp     = _mm256_cmp_ps(absdiff, tol256, _CMP_LE_OQ);
            int    mask    = _mm256_movemask_ps(cmp);
            if (mask != 0) {
                return i + (size_t)__builtin_ctz((unsigned)mask);
            }
        }
 
        /* Handle remaining full SSE2 chunks (4 elements) */
        __m128 target128   = _mm_set1_ps(value);
        __m128 tol128      = _mm_set1_ps(tolerance);
        __m128 abs128      = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
 
        for (; i + 4u <= len; i += 4u) {
            __m128 chunk   = _mm_loadu_ps(data + i);
            __m128 diff    = _mm_sub_ps(chunk, target128);
            __m128 absdiff = _mm_and_ps(diff, abs128);
            __m128 cmp     = _mm_cmple_ps(absdiff, tol128);
            int    mask    = _mm_movemask_ps(cmp);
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
 
#if defined(__AVX512F__)
    __m512  tol512    = _mm512_set1_ps(tolerance);
    __m512i sign512   = _mm512_set1_epi32(0x7FFFFFFF);
    __m256  tol256    = _mm256_set1_ps(tolerance);
    __m256  abs256    = _mm256_castsi256_ps(_mm256_set1_epi32(0x7FFFFFFF));
    __m128  tol128    = _mm_set1_ps(tolerance);
    __m128  abs128    = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
 
    size_t i = 0u;
    for (; i + 16u <= len; i += 16u) {
        __m512    va      = _mm512_loadu_ps(a + i);
        __m512    vb      = _mm512_loadu_ps(b + i);
        __m512    diff    = _mm512_sub_ps(va, vb);
        __m512    absdiff = _mm512_castsi512_ps(
                                _mm512_and_epi32(
                                    _mm512_castps_si512(diff), sign512));
        __mmask16 mask    = _mm512_cmp_ps_mask(absdiff, tol512, _CMP_LE_OQ);
        if (mask != (uint16_t)0xFFFF) return false;
    }
 
    for (; i + 8u <= len; i += 8u) {
        __m256 va      = _mm256_loadu_ps(a + i);
        __m256 vb      = _mm256_loadu_ps(b + i);
        __m256 diff    = _mm256_sub_ps(va, vb);
        __m256 absdiff = _mm256_and_ps(diff, abs256);
        __m256 cmp     = _mm256_cmp_ps(absdiff, tol256, _CMP_LE_OQ);
        if (_mm256_movemask_ps(cmp) != 0xFF) return false;
    }
 
    for (; i + 4u <= len; i += 4u) {
        __m128 va      = _mm_loadu_ps(a + i);
        __m128 vb      = _mm_loadu_ps(b + i);
        __m128 diff    = _mm_sub_ps(va, vb);
        __m128 absdiff = _mm_and_ps(diff, abs128);
        __m128 cmp     = _mm_cmple_ps(absdiff, tol128);
        if (_mm_movemask_ps(cmp) != 0xF) return false;
    }
 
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
 
    if (len >= 16u) {
        __m512    vmin    = _mm512_set1_ps(*out);
        __mmask16 nan_acc = 0u;
 
        for (; i + 16u <= len; i += 16u) {
            __m512 v = _mm512_loadu_ps(data + i);
            nan_acc |= _mm512_cmp_ps_mask(v, v, _CMP_UNORD_Q);
            vmin = _mm512_min_ps(vmin, v);
            if (nan_acc) { *out = NAN; return NO_ERROR; }
        }
 
        cur_min = _mm512_reduce_min_ps(vmin);
        if (isinf(cur_min) && cur_min < 0.0f) { *out = -INFINITY; return NO_ERROR; }
    }
 
    /* Handle 8-element AVX chunk */
    if (i + 8u <= len) {
        __m256 vmin    = _mm256_set1_ps(cur_min);
        __m256 v       = _mm256_loadu_ps(data + i);
        __m256 nan_chk = _mm256_cmp_ps(v, v, _CMP_UNORD_Q);
        if (_mm256_movemask_ps(nan_chk)) { *out = NAN; return NO_ERROR; }
        vmin = _mm256_min_ps(vmin, v);
        i += 8u;
 
        __m128 lo  = _mm256_castps256_ps128(vmin);
        __m128 hi  = _mm256_extractf128_ps(vmin, 1);
        __m128 v4  = _mm_min_ps(lo, hi);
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
 * @brief Computes a packed floating-point maximum across 512 bits.
 *
 * Ignores NaN values in the second operand and prefers positive
 * zero over negative zero.
 *
 * Requires AVX512F.
 */
static inline __m512 simd_max_ps_avx512(__m512 a, __m512 b) {
    __mmask16 ordered = _mm512_cmp_ps_mask(b, b, _CMP_ORD_Q);

    /* Replace NaN elements with the corresponding accumulator. */
    b = _mm512_mask_mov_ps(a, ordered, b);

    __m512 ab = _mm512_max_ps(a, b);
    __m512 ba = _mm512_max_ps(b, a);

    /* Use integer bitwise AND to avoid requiring AVX512DQ. */
    return _mm512_castsi512_ps(
        _mm512_and_si512(
            _mm512_castps_si512(ab),
            _mm512_castps_si512(ba)));
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_float(const float* data,
                                          size_t len,
                                          float* out) {
    size_t i = 0u;
    float max_val = *out;

    if (max_val == INFINITY) return NO_ERROR;

    const __m512 min_vec = _mm512_set1_ps(-INFINITY);
    __m512 vmax = min_vec;

    /* Process 16 elements per iteration. */
    for (; len - i >= 16u; i += 16u) {
        __m512 v = _mm512_loadu_ps(data + i);

        vmax = simd_max_ps_avx512(vmax, v);
    }

    /* Process remaining elements using a masked load. */
    size_t remaining = len - i;

    if (remaining > 0u) {
        __mmask16 mask = (__mmask16)(
            (UINT32_C(1) << remaining) - UINT32_C(1));

        /* Inactive lanes must contain negative infinity. */
        __m512 v = _mm512_mask_loadu_ps(
            min_vec,
            mask,
            data + i);

        vmax = simd_max_ps_avx512(vmax, v);
    }

    /* Identify positive-zero lanes before horizontal reduction. */
    __mmask16 positive_zero = _mm512_cmpeq_epi32_mask(
        _mm512_castps_si512(vmax),
        _mm512_setzero_si512());

    /* Horizontal maximum reduction. */
    float vec_max = _mm512_reduce_max_ps(vmax);

    /* Resolve signed-zero ties independently of reduction order. */
    if (vec_max == 0.0f && positive_zero != 0u) {
        vec_max = 0.0f;
    }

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

static inline bool _sum_float_overflow_avx512(
    __m512 a,
    __m512 b,
    __m512 result
) {
    const __m512i abs_mask = _mm512_set1_epi32(
        INT32_MAX
    );

    const __m512 max_finite = _mm512_set1_ps(FLT_MAX);
    const __m512 infinity   = _mm512_set1_ps(INFINITY);

    /*
     * Remove the sign bits using AVX512F
     * integer bitwise operations.
     */
    const __m512 abs_a = _mm512_castsi512_ps(
        _mm512_and_si512(
            _mm512_castps_si512(a),
            abs_mask
        )
    );

    const __m512 abs_b = _mm512_castsi512_ps(
        _mm512_and_si512(
            _mm512_castps_si512(b),
            abs_mask
        )
    );

    const __m512 abs_result = _mm512_castsi512_ps(
        _mm512_and_si512(
            _mm512_castps_si512(result),
            abs_mask
        )
    );

    /*
     * Generate masks identifying finite operands.
     */
    const __mmask16 finite_a = _mm512_cmp_ps_mask(
        abs_a,
        max_finite,
        _CMP_LE_OQ
    );

    const __mmask16 finite_b = _mm512_cmp_ps_mask(
        abs_b,
        max_finite,
        _CMP_LE_OQ
    );

    /*
     * Generate a mask identifying infinite results.
     */
    const __mmask16 infinite_result = _mm512_cmp_ps_mask(
        abs_result,
        infinity,
        _CMP_EQ_OQ
    );

    const __mmask16 overflow = (__mmask16)(
        finite_a & finite_b & infinite_result
    );

    return overflow != (__mmask16)0;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_float(
    const float* data,
    size_t len,
    float* value
) {
    const size_t lanes = 16u;

    __m512 acc = _mm512_setzero_ps();

    size_t i = 0u;

    for (; len - i >= lanes; i += lanes) {
        const __m512 v = _mm512_loadu_ps(data + i);

        const __m512 next = _mm512_add_ps(acc, v);

        if (_sum_float_overflow_avx512(acc, v, next)) {
            return NUMERIC_OVERFLOW;
        }

        acc = next;
    }

    /*
     * Perform a checked horizontal reduction
     * instead of using _mm512_reduce_add_ps().
     */
    float partial[16];

    _mm512_storeu_ps(partial, acc);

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

static inline bool _stdev_float_avx512_overflow(
    __m512 a,
    __m512 b,
    __m512 result
) {
    const __m512i magnitude =
        _mm512_set1_epi32(0x7FFFFFFF);

    const __m512 inf =
        _mm512_set1_ps(INFINITY);

    const __m512 abs_a = _mm512_castsi512_ps(
        _mm512_and_si512(
            _mm512_castps_si512(a),
            magnitude
        )
    );

    const __m512 abs_b = _mm512_castsi512_ps(
        _mm512_and_si512(
            _mm512_castps_si512(b),
            magnitude
        )
    );

    const __m512 abs_result = _mm512_castsi512_ps(
        _mm512_and_si512(
            _mm512_castps_si512(result),
            magnitude
        )
    );

    const __mmask16 finite_a =
        _mm512_cmp_ps_mask(abs_a, inf, _CMP_LT_OQ);

    const __mmask16 finite_b =
        _mm512_cmp_ps_mask(abs_b, inf, _CMP_LT_OQ);

    const __mmask16 infinite_result =
        _mm512_cmp_ps_mask(
            abs_result,
            inf,
            _CMP_EQ_OQ
        );

    const __mmask16 overflow = (__mmask16)(
        finite_a &
        finite_b &
        infinite_result
    );

    return overflow != 0u;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_squared_dev_float(
    const float* data,
    size_t len,
    float mean,
    float* value
) {
    const size_t lanes = 16u;
    size_t i = 0u;

    const __m512 vmean = _mm512_set1_ps(mean);

    __m512 vsum = _mm512_setzero_ps();

    for (; (len - i) >= lanes; i += lanes) {
        const __m512 elements =
            _mm512_loadu_ps(data + i);

        const __m512 deviation =
            _mm512_sub_ps(elements, vmean);

        if (_stdev_float_avx512_overflow(
                elements,
                vmean,
                deviation)) {

            return NUMERIC_OVERFLOW;
        }

        const __m512 squared =
            _mm512_mul_ps(deviation, deviation);

        if (_stdev_float_avx512_overflow(
                deviation,
                deviation,
                squared)) {

            return NUMERIC_OVERFLOW;
        }

        const __m512 next =
            _mm512_add_ps(vsum, squared);

        if (_stdev_float_avx512_overflow(
                vsum,
                squared,
                next)) {

            return NUMERIC_OVERFLOW;
        }

        vsum = next;
    }

    float partial[16];

    _mm512_storeu_ps(partial, vsum);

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
#endif /* CSALT_SIMD_AVX512_FLOAT_INL */

