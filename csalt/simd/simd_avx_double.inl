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
#ifndef CSALT_SIMD_AVX_DOUBLE_INL
#define CSALT_SIMD_AVX_DOUBLE_INL

#include <immintrin.h>   /* AVX */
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
 
    const size_t elems_per_reg = 4u;   /* 256 bits / 64 bits per double */
 
#if defined(__AVX__)
    if (len >= elems_per_reg) {
        __m256d target   = _mm256_set1_pd(value);
        __m256d tol      = _mm256_set1_pd(tolerance);
        __m256d abs_mask = _mm256_castsi256_pd(
                               _mm256_set_epi32(
                                   0x7FFFFFFF, 0xFFFFFFFF,
                                   0x7FFFFFFF, 0xFFFFFFFF,
                                   0x7FFFFFFF, 0xFFFFFFFF,
                                   0x7FFFFFFF, 0xFFFFFFFF));
 
        size_t i = 0u;
        for (; i + elems_per_reg <= len; i += elems_per_reg) {
            __m256d chunk   = _mm256_loadu_pd(data + i);
            __m256d diff    = _mm256_sub_pd(chunk, target);
            __m256d absdiff = _mm256_and_pd(diff, abs_mask);
            /* _CMP_LE_OQ: ordered quiet — NaN produces false */
            __m256d cmp     = _mm256_cmp_pd(absdiff, tol, _CMP_LE_OQ);
            int     mask    = _mm256_movemask_pd(cmp);
            if (mask != 0) {
                _mm256_zeroupper();
                return i + (size_t)__builtin_ctz((unsigned)mask);
            }
        }
 
        /* Handle remaining full SSE2 chunks (2 elements) */
        __m128d target128   = _mm_set1_pd(value);
        __m128d tol128      = _mm_set1_pd(tolerance);
        __m128d abs_mask128 = _mm_castsi128_pd(
                                  _mm_set_epi32(0x7FFFFFFF, 0xFFFFFFFF,
                                                0x7FFFFFFF, 0xFFFFFFFF));
        for (; i + 2u <= len; i += 2u) {
            __m128d chunk   = _mm_loadu_pd(data + i);
            __m128d diff    = _mm_sub_pd(chunk, target128);
            __m128d absdiff = _mm_and_pd(diff, abs_mask128);
            __m128d cmp     = _mm_cmple_pd(absdiff, tol128);
            int     mask    = _mm_movemask_pd(cmp);
            if (mask != 0) {
                _mm256_zeroupper();
                return i + (size_t)__builtin_ctz((unsigned)mask);
            }
        }
 
        _mm256_zeroupper();
 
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
}
// -------------------------------------------------------------------------------- 

