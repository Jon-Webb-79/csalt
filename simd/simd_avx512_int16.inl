#include <immintrin.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

static inline void simd_fill_int16(int16_t* data, size_t count, int16_t value) {
    if (data == NULL) return;

    size_t i = 0u;
    __m512i vv = _mm512_set1_epi16(value);
    size_t vec_end = (count / 32u) * 32u;

    for (; i < vec_end; i += 32u) {
        _mm512_storeu_si512((void*)(data + i), vv);
    }

    for (; i < count; ++i) {
        data[i] = value;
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
    size_t vec_end = (count / 32u) * 32u;

    for (; i < vec_end; i += 32u) {
        __m512i av = _mm512_loadu_si512((const void*)(a + i));
        __m512i bv = _mm512_loadu_si512((const void*)(b + i));
        __mmask32 mask = _mm512_cmpeq_epi16_mask(av, bv);

        if (mask != 0xFFFFFFFFu) {
            return false;
        }
    }

    for (; i < count; ++i) {
        if (a[i] != b[i]) return false;
    }

    return true;
}

// --------------------------------------------------------------------------------

static inline size_t simd_count_nonzero_int16(const int16_t* data,
                                              size_t         count) {
    if (data == NULL) return 0u;

    size_t nnz = 0u;
    size_t i = 0u;
    __m512i zero = _mm512_setzero_si512();
    size_t vec_end = (count / 32u) * 32u;

    for (; i < vec_end; i += 32u) {
        __m512i v = _mm512_loadu_si512((const void*)(data + i));
        __mmask32 eq = _mm512_cmpeq_epi16_mask(v, zero);
        __mmask32 nz = ~eq;
        nnz += (size_t)__builtin_popcount((unsigned)nz);
    }

    for (; i < count; ++i) {
        if (data[i] != 0) ++nnz;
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
    __m512i zero = _mm512_setzero_si512();
    size_t vec_end = (count / 32u) * 32u;

    for (; i < vec_end; i += 32u) {
        __m512i v = _mm512_loadu_si512((const void*)(data + i));
        __mmask32 eq = _mm512_cmpeq_epi16_mask(v, zero);

        if (eq != 0xFFFFFFFFu) {
            return false;
        }
    }

    for (; i < count; ++i) {
        if (data[i] != 0) return false;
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

    const __m512i min_vec = _mm512_set1_epi16(INT16_MIN);
    __m512i vmax = min_vec;

    /* Process 32 elements per iteration. */
    for (; len - i >= 32u; i += 32u) {
        __m512i v = _mm512_loadu_si512(
            (const void*)(data + i));

        vmax = _mm512_max_epi16(vmax, v);
    }

    /* Process remaining elements using a masked load. */
    size_t remaining = len - i;

    if (remaining > 0u) {
        __mmask32 mask = (__mmask32)(
            (UINT32_C(1) << remaining) - UINT32_C(1));

        /* Inactive lanes must contain INT16_MIN, not zero. */
        __m512i v = _mm512_mask_loadu_epi16(
            min_vec,
            mask,
            (const void*)(data + i));

        vmax = _mm512_max_epi16(vmax, v);
    }

    /* Extract the four 128-bit lanes. */
    __m128i v0 = _mm512_castsi512_si128(vmax);
    __m128i v1 = _mm512_extracti32x4_epi32(vmax, 1);
    __m128i v2 = _mm512_extracti32x4_epi32(vmax, 2);
    __m128i v3 = _mm512_extracti32x4_epi32(vmax, 3);

    /* Fold the four lanes into one 128-bit vector. */
    __m128i max01 = _mm_max_epi16(v0, v1);
    __m128i max23 = _mm_max_epi16(v2, v3);
    __m128i max128 = _mm_max_epi16(max01, max23);

    /* Horizontal signed maximum reduction. */
    max128 = _mm_max_epi16(
        max128, _mm_srli_si128(max128, 8));

    max128 = _mm_max_epi16(
        max128, _mm_srli_si128(max128, 4));

    max128 = _mm_max_epi16(
        max128, _mm_srli_si128(max128, 2));

    /* Extract and interpret the lowest signed 16-bit lane. */
    int lane = _mm_extract_epi16(max128, 0);
    int16_t vec_max = (int16_t)(
        lane > INT16_MAX ? lane - 65536 : lane);

    if (vec_max > max_val) max_val = vec_max;

    *out = max_val;
    return NO_ERROR;
}
