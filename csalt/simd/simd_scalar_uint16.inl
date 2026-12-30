// ================================================================================
// ================================================================================
// - File:    simd_scalar_lsearch_uint16.inl
// - Purpose: Scalar fallback implementation of simd_lsearch_uint16.
//            Searches for the first occurrence of value in an array of
//            uint16_t elements using a simple linear scan.
//
//            This file is included when no SIMD instruction set is
//            available or targeted.  It is correct for all array lengths
//            and serves as the reference implementation against which
//            all SIMD versions are validated.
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
#ifndef CSALT_SIMD_SCALAR_UINT16_INL
#define CSALT_SIMD_SCALAR_UINT16_INL

#include "c_error.h"

#include <stdint.h>
#include <stddef.h>
// ================================================================================ 
// ================================================================================ 

static size_t simd_lsearch_uint16(const uint16_t* data,
                                  size_t          len,
                                  uint16_t        value) {
    if (data == NULL || len == 0u) return SIZE_MAX;
 
    for (size_t i = 0u; i < len; i++) {
        if (data[i] == value) return i;
    }
    return SIZE_MAX;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_min_uint16(const uint16_t* data,
                                           size_t          len,
                                           uint16_t*       out) {
    uint16_t cur_min = *out;             /* caller seeds with UINT16_MAX */
 
    for (size_t i = 0u; i < len; i++) {
        if (data[i] < cur_min) {
            cur_min = data[i];
            if (cur_min == 0u) {         /* global minimum — stop early */
                *out = 0u;
                return NO_ERROR;
            }
        }
    }
 
    *out = cur_min;
    return NO_ERROR;
}
// -------------------------------------------------------------------------------- 

static inline error_code_t simd_max_uint16(const uint16_t* data,
                                          size_t len,
                                          uint16_t* out) {
    uint16_t max_val = *out;

    if (max_val == UINT16_MAX) return NO_ERROR;

    for (size_t i = 0u; i < len; i++) {
        if (data[i] > max_val) {
            max_val = data[i];

            if (max_val == UINT16_MAX) {
                *out = max_val;
                return NO_ERROR;
            }
        }
    }

    *out = max_val;
    return NO_ERROR;
}
// ================================================================================ 
// ================================================================================ 
#endif /* CSALT_SIMD_SCALAR_UINT16_INL */