static bool simd_doubles_equal(const double* a,
                                const double* b,
                                size_t        len,
                                double        tolerance) {
    if (a == NULL || b == NULL) return false;
    if (len == 0u)              return true;
    if (a == b)                 return true;
 
#if defined(__AVX__)
    __m256d tol256   = _mm256_set1_pd(tolerance);
    __m256d abs256   = _mm256_castsi256_pd(
                           _mm256_set_epi32(
                               0x7FFFFFFF, 0xFFFFFFFF,
                               0x7FFFFFFF, 0xFFFFFFFF,
                               0x7FFFFFFF, 0xFFFFFFFF,
                               0x7FFFFFFF, 0xFFFFFFFF));
    __m128d tol128   = _mm_set1_pd(tolerance);
    __m128d abs128   = _mm_castsi128_pd(
                           _mm_set_epi32(0x7FFFFFFF, 0xFFFFFFFF,
                                         0x7FFFFFFF, 0xFFFFFFFF));
 
    size_t i = 0u;
    for (; i + 4u <= len; i += 4u) {
        __m256d va      = _mm256_loadu_pd(a + i);
        __m256d vb      = _mm256_loadu_pd(b + i);
        __m256d diff    = _mm256_sub_pd(va, vb);
        __m256d absdiff = _mm256_and_pd(diff, abs256);
        __m256d cmp     = _mm256_cmp_pd(absdiff, tol256, _CMP_LE_OQ);
        if (_mm256_movemask_pd(cmp) != 0xF) {
            _mm256_zeroupper();
            return false;
        }
    }
 
    for (; i + 2u <= len; i += 2u) {
        __m128d va      = _mm_loadu_pd(a + i);
        __m128d vb      = _mm_loadu_pd(b + i);
        __m128d diff    = _mm_sub_pd(va, vb);
        __m128d absdiff = _mm_and_pd(diff, abs128);
        __m128d cmp     = _mm_cmple_pd(absdiff, tol128);
        if (_mm_movemask_pd(cmp) != 0x3) {
            _mm256_zeroupper();
            return false;
        }
    }
 
    _mm256_zeroupper();
 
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
 
    if (len >= 4u) {
        __m256d vmin    = _mm256_set1_pd(*out);
        __m256d has_nan = _mm256_setzero_pd();
 
        for (; i + 4u <= len; i += 4u) {
            __m256d v = _mm256_loadu_pd(data + i);
            has_nan = _mm256_or_pd(has_nan,
                                   _mm256_cmp_pd(v, v, _CMP_UNORD_Q));
            vmin = _mm256_min_pd(vmin, v);
            if (_mm256_movemask_pd(has_nan)) { *out = NAN; return NO_ERROR; }
        }
 
        /* Fold 256 → 128 */
        __m128d lo = _mm256_castpd256_pd128(vmin);
        __m128d hi = _mm256_extractf128_pd(vmin, 1);
        __m128d v2 = _mm_min_pd(lo, hi);
 
        /* Horizontal reduction: 2 → 1 */
        __m128d upper = _mm_unpackhi_pd(v2, v2);
        v2 = _mm_min_pd(v2, upper);
        _mm_store_sd(&cur_min, v2);
 
        if (isinf(cur_min) && cur_min < 0.0) { *out = -INFINITY; return NO_ERROR; }
    }
 
    /* Handle 2-element SSE chunk */
    if (i + 2u <= len) {
        __m128d vmin    = _mm_set1_pd(cur_min);
        __m128d v       = _mm_loadu_pd(data + i);
        __m128d nan_chk = _mm_cmpunord_pd(v, v);
        if (_mm_movemask_pd(nan_chk)) { *out = NAN; return NO_ERROR; }
        vmin = _mm_min_pd(vmin, v);
        i += 2u;
 
        __m128d upper = _mm_unpackhi_pd(vmin, vmin);
        vmin = _mm_min_pd(vmin, upper);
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
 * @brief Computes a packed double-precision maximum across 256 bits.
 *
 * Ignores NaN values in the second operand and prefers positive
 * zero over negative zero.
 */
static inline __m256d simd_max_pd_avx(__m256d a, __m256d b) {
    __m256d ordered = _mm256_cmp_pd(b, b, _CMP_ORD_Q);

    /* Replace NaN elements with the corresponding accumulator. */
    b = _mm256_blendv_pd(a, b, ordered);

    __m256d ab = _mm256_max_pd(a, b);
    __m256d ba = _mm256_max_pd(b, a);

    return _mm256_and_pd(ab, ba);
}

// --------------------------------------------------------------------------------

/**
 * @brief Computes a packed double-precision maximum across 128 bits.
 */
static inline __m128d simd_max_pd_avx_128(__m128d a, __m128d b) {
    __m128d ordered = _mm_cmp_pd(b, b, _CMP_ORD_Q);

    b = _mm_blendv_pd(a, b, ordered);

    __m128d ab = _mm_max_pd(a, b);
    __m128d ba = _mm_max_pd(b, a);

    return _mm_and_pd(ab, ba);
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_double(const double* data,
                                           size_t len,
                                           double* out) {
    size_t i = 0u;
    double max_val = *out;

    if (max_val == INFINITY) return NO_ERROR;

    __m256d vmax = _mm256_set1_pd(-INFINITY);

    /* Process 4 elements per iteration. */
    for (; len - i >= 4u; i += 4u) {
        __m256d v = _mm256_loadu_pd(data + i);

        vmax = simd_max_pd_avx(vmax, v);
    }

    /* Fold the 256-bit accumulator into 128 bits. */
    __m128d lo = _mm256_castpd256_pd128(vmax);
    __m128d hi = _mm256_extractf128_pd(vmax, 1);

    __m128d max128 = simd_max_pd_avx_128(lo, hi);

    /* Process one additional 128-bit vector if available. */
    if (len - i >= 2u) {
        __m128d v = _mm_loadu_pd(data + i);

        max128 = simd_max_pd_avx_128(max128, v);
        i += 2u;
    }

    /* Horizontal maximum reduction. */
    max128 = simd_max_pd_avx_128(
        max128,
        _mm_shuffle_pd(max128, max128, 0x1));

    double vec_max = _mm_cvtsd_f64(max128);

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

static inline bool _sum_double_overflow_avx(
    __m256d a,
    __m256d b,
    __m256d result
) {
    const __m256d sign_mask = _mm256_set1_pd(-0.0);

    const __m256d max_finite = _mm256_set1_pd(DBL_MAX);
    const __m256d infinity   = _mm256_set1_pd(INFINITY);

    /*
     * Remove the sign bits.
     */
    const __m256d abs_a = _mm256_andnot_pd(
        sign_mask,
        a
    );

    const __m256d abs_b = _mm256_andnot_pd(
        sign_mask,
        b
    );

    const __m256d abs_result = _mm256_andnot_pd(
        sign_mask,
        result
    );

    /*
     * Ordered, quiet comparisons identify
     * finite operands.
     */
    const __m256d finite_a = _mm256_cmp_pd(
        abs_a,
        max_finite,
        _CMP_LE_OQ
    );

    const __m256d finite_b = _mm256_cmp_pd(
        abs_b,
        max_finite,
        _CMP_LE_OQ
    );

    /*
     * Identify infinite results.
     */
    const __m256d infinite_result = _mm256_cmp_pd(
        abs_result,
        infinity,
        _CMP_EQ_OQ
    );

    /*
     * Combine the comparison masks.
     */
    const __m256d overflow = _mm256_and_pd(
        _mm256_and_pd(finite_a, finite_b),
        infinite_result
    );

    return _mm256_movemask_pd(overflow) != 0;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_double(
    const double* data,
    size_t len,
    double* value
) {
    const size_t lanes = 4u;

    __m256d acc = _mm256_setzero_pd();

    size_t i = 0u;

    for (; len - i >= lanes; i += lanes) {
        const __m256d v = _mm256_loadu_pd(data + i);

        const __m256d next = _mm256_add_pd(acc, v);

        if (_sum_double_overflow_avx(acc, v, next)) {
            return NUMERIC_OVERFLOW;
        }

        acc = next;
    }

    /*
     * Store accumulator lanes for checked
     * horizontal reduction.
     */
    double partial[4];

    _mm256_storeu_pd(partial, acc);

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

static inline bool _stdev_double_avx_overflow(
    __m256d a,
    __m256d b,
    __m256d result
) {
    const __m256d sign = _mm256_set1_pd(-0.0);
    const __m256d infinity = _mm256_set1_pd(INFINITY);

    const __m256d abs_a =
        _mm256_andnot_pd(sign, a);

    const __m256d abs_b =
        _mm256_andnot_pd(sign, b);

    const __m256d abs_result =
        _mm256_andnot_pd(sign, result);

    const __m256d finite_a =
        _mm256_cmp_pd(
            abs_a,
            infinity,
            _CMP_LT_OQ
        );

    const __m256d finite_b =
        _mm256_cmp_pd(
            abs_b,
            infinity,
            _CMP_LT_OQ
        );

    const __m256d infinite_result =
        _mm256_cmp_pd(
            abs_result,
            infinity,
            _CMP_EQ_OQ
        );

    const __m256d overflow = _mm256_and_pd(
        _mm256_and_pd(finite_a, finite_b),
        infinite_result
    );

    return _mm256_movemask_pd(overflow) != 0;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_squared_dev_double(
    const double* data,
    size_t len,
    double mean,
    double* value
) {
    const size_t lanes = 4u;

    size_t i = 0u;

    const __m256d vmean =
        _mm256_set1_pd(mean);

    __m256d vsum =
        _mm256_setzero_pd();

    for (; (len - i) >= lanes; i += lanes) {
        const __m256d elements =
            _mm256_loadu_pd(data + i);

        const __m256d deviation =
            _mm256_sub_pd(elements, vmean);

        if (_stdev_double_avx_overflow(
                elements,
                vmean,
                deviation)) {
            return NUMERIC_OVERFLOW;
        }

        const __m256d squared =
            _mm256_mul_pd(deviation, deviation);

        if (_stdev_double_avx_overflow(
                deviation,
                deviation,
                squared)) {
            return NUMERIC_OVERFLOW;
        }

        const __m256d next =
            _mm256_add_pd(vsum, squared);

        if (_stdev_double_avx_overflow(
                vsum,
                squared,
                next)) {
            return NUMERIC_OVERFLOW;
        }

        vsum = next;
    }

    double partial[4];

    _mm256_storeu_pd(partial, vsum);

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
#endif /* CSALT_SIMD_AVX_DOUBLE_INL */

