#include <arm_sve.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

static inline void simd_fill_int16(int16_t* data, size_t count, int16_t value) {
    if (data == NULL) return;

    size_t i = 0u;
    while (i < count) {
        svbool_t pg = svwhilelt_b16(i, count);
        svint16_t vv = svdup_n_s16(value);
        svst1_s16(pg, data + i, vv);
        i += svcnth();
    }
}

// --------------------------------------------------------------------------------

static inline void simd_transpose_int16(const int16_t* src,
                                        int16_t*       dst,
                                        size_t         src_rows,
                                        size_t         src_cols) {
    const size_t TILE = 16u;

    size_t row_body = (src_rows / TILE) * TILE;
    size_t col_body = (src_cols / TILE) * TILE;

    for (size_t i = 0u; i < row_body; i += TILE) {
        for (size_t j = 0u; j < col_body; j += TILE) {
            for (size_t ii = i; ii < i + TILE; ++ii) {
                for (size_t jj = j; jj < j + TILE; ++jj) {
                    dst[jj * src_rows + ii] = src[ii * src_cols + jj];
                }
            }
        }
    }

    for (size_t i = 0u; i < row_body; i += TILE) {
        for (size_t j = col_body; j < src_cols; ++j) {
            for (size_t ii = i; ii < i + TILE; ++ii) {
                dst[j * src_rows + ii] = src[ii * src_cols + j];
            }
        }
    }

    for (size_t i = row_body; i < src_rows; ++i) {
        for (size_t j = 0u; j < src_cols; ++j) {
            dst[j * src_rows + i] = src[i * src_cols + j];
        }
    }
}

// --------------------------------------------------------------------------------

static inline bool simd_int16_arrays_equal(const int16_t* a,
                                           const int16_t* b,
                                           size_t         count) {
    if (a == NULL || b == NULL) return false;

    size_t i = 0u;
    while (i < count) {
        svbool_t pg = svwhilelt_b16(i, count);
        svint16_t av = svld1_s16(pg, a + i);
        svint16_t bv = svld1_s16(pg, b + i);
        svbool_t cmp = svcmpeq_s16(pg, av, bv);

        if (!svptest_all(pg, cmp)) {
            return false;
        }

        i += svcnth();
    }

    return true;
}

// --------------------------------------------------------------------------------

static inline size_t simd_count_nonzero_int16(const int16_t* data,
                                              size_t         count) {
    if (data == NULL) return 0u;

    size_t nnz = 0u;
    size_t i = 0u;

    while (i < count) {
        svbool_t pg = svwhilelt_b16(i, count);
        svint16_t v = svld1_s16(pg, data + i);
        svbool_t nz = svcmpne_n_s16(pg, v, 0);

        nnz += (size_t)svcntp_b16(pg, nz);
        i += svcnth();
    }

    return nnz;
}

// --------------------------------------------------------------------------------

static inline size_t simd_scatter_csr_row_int16(const int16_t* row_data,
                                                size_t         cols,
                                                size_t         col_offset,
                                                size_t*        col_idx,
                                                int16_t*       values,
                                                size_t         k) {
    if (row_data == NULL || col_idx == NULL || values == NULL) return k;

    for (size_t j = 0u; j < cols; ++j) {
        if (row_data[j] != 0) {
            col_idx[k] = col_offset + j;
            values[k]  = row_data[j];
            ++k;
        }
    }
    return k;
}

// --------------------------------------------------------------------------------

static inline bool simd_is_all_zero_int16(const int16_t* data, size_t count) {
    if (data == NULL) return true;

    size_t i = 0u;
    while (i < count) {
        svbool_t pg = svwhilelt_b16(i, count);
        svint16_t v = svld1_s16(pg, data + i);
        svbool_t nz = svcmpne_n_s16(pg, v, 0);

        if (svptest_any(pg, nz)) {
            return false;
        }

        i += svcnth();
    }

    return true;
}
// --------------------------------------------------------------------------------

static inline error_code_t simd_max_int16(const int16_t* data,
                                         size_t len,
                                         int16_t* out) {
    size_t i = 0u;
    int16_t max_val = *out;

    if (max_val == INT16_MAX) return NO_ERROR;

    const size_t vl = svcnth();
    svint16_t vmax = svdup_n_s16(INT16_MIN);

    /* Process vectors using predication. */
    while (i < len) {
        size_t remaining = len - i;

        svbool_t pg = svwhilelt_b16(
            (uint64_t)0,
            (uint64_t)remaining);

        svint16_t v = svld1_s16(pg, data + i);

        vmax = svmax_s16_m(pg, vmax, v);

        if (remaining <= vl) break;

        i += vl;
    }

    /* Horizontal signed maximum reduction. */
    int16_t vec_max = svmaxv_s16(svptrue_b16(), vmax);

    if (vec_max > max_val) max_val = vec_max;

    *out = max_val;
    return NO_ERROR;
}
