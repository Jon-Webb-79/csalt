// ================================================================================
// ================================================================================
// - File:    c_float.c
// - Purpose: Describe the file purpose here
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    March 06, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================
// Include modules here
//
#include "c_float.h"
#include "c_dtypes.h"

#include <float.h>
#include <math.h>

#if defined(__AVX512BW__)
#  include "simd_avx512_float.inl"
#elif defined(__AVX2__)
#  include "simd_avx2_float.inl"
#elif defined(__AVX__)
#  include "simd_avx_float.inl"
#elif defined(__SSE4_1__)
#  include "simd_sse41_float.inl"
#elif defined(__SSSE3__)
#  include "simd_sse3_float.inl"
#elif defined(__SSE2__)
#  include "simd_sse2_float.inl"
#elif defined(__ARM_FEATURE_SVE2)
#  include "simd_sve2_float.inl"
#elif defined(__ARM_FEATURE_SVE)
#  include "simd_sve_float.inl"
#elif defined(__ARM_NEON)
#  include "simd_neon_float.inl"
#else
#  include "simd_scalar_float.inl"
#endif
// ================================================================================ 
// ================================================================================ 

float_tensor_expect_t init_float_tensor(uint8_t            ndim,
                                        const size_t*      shape,
                                        allocator_vtable_t alloc_v) {
    /* Allocate the underlying tensor */
    tensor_expect_t r = init_tensor(ndim, shape, FLOAT_TYPE, alloc_v);
    if (!r.has_value)
        return (float_tensor_expect_t){ .has_value = false,
                                        .u.error   = r.u.error };

    /* Allocate the thin wrapper struct */
    void_ptr_expect_t wr = alloc_v.allocate(alloc_v.ctx,
                                             sizeof(float_tensor_t),
                                             true);
    if (!wr.has_value) {
        return_tensor(r.u.value);
        return (float_tensor_expect_t){ .has_value = false,
                                        .u.error   = BAD_ALLOC };
    }

    float_tensor_t* a = (float_tensor_t*)wr.u.value;
    a->base = r.u.value;

    return (float_tensor_expect_t){ .has_value = true, .u.value = a };
}
// -------------------------------------------------------------------------------- 

float_tensor_expect_t init_float_array(size_t             capacity,
                                       bool               growth,
                                       allocator_vtable_t alloc_v) {
    /* Allocate the underlying tensor */
    tensor_expect_t r = init_tensor_array(capacity, FLOAT_TYPE, growth, alloc_v);
    if (!r.has_value)
        return (float_tensor_expect_t){ .has_value = false,
                                        .u.error   = r.u.error };

    /* Allocate the thin wrapper struct */
    void_ptr_expect_t wr = alloc_v.allocate(alloc_v.ctx,
                                             sizeof(float_tensor_t),
                                             true);
    if (!wr.has_value) {
        return_tensor(r.u.value);
        return (float_tensor_expect_t){ .has_value = false,
                                        .u.error   = BAD_ALLOC };
    }

    float_tensor_t* a = (float_tensor_t*)wr.u.value;
    a->base = r.u.value;

    return (float_tensor_expect_t){ .has_value = true, .u.value = a };
}
// -------------------------------------------------------------------------------- 

void return_float_tensor(float_tensor_t* a) {
    if (a == NULL) return;

    /* Cache the allocator before return_tensor invalidates the tensor */
    allocator_vtable_t av = a->base->alloc_v;
    return_tensor(a->base);
    av.return_element(av.ctx, a);
}
// -------------------------------------------------------------------------------- 

float_tensor_expect_t copy_float_tensor(const float_tensor_t* src,
                                        allocator_vtable_t*   alloc_v) {
    if (src == NULL)
        return (float_tensor_expect_t){ .has_value = false,
                                        .u.error   = NULL_POINTER };

    /* Deep copy the underlying tensor — NULL alloc_v inherits src's allocator */
    tensor_expect_t r = copy_tensor(src->base, alloc_v);
    if (!r.has_value)
        return (float_tensor_expect_t){ .has_value = false,
                                        .u.error   = r.u.error };

    /* Read the allocator actually used from the copied tensor so the wrapper
     * struct lands on the same allocator regardless of whether alloc_v
     * was NULL or not. */
    allocator_vtable_t av = r.u.value->alloc_v;

    /* Allocate the thin wrapper struct */
    void_ptr_expect_t wr = av.allocate(av.ctx, sizeof(float_tensor_t), true);
    if (!wr.has_value) {
        return_tensor(r.u.value);
        return (float_tensor_expect_t){ .has_value = false,
                                        .u.error   = BAD_ALLOC };
    }

    float_tensor_t* a = (float_tensor_t*)wr.u.value;
    a->base = r.u.value;

    return (float_tensor_expect_t){ .has_value = true, .u.value = a };
}
// ================================================================================ 
// ================================================================================ 
// UTILITY OPERATIONS

