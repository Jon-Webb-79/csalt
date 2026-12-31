// ================================================================================
// ================================================================================
// - File:    simd_sve2_lsearch_uint16.inl
// - Purpose: ARM SVE2 implementation of simd_lsearch_uint16.
//            Searches for the first occurrence of value in an array of
//            uint16_t elements using SVE2 scalable vector comparisons.
//
//            SVE2 is a strict superset of SVE.  For a linear search the
//            SVE and SVE2 implementations are identical in structure —
//            SVE2 adds polynomial and complex arithmetic extensions that
//            do not improve a simple equality search.  This file exists
//            as a distinct compilation unit so the build system can
//            select it when SVE2 is the highest available feature level,
//            allowing the compiler to use SVE2 scheduling and
//            microarchitectural optimisations transparently.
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
#ifndef CSALT_SIMD_SVE2_UINT64_INL
#define CSALT_SIMD_SVE2_UINT64_INL

#include "c_error.h"

#include <arm_sve.h>
#include <stdint.h>
#include <stddef.h>
// ================================================================================ 
// ================================================================================ 

// ================================================================================
// Public interface
// ================================================================================
 
static size_t simd_lsearch_uint64(const uint64_t* data,
                                  size_t          len,
                                  uint64_t        value) {
    if (data == NULL || len == 0u) return SIZE_MAX;
 
    size_t vl = svcntd();
 
    if (len >= vl) {
        svuint64_t target = svdup_n_u64(value);
 
        size_t i = 0u;
        for (; i + vl <= len; i += vl) {
            svbool_t   pg    = svwhilelt_b64((uint64_t)i, (uint64_t)len);
            svuint64_t chunk = svld1_u64(pg, data + i);
            svbool_t   match = svcmpeq_u64(pg, chunk, target);
 
            if (svptest_any(pg, match)) {
                svuint64_t lane_idx    = svindex_u64(0u, 1u);
                svbool_t   first_match = svbrka_b_z(match, match);
                uint64_t   lane = svlasta_u64(first_match, lane_idx);
                return i + (size_t)lane;
            }
        }
 
        for (; i < len; i++) {
            if (data[i] == value) return i;
        }
        return SIZE_MAX;
    }
 
    for (size_t i = 0u; i < len; i++) {
        if (data[i] == value) return i;
    }
    return SIZE_MAX;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_min_uint64(const uint64_t* data,
                                           size_t          len,
                                           uint64_t*       out) {
    uint64_t cur_min = *out;
    size_t   i       = 0u;
    uint64_t vl      = svcntd();
 
    if (len >= vl) {
        svuint64_t vmin  = svdup_n_u64(UINT64_MAX);
        svbool_t   ptrue = svptrue_b64();
 
        for (; i + vl <= len; i += vl) {
            svuint64_t v = svld1_u64(ptrue, data + i);
            vmin = svmin_u64_x(ptrue, vmin, v);
        }
 
        uint64_t lane_min = svminv_u64(ptrue, vmin);
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == 0u) { *out = 0u; return NO_ERROR; }
    }
 
    /* Predicated tail */
    if (i < len) {
        svbool_t   pred = svwhilelt_b64((uint64_t)i, (uint64_t)len);
        svuint64_t v    = svld1_u64(pred, data + i);
        svuint64_t vmin = svdup_n_u64(cur_min);
        vmin = svmin_u64_x(pred, vmin, v);
 
        uint64_t lane_min = svminv_u64(pred, vmin);
        if (lane_min < cur_min) cur_min = lane_min;
    }
 
    *out = cur_min;
    return NO_ERROR;
}
// --------------------------------------------------------------------------------

