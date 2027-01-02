#ifndef SIMD_SCALAR_DOUBLE_INL
#define SIMD_SCALAR_DOUBLE_INL

/**
 * @file simd_scalar_double.inl
 * @brief Scalar fallback for tolerance-aware double search.
 *
 * Exact mode (abs_tol == 0.0 && rel_tol == 0.0) uses a union reinterpret of
 * both values as uint64_t for bitwise equality: NaN != NaN, -0.0 != +0.0.
 * Tolerance mode applies:
 *   fabs(element - needle) <= fmax(abs_tol, rel_tol * fmax(|element|, |needle|))
 */

#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <string.h>

static inline bool _biteq_double(double a, double b) {
    uint64_t ua, ub;
    memcpy(&ua, &a, sizeof ua);
    memcpy(&ub, &b, sizeof ub);
    return ua == ub;
}


static size_t simd_contains_double(const double* data,
                                    size_t        start,
                                    size_t        end,
                                    double        needle,
                                    double        abs_tol,
                                    double        rel_tol) {
    if (abs_tol == 0.0 && rel_tol == 0.0) {
        union { double d; uint64_t u; } n; n.d = needle;
        for (size_t i = start; i < end; i++) {
            union { double d; uint64_t u; } v; v.d = data[i];
            if (v.u == n.u) return i;
        }
        return SIZE_MAX;
    }
    for (size_t i = start; i < end; i++) {
        double diff      = fabs(data[i] - needle);
        double threshold = fmax(abs_tol,
                                rel_tol * fmax(fabs(data[i]), fabs(needle)));
        if (diff <= threshold) return i;
    }
    return SIZE_MAX;
}

// ================================================================================
// simd_binary_search_double
// ================================================================================

static size_t simd_binary_search_double(const double* data,
                                         size_t        len,
                                         double        needle,
                                         double        abs_tol,
                                         double        rel_tol,
                                         int         (*cmp)(const void*,
                                                            const void*)) {
    if (len == 0u) return SIZE_MAX;

    /* ── Bisection (exact comparator, sort contract unchanged) ── */
    size_t lo = 0u, hi = len - 1u, mid = 0u;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2u;
        int c = cmp(data + mid, &needle);
        if      (c < 0) lo = mid + 1u;
        else if (c > 0) { if (mid == 0u) { lo = hi + 1u; break; } hi = mid; }
        else            { lo = hi = mid; break; }
    }
    if (lo > hi) return SIZE_MAX;
    mid = lo;

    size_t best = SIZE_MAX;

    if (abs_tol == 0.0 && rel_tol == 0.0) {
        /* Exact mode: bitwise equality avoids NaN from (inf - inf). */
        if (_biteq_double(data[mid], needle)) best = mid;
        size_t L = mid;
        while (L > 0u && _biteq_double(data[L - 1u], needle)) { L--; best = L; }
        if (best == SIZE_MAX) {
            size_t R = mid + 1u;
            while (R < len && _biteq_double(data[R], needle)) { best = (best == SIZE_MAX) ? R : best; R++; }
        }
    } else {
        /* Tolerance mode. */
        #define _IN_TOL_D(idx) \
            (fabs(data[(idx)] - needle) <= \
                 fmax(abs_tol, rel_tol * fmax(fabs(data[(idx)]), fabs(needle))))
        if (_IN_TOL_D(mid)) best = mid;
        size_t L = mid;
        while (L > 0u && _IN_TOL_D(L - 1u)) { L--; best = L; }
        if (best == SIZE_MAX) {
            size_t R = mid + 1u;
            while (R < len && _IN_TOL_D(R)) { best = (best == SIZE_MAX) ? R : best; R++; }
        }
        #undef _IN_TOL_D
    }
    return best;
}
// ================================================================================ 
// ================================================================================ 
// MATRIX METHODS

#define TRANSPOSE_TILE_SCALAR 16u
 
static inline void simd_fill_double(double* data, size_t count, double value) {
    for (size_t i = 0u; i < count; ++i) {
        data[i] = value;
    }
}
// -------------------------------------------------------------------------------- 
 
static inline void simd_transpose_double(const double* src,
                                         double*       dst,
                                         size_t        src_rows,
                                         size_t        src_cols) {
    size_t i = 0u;
    size_t j = 0u;
 
    size_t row_body = (src_rows / TRANSPOSE_TILE_SCALAR) * TRANSPOSE_TILE_SCALAR;
    size_t col_body = (src_cols / TRANSPOSE_TILE_SCALAR) * TRANSPOSE_TILE_SCALAR;
 
    for (i = 0u; i < row_body; i += TRANSPOSE_TILE_SCALAR) {
        for (j = 0u; j < col_body; j += TRANSPOSE_TILE_SCALAR) {
            for (size_t ii = i; ii < i + TRANSPOSE_TILE_SCALAR; ++ii) {
                for (size_t jj = j; jj < j + TRANSPOSE_TILE_SCALAR; ++jj) {
                    dst[jj * src_rows + ii] = src[ii * src_cols + jj];
                }
            }
        }
    }
 
    for (i = 0u; i < row_body; i += TRANSPOSE_TILE_SCALAR) {
        for (j = col_body; j < src_cols; ++j) {
            for (size_t ii = i; ii < i + TRANSPOSE_TILE_SCALAR; ++ii) {
                dst[j * src_rows + ii] = src[ii * src_cols + j];
            }
        }
    }
 
    for (i = row_body; i < src_rows; ++i) {
        for (j = 0u; j < src_cols; ++j) {
            dst[j * src_rows + i] = src[i * src_cols + j];
        }
    }
}
 
#undef TRANSPOSE_TILE_SCALAR
// -------------------------------------------------------------------------------- 
 
static inline bool simd_double_arrays_equal(const double* a,
                                            const double* b,
                                            size_t        count) {
    if (a == NULL || b == NULL) return false;

    for (size_t i = 0u; i < count; ++i) {
        if (!(a[i] == b[i])) {
            return false;
        }
    }
    return true;
}
// -------------------------------------------------------------------------------- 
 
static inline size_t simd_count_nonzero_double(const double* data,
                                               size_t        count) {
    size_t nnz = 0u;
    for (size_t i = 0u; i < count; ++i) {
        if (data[i] != 0.0) ++nnz;
    }
    return nnz;
}
// -------------------------------------------------------------------------------- 
 
static inline size_t simd_scatter_csr_row_double(const double* row_data,
                                                 size_t        cols,
                                                 size_t        col_offset,
                                                 size_t*       col_idx,
                                                 double*       values,
                                                 size_t        k) {
    for (size_t j = 0u; j < cols; ++j) {
        if (row_data[j] != 0.0) {
            col_idx[k] = col_offset + j;
            values[k]  = row_data[j];
            ++k;
        }
    }
    return k;
}
// -------------------------------------------------------------------------------- 
 
static inline bool simd_is_all_zero_double(const double* data, size_t count) {
    for (size_t i = 0u; i < count; ++i) {
        if (data[i] != 0.0) return false;
    }
    return true;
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

static inline error_code_t simd_sum_squared_dev_double(
    const double* data,
    size_t len,
    double mean,
    double* value
) {
    return _stdev_double_tail(
        data,
        0u,
        len,
        mean,
        0.0,
        value
    );
}
// ================================================================================
// ================================================================================ 
// ================================================================================ 

#endif /* SIMD_SCALAR_DOUBLE_INL */