float_tensor_expect_t slice_float_tensor_array(const float_tensor_t* src,
                                               size_t              start,
                                               size_t              end,
                                               allocator_vtable_t* alloc_v) {
    if (src == NULL)
        return (float_tensor_expect_t){ .has_value = false,
                                        .u.error   = NULL_POINTER };

    tensor_expect_t r = slice_tensor_array(src->base, start, end, alloc_v);
    if (!r.has_value)
        return (float_tensor_expect_t){ .has_value = false,
                                        .u.error   = r.u.error };

    /* Read the allocator actually used from the sliced tensor so the wrapper
     * struct lands on the same allocator regardless of whether alloc_v
     * was NULL or not. */
    allocator_vtable_t av = r.u.value->alloc_v;

    /* Allocate the thin wrapper struct */
    void_ptr_expect_t wr = av.allocate(av.ctx, sizeof(float_tensor_t), true);
    if (!wr.has_value) {
        return_tensor(r.u.value);
        return (float_tensor_expect_t){ .has_value = false,
                                        .u.error   = BAD_ALLOC };
    }

    float_tensor_t* a = (float_tensor_t*)wr.u.value;
    a->base = r.u.value;

    return (float_tensor_expect_t){ .has_value = true, .u.value = a };
}
// -------------------------------------------------------------------------------- 

error_code_t float_tensor_lsearch(const float_tensor_t* t,
                                  size_t*               index,
                                  float                 value,
                                  float                 tolerance) {
    if (t == NULL || index == NULL) return NULL_POINTER;
    if (t->base->len == 0u)         return EMPTY;

    size_t result = simd_lsearch_float(
        (const float*)t->base->data,
        t->base->len,
        value,
        tolerance
    );

    if (result == SIZE_MAX) return NOT_FOUND;

    /* Verify the candidate satisfies the tolerance condition — confirms
     * correctness independently of the SIMD helper's sentinel convention. */
    float found_val = 0.0f;
    get_float_tensor_index(t, result, &found_val);
    float diff = found_val - value;
    if (diff < 0.0f) diff = -diff;
    if (diff > tolerance) return NOT_FOUND;

    *index = result;
    return NO_ERROR;
}
// -------------------------------------------------------------------------------- 

error_code_t float_tensor_bsearch(const float_tensor_t* t,
                                  size_t*               index,
                                  float                 value,
                                  float                 tolerance) {
    if (t == NULL || index == NULL) return NULL_POINTER;
    if (t->base->len == 0u)         return EMPTY;

    size_t len = t->base->len;

    /* Binary search for the leftmost position where an element could
     * be within tolerance — i.e. the insertion point of
     * (value - tolerance).  After the loop, low is the index of the
     * first element >= (value - tolerance). */
    float  lower_bound = value - tolerance;
    size_t low  = 0u;
    size_t high = len;   /* half-open upper bound */

    while (low < high) {
        size_t mid = low + (high - low) / 2u;
        float  elem = 0.0f;
        get_float_tensor_index(t, mid, &elem);

        if (elem < lower_bound) {
            low = mid + 1u;
        } else {
            high = mid;
        }
    }

    /* Linear scan forward from low: any element here could be within
     * tolerance.  Stop as soon as an element exceeds (value + tolerance)
     * since the array is sorted and no further elements can match. */
    float upper_bound = value + tolerance;

    for (size_t i = low; i < len; i++) {
        float elem = 0.0f;
        get_float_tensor_index(t, i, &elem);

        if (elem > upper_bound) break;

        float diff = elem - value;
        if (diff < 0.0f) diff = -diff;
        if (diff <= tolerance) {
            *index = i;
            return NO_ERROR;
        }
    }

    return NOT_FOUND;
}
// -------------------------------------------------------------------------------- 