static inline error_code_t simd_max_uint64(const uint64_t* data,
                                          size_t len,
                                          uint64_t* out) {
    size_t i = 0u;
    uint64_t max_val = *out;

    if (max_val == UINT64_MAX) return NO_ERROR;

    const size_t vl = svcntd();
    svuint64_t vmax = svdup_n_u64(0u);

    /* Process vectors using predication. */
    while (i < len) {
        size_t remaining = len - i;

        svbool_t pg = svwhilelt_b64(
            (uint64_t)0,
            (uint64_t)remaining);

        svuint64_t v = svld1_u64(pg, data + i);

        vmax = svmax_u64_m(pg, vmax, v);

        if (remaining <= vl) break;

        i += vl;
    }

    /* Horizontal unsigned maximum reduction. */
    uint64_t vec_max = svmaxv_u64(svptrue_b64(), vmax);

    if (vec_max > max_val) max_val = vec_max;

    *out = max_val;
    return NO_ERROR;
}
// -------------------------------------------------------------------------------- 

#define UINT64_SUM_BATCH_VECTORS 256u

static inline bool _sum_uint64_checked_add(
    uint64_t* sum,
    uint64_t value
) {
    if (value > UINT64_MAX - *sum) {
        return false;
    }

    *sum += value;

    return true;
}
// ================================================================================

static inline error_code_t _sum_uint64_tail(
    const uint64_t* data,
    size_t i,
    size_t len,
    uint64_t sum,
    uint64_t* value
) {
    for (; i < len; ++i) {
        if (!_sum_uint64_checked_add(&sum, data[i])) {
            return NUMERIC_OVERFLOW;
        }
    }

    *value = sum;

    return NO_ERROR;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_sum_uint64(
    const uint64_t* data,
    size_t len,
    uint64_t* value
) {
    const size_t lanes = svcntd();
    const svbool_t pg = svptrue_b64();

    uint64_t sum = 0u;
    size_t i = 0u;

    /*
     * The maximum architectural SVE vector length
     * is 2048 bits, or 32 unsigned 64-bit elements.
     */
    uint64_t partial[32];

    while (len - i >= lanes) {
        svuint64_t acc = svdup_n_u64(0);

        svbool_t overflow = svpfalse_b();

        size_t vectors = (len - i) / lanes;

        if (vectors > UINT64_SUM_BATCH_VECTORS) {
            vectors = UINT64_SUM_BATCH_VECTORS;
        }

        for (size_t j = 0u; j < vectors; ++j) {
            svuint64_t v = svld1_u64(
                pg,
                data + i
            );

            svuint64_t next = svadd_u64_x(
                pg,
                acc,
                v
            );

            /*
             * Native unsigned comparison.
             */
            svbool_t carry = svcmplt_u64(
                pg,
                next,
                acc
            );

            overflow = svorr_b_z(
                pg,
                overflow,
                carry
            );

            acc = next;
            i += lanes;
        }

        /*
         * Check whether any accumulator lane
         * experienced numerical overflow.
         */
        if (svptest_any(pg, overflow)) {
            return NUMERIC_OVERFLOW;
        }

        /*
         * Store accumulator lanes for a checked
         * horizontal reduction.
         */
        svst1_u64(pg, partial, acc);

        for (size_t k = 0u; k < lanes; ++k) {
            if (!_sum_uint64_checked_add(
                    &sum,
                    partial[k]
                )) {

                return NUMERIC_OVERFLOW;
            }
        }
    }

    /*
     * Process the remaining elements using
     * a predicated vector load.
     */
    if (i < len) {
        svbool_t tail_pg = svwhilelt_b64(
            (uint64_t)i,
            (uint64_t)len
        );

        svuint64_t tail = svld1_u64(
            tail_pg,
            data + i
        );

        svst1_u64(
            tail_pg,
            partial,
            tail
        );

        const size_t remaining = len - i;

        for (size_t k = 0u; k < remaining; ++k) {
            if (!_sum_uint64_checked_add(
                    &sum,
                    partial[k]
                )) {

                return NUMERIC_OVERFLOW;
            }
        }
    }

    *value = sum;

    return NO_ERROR;
}
// ================================================================================ 
// ================================================================================ 
#endif /* CSALT_SIMD_SVE2_UINT64_INL */

