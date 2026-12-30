#include <immintrin.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

static inline void simd_fill_int16(int16_t* data, size_t count, int16_t value) {
    if (data == NULL) return;

    size_t i = 0u;
    __m256i vv = _mm256_set1_epi16(value);
    size_t vec_end = (count / 16u) * 16u;

    for (; i < vec_end; i += 16u) {
        _mm256_storeu_si256((__m256i*)(data + i), vv);
    }

    _mm256_zeroupper();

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
    size_t vec_end = (count / 16u) * 16u;

    for (; i < vec_end; i += 16u) {
        __m256i av = _mm256_loadu_si256((const __m256i*)(a + i));
        __m256i bv = _mm256_loadu_si256((const __m256i*)(b + i));
        __m256i cmp = _mm256_cmpeq_epi16(av, bv);

        if (_mm256_movemask_epi8(cmp) != -1) {
            _mm256_zeroupper();
            return false;
        }
    }

    _mm256_zeroupper();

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
    __m256i zero = _mm256_setzero_si256();
    size_t vec_end = (count / 16u) * 16u;

    for (; i < vec_end; i += 16u) {
        __m256i v = _mm256_loadu_si256((const __m256i*)(data + i));
        __m256i eq = _mm256_cmpeq_epi16(v, zero);
        unsigned mask = (unsigned)_mm256_movemask_epi8(eq);

        for (unsigned lane = 0u; lane < 16u; ++lane) {
            unsigned lane_mask = (mask >> (lane * 2u)) & 0x3u;
            if (lane_mask != 0x3u) ++nnz;
        }
    }

    _mm256_zeroupper();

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
    __m256i zero = _mm256_setzero_si256();
    size_t vec_end = (count / 16u) * 16u;

    for (; i < vec_end; i += 16u) {
        __m256i v = _mm256_loadu_si256((const __m256i*)(data + i));
        __m256i eq = _mm256_cmpeq_epi16(v, zero);

        if (_mm256_movemask_epi8(eq) != -1) {
            _mm256_zeroupper();
            return false;
        }
    }

    _mm256_zeroupper();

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

    __m128i vmax0 = _mm_set1_epi16(INT16_MIN);
    __m128i vmax1 = _mm_set1_epi16(INT16_MIN);

    /* Process 16 elements per iteration. */
    for (; len - i >= 16u; i += 16u) {
        __m128i v0 = _mm_loadu_si128(
            (const __m128i*)(data + i));

        __m128i v1 = _mm_loadu_si128(
            (const __m128i*)(data + i + 8u));

        vmax0 = _mm_max_epi16(vmax0, v0);
        vmax1 = _mm_max_epi16(vmax1, v1);
    }

    /* Combine the two accumulators. */
    __m128i vmax = _mm_max_epi16(vmax0, vmax1);

    /* Process one additional 128-bit vector if available. */
    if (len - i >= 8u) {
        __m128i v = _mm_loadu_si128(
            (const __m128i*)(data + i));

        vmax = _mm_max_epi16(vmax, v);
        i += 8u;
    }

    /* Horizontal signed maximum reduction. */
    vmax = _mm_max_epi16(vmax, _mm_srli_si128(vmax, 8));
    vmax = _mm_max_epi16(vmax, _mm_srli_si128(vmax, 4));
    vmax = _mm_max_epi16(vmax, _mm_srli_si128(vmax, 2));

    /* Extract and interpret the lowest signed 16-bit lane. */
    int lane = _mm_extract_epi16(vmax, 0);
    int16_t vec_max = (int16_t)(
        lane > INT16_MAX ? lane - 65536 : lane);

    if (vec_max > max_val) max_val = vec_max;

    if (max_val == INT16_MAX) {
        *out = max_val;
        return NO_ERROR;
    }

    /* Process remaining elements. */
    for (; i < len; i++) {
        if (data[i] > max_val) {
            max_val = data[i];

            if (max_val == INT16_MAX) break;
        }
    }

    *out = max_val;
    return NO_ERROR;
}
