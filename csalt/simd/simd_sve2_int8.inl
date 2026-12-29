// ================================================================================
// ================================================================================
// - File:    simd_sve2_min_int8.inl
// - Purpose: ARM SVE2 fast path for finding the minimum int8_t in a
//            contiguous buffer.  SVE2 does not add new signed-byte min
//            instructions beyond SVE, so the logic is identical to the SVE
//            variant.  This file exists to satisfy the per-ISA dispatch
//            convention.
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    May 15, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef SIMD_SVE2_MIN_INT8_INL
#define SIMD_SVE2_MIN_INT8_INL

#include "c_error.h"
#include <stdint.h>
#include <stddef.h>
#include <arm_sve.h>

static inline error_code_t simd_min_int8(const int8_t* data,
                                         size_t        len,
                                         int8_t*       out) {
    int8_t   cur_min = *out;
    size_t   i       = 0u;
    uint64_t vl      = svcntb();

    if (len >= vl) {
        svint8_t vmin  = svdup_n_s8(INT8_MAX);
        svbool_t ptrue = svptrue_b8();

        for (; i + vl <= len; i += vl) {
            svint8_t v = svld1_s8(ptrue, data + i);
            vmin = svmin_s8_x(ptrue, vmin, v);
        }

        int8_t lane_min = svminv_s8(ptrue, vmin);
        if (lane_min < cur_min) cur_min = lane_min;
        if (cur_min == INT8_MIN) { *out = INT8_MIN; return NO_ERROR; }
    }

    /* Predicated tail */
    if (i < len) {
        svbool_t  pred = svwhilelt_b8((uint64_t)i, (uint64_t)len);
        svint8_t  v    = svld1_s8(pred, data + i);
        svint8_t  vmin = svdup_n_s8(cur_min);
        vmin = svmin_s8_x(pred, vmin, v);

        int8_t lane_min = svminv_s8(pred, vmin);
        if (lane_min < cur_min) cur_min = lane_min;
    }

    *out = cur_min;
    return NO_ERROR;
}

// --------------------------------------------------------------------------------

static inline error_code_t simd_max_int8(const int8_t* data,
                                        size_t len,
                                        int8_t* out) {
    size_t i = 0u;
    int8_t max_val = *out;

    if (max_val == INT8_MAX) return NO_ERROR;

    const size_t vl = svcntb();
    svint8_t vmax = svdup_n_s8(INT8_MIN);

    /* Process vectors using predication. */
    while (i < len) {
        size_t remaining = len - i;

        svbool_t pg = svwhilelt_b8(
            (uint64_t)0,
            (uint64_t)remaining);

        svint8_t v = svld1_s8(pg, data + i);

        vmax = svmax_s8_m(pg, vmax, v);

        if (remaining <= vl) break;

        i += vl;
    }

    /* Horizontal signed maximum reduction. */
    int8_t vec_max = svmaxv_s8(svptrue_b8(), vmax);

    if (vec_max > max_val) max_val = vec_max;

    *out = max_val;
    return NO_ERROR;
}

#endif /* SIMD_SVE2_MIN_INT8_INL */
// ================================================================================
// ================================================================================
// eof