bracket_expect_t float_tensor_bbsearch(const float_tensor_t* t,
                                       float                 value,
                                       float                 tolerance) {
    if (t == NULL)
        return (bracket_expect_t){ .has_value = false,
                                   .u.error   = NULL_POINTER };
    if (t->base->len == 0u)
        return (bracket_expect_t){ .has_value = false,
                                   .u.error   = EMPTY };

    /* NaN cannot be bracketed or matched — reject before any comparison
     * since NaN comparisons always return false under IEEE 754 and would
     * produce undefined bracket indices if allowed through. */
    if (value != value)
        return (bracket_expect_t){ .has_value = false,
                                   .u.error   = DOMAIN_ERROR };

    size_t len   = t->base->len;
    float  first = 0.0f, last = 0.0f;
    get_float_tensor_index(t, 0u,       &first);
    get_float_tensor_index(t, len - 1u, &last);

    if (value < first - tolerance)
        return (bracket_expect_t){ .has_value = false,
                                   .u.error   = BELOW_RANGE };
    if (value > last + tolerance)
        return (bracket_expect_t){ .has_value = false,
                                   .u.error   = ABOVE_RANGE };

    size_t low  = 0u;
    size_t high = len - 1u;
    float  test = 0.0f;

    while (low <= high) {
        size_t mid  = low + (high - low) / 2u;
        get_float_tensor_index(t, mid, &test);

        float diff = test - value;
        if (diff < 0.0f) diff = -diff;

        if (diff <= tolerance) {
            /* Exact match within tolerance — scan left to find the
             * first element within tolerance so lower == upper points
             * to the earliest match in sorted order. */
            while (mid > 0u) {
                float prev = 0.0f;
                get_float_tensor_index(t, mid - 1u, &prev);
                float prev_diff = prev - value;
                if (prev_diff < 0.0f) prev_diff = -prev_diff;
                if (prev_diff > tolerance) break;
                mid--;
            }
            return (bracket_expect_t){ .has_value     = true,
                                       .u.value.lower = mid,
                                       .u.value.upper = mid };
        } else if (test < value) {
            low = mid + 1u;
        } else {
            if (mid == 0u) break;
            high = mid - 1u;
        }
    }

    /* No exact match — low is the insertion point.  Guard against
     * low == 0 (value below first element but within range via tolerance)
     * by clamping lower to 0. */
    size_t lower = (low > 0u) ? low - 1u : 0u;
    size_t upper = (low < len) ? low : len - 1u;
    return (bracket_expect_t){ .has_value     = true,
                               .u.value.lower = lower,
                               .u.value.upper = upper };
}
// -------------------------------------------------------------------------------- 

bool float_tensors_equal(const float_tensor_t* one,
                         const float_tensor_t* two,
                         float                 tolerance,
                         bool                  meta) {
    if (!one || !two)                         return false;
    if (!one->base->data || !two->base->data) return false;
    if (one->base->len  != two->base->len)    return false;
    if (one->base->ndim != two->base->ndim)   return false;

    if (meta) {
        for (uint8_t d = 0u; d < one->base->ndim; d++) {
            if (one->base->shape[d] != two->base->shape[d]) return false;
        }
        if (one->base->alloc  != two->base->alloc)  return false;
        if (one->base->mode   != two->base->mode)   return false;
        if (one->base->growth != two->base->growth) return false;
    }

    return simd_floats_equal(
        (const float*)one->base->data,
        (const float*)two->base->data,
        one->base->len,
        tolerance
    );
}
// -------------------------------------------------------------------------------- 

error_code_t min_float_tensor(const float_tensor_t* t, float* value) {
    if (t == NULL || value == NULL)  return NULL_POINTER;
    if (t->base == NULL)            return NULL_POINTER;
    if (t->base->data == NULL)      return EMPTY;
    if (t->base->len == 0u)         return EMPTY;
 
    *value = INFINITY;
    return simd_min_float((const float*)t->base->data, t->base->len, value);
}
// --------------------------------------------------------------------------------

error_code_t max_float_tensor(const float_tensor_t* t, float* value) {
    if (t == NULL || value == NULL)  return NULL_POINTER;
    if (t->base == NULL)            return NULL_POINTER;
    if (t->base->data == NULL)      return EMPTY;
    if (t->base->len == 0u)         return EMPTY;

    *value = -INFINITY;
    return simd_max_float((const float*)t->base->data,
                         t->base->len,
                         value);
}
// -------------------------------------------------------------------------------- 

error_code_t sum_float_tensor(
    const float_tensor_t* t,
    float* value
) {
    if (t == NULL || value == NULL)  return NULL_POINTER;
    if (t->base == NULL)             return NULL_POINTER;
    if (t->base->data == NULL)       return EMPTY;
    if (t->base->len == 0u)          return EMPTY;

    return simd_sum_float(
        (const float*)t->base->data,
        t->base->len,
        value
    );
}
// -------------------------------------------------------------------------------- 

error_code_t avg_float_tensor(
    const float_tensor_t* t,
    float* value
) {
    if (value == NULL) return NULL_POINTER;

    float sum = 0.0f;

    const error_code_t sum_error = sum_float_tensor(t, &sum);

    if (sum_error != NO_ERROR) return sum_error;

    *value = sum / (float)t->base->len;

    return NO_ERROR;
}
// -------------------------------------------------------------------------------- 

error_code_t stdev_float_tensor(
    const float_tensor_t* t,
    stdev_type_t type,
    float* value
) {
    if (t == NULL || value == NULL) {
        return NULL_POINTER;
    }

    if (t->base == NULL) {
        return NULL_POINTER;
    }

    if (t->base->data == NULL || t->base->len == 0u) {
        return EMPTY;
    }

    if (type != STDEV_POPULATION && type != STDEV_SAMPLE) {
        return INVALID_ARG;
    }

    const size_t len = t->base->len;

    if (type == STDEV_SAMPLE && len < 2u) {
        return INVALID_ARG;
    }

    float mean = 0.0f;

    const error_code_t avg_error = avg_float_tensor(t, &mean);

    if (avg_error != NO_ERROR) {
        return avg_error;
    }

    const float* data = (const float*)t->base->data;

    float sum_squared = 0.0f;

    const error_code_t squared_error =
        simd_sum_squared_dev_float(
            data,
            len,
            mean,
            &sum_squared
        );

    if (squared_error != NO_ERROR) {
        return squared_error;
    }

    const size_t divisor = (type == STDEV_SAMPLE)
        ? (len - 1u)
        : len;

    const float variance = sum_squared / (float)divisor;

    *value = sqrtf(variance);

    return NO_ERROR;
}
// -------------------------------------------------------------------------------- 

float_tensor_expect_t cum_sum_float_array(
    const float_tensor_t* t,
    allocator_vtable_t alloc_v)
{
    if (t == NULL || t->base == NULL) {
        return (float_tensor_expect_t){
            .has_value = false,
            .u.error = NULL_POINTER
        };
    }

    if (t->base->data == NULL || t->base->len == 0u) {
        return (float_tensor_expect_t){
            .has_value = false,
            .u.error = EMPTY
        };
    }

    const size_t len = t->base->len;
    const float* src = (const float*)t->base->data;

    /* Allocate the destination array. */
    float_tensor_expect_t result =
        init_float_array(len, false, alloc_v);

    if (!result.has_value) {
        return result;
    }

    float_tensor_t* out = result.u.value;
    float* dst = (float*)out->base->data;

    /* Use a higher-precision accumulator. */
    double sum = 0.0;

    /* Compute the cumulative sum. */
    for (size_t i = 0u; i < len; ++i) {

        sum += (double)src[i];

        /*
         * Explicitly handle values outside the representable
         * finite range of float before narrowing the result.
         */
        if (sum > (double)FLT_MAX) {
            dst[i] = INFINITY;
        } else if (sum < -(double)FLT_MAX) {
            dst[i] = -INFINITY;
        } else {
            dst[i] = (float)sum;
        }
    }

    /* Update the destination array metadata. */
    out->base->len = len;
    out->base->shape[0] = len;

    return result;
}
// --------------------------------------------------------------------------------
// ================================================================================
// ================================================================================
// eof
