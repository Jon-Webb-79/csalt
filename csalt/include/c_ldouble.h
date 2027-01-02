// ================================================================================
// ================================================================================
// - File:    c_ldouble.h
// - Purpose: Describe the file purpose here
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    March 08, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef c_ldouble_H
#define c_ldouble_H

#include <stddef.h>
#include <stdbool.h>
#include <string.h>

#include "c_tensor.h"
#include "c_error.h"
// ================================================================================ 
// ================================================================================ 
#ifdef __cplusplus
extern "C" {
#endif
// ================================================================================ 
// ================================================================================ 

/**
 * @brief Type-safe wrapper for a tensor containing long double elements.
 *
 * Holds a pointer to the underlying generic tensor rather than embedding
 * it by value, which is required because tensor_t contains a flexible
 * array member and cannot legally appear as a struct member in C99/C11.
 * All generic tensor operations are reached through the base pointer.
 * Use the typed wrapper functions (init_ldouble_array, push_back_ldouble_tensor,
 * etc.) rather than accessing base directly.
 */
typedef struct {
    tensor_t* base; /**< Underlying generic tensor. Do not access directly. */
} ldouble_tensor_t;

// --------------------------------------------------------------------------------

/**
 * @brief Expected-value return type for functions that produce a
 *        ldouble_tensor_t.
 *
 * has_value must be checked before accessing either union member.
 *
 * @code{.c}
 * ldouble_tensor_expect_t r = init_ldouble_array(8, true, heap_allocator());
 * if (!r.has_value) { handle(r.u.error); }
 * ldouble_tensor_t* a = r.u.value;
 * @endcode
 */
typedef struct {
    bool has_value;
    union {
        ldouble_tensor_t* value;
        error_code_t    error;
    } u;
} ldouble_tensor_expect_t;

// ================================================================================
// Initialization and teardown
// ================================================================================

/**
 * @brief Initialise a fixed-shape N-dimensional tensor of long double elements.
 *
 * Allocates the underlying tensor_t via init_tensor and then allocates a
 * thin ldouble_tensor_t wrapper struct through the same allocator. All slots
 * are zero-initialised at construction and considered live for the lifetime
 * of the tensor — len equals alloc equals the product of all shape
 * dimensions. Both allocations must be returned by calling
 * return_ldouble_tensor when the tensor is no longer needed.
 *
 * @param ndim    Number of dimensions. Must be > 0 and <= 255.
 * @param shape   Array of ndim dimension sizes. Must not be NULL.
 *                Each shape[i] must be > 0.
 * @param alloc_v Allocator vtable for all memory operations.
 *                alloc_v.allocate must not be NULL.
 *
 * @return ldouble_tensor_expect_t with has_value true on success.
 *         On failure has_value is false and u.error is set.
 *
 * @code{.c}
 * // Create a 3x4 matrix of long double values
 * size_t shape[] = { 3u, 4u };
 * ldouble_tensor_expect_t r = init_ldouble_tensor(2u, shape, heap_allocator());
 * if (!r.has_value) { fprintf(stderr, "%s\n", error_to_string(r.u.error)); }
 * ldouble_tensor_t* mat = r.u.value;
 *
 * // Write to element (1, 2)
 * size_t idx[] = { 1u, 2u };
 * set_ldouble_tensor_nd_index(mat, idx, 42.0f);
 *
 * // Read it back
 * long double val;
 * get_ldouble_tensor_nd_index(mat, idx, &val);   // val == 42.00
 *
 * return_ldouble_tensor(mat);
 * @endcode
 */
ldouble_tensor_expect_t init_ldouble_tensor(uint8_t            ndim,
                                            const size_t*      shape,
                                            allocator_vtable_t alloc_v);

// -------------------------------------------------------------------------------- 

/*
 * Allocator convention for ldouble_tensor_t functions:
 *
 * init_ldouble_array        — takes allocator_vtable_t by value. An allocator
 *                           is mandatory since there is no existing tensor to
 *                           inherit one from.
 *
 * copy_ldouble_tensor       — takes allocator_vtable_t* (pointer). Pass NULL to
 * slice_ldouble_tensor_array  inherit the allocator from the source tensor, or
 *                           a non-NULL pointer to use a different allocator.
 */
 
/**
 * @brief Initialise a dynamic 1-D array of long double elements.
 *
 * Allocates the underlying tensor_t via init_tensor_array and then
 * allocates a thin ldouble_tensor_t wrapper struct through the same
 * allocator. Both allocations must be returned by calling
 * return_ldouble_tensor when the array is no longer needed.
 *
 * @param capacity  Number of elements to allocate. Must be > 0.
 * @param growth    If true, push operations may reallocate the buffer
 *                  when capacity is reached.
 * @param alloc_v   Allocator vtable for all memory operations.
 *                  alloc_v.allocate must not be NULL.
 *
 * @return ldouble_tensor_expect_t with has_value true on success.
 *         On failure has_value is false and u.error is set.
 *
 * @code{.c}
 * ldouble_tensor_expect_t r = init_ldouble_array(16, true, heap_allocator());
 * if (!r.has_value) { fprintf(stderr, "%s\n", error_to_string(r.u.error)); }
 * ldouble_tensor_t* arr = r.u.value;
 * push_back_ldouble_tensor(arr, 42.0f);
 * return_ldouble_tensor(arr);
 * @endcode
 */
ldouble_tensor_expect_t init_ldouble_array(size_t capacity,
                                           bool growth,
                                           allocator_vtable_t alloc_v);
// -------------------------------------------------------------------------------- 

/**
 * @brief Return a ldouble_tensor_t and its underlying tensor to the allocator.
 *
 * Returns the data buffer and tensor_t struct via return_tensor, then
 * returns the wrapper struct itself. The allocator is read from the tensor
 * before return_tensor is called so it remains valid for the wrapper
 * deallocation. Silently ignored if t is NULL.
 *
 * @param t  Pointer to the wrapper to return. May be NULL.
 *
 * @code{.c}
 * ldouble_tensor_expect_t r = init_ldouble_array(8, false, heap_allocator());
 * ldouble_tensor_t* arr = r.u.value;
 * // ... use arr ...
 * return_ldouble_tensor(arr);
 * arr = NULL;   // guard against accidental reuse
 * @endcode
 */
void return_ldouble_tensor(ldouble_tensor_t* t);
// -------------------------------------------------------------------------------- 

/**
 * @brief Create a deep copy of a ldouble_tensor_t.
 *
 * Copies the underlying tensor via copy_tensor then allocates a new
 * ldouble_tensor_t wrapper struct. Both allocations are returned by calling
 * return_ldouble_tensor on the returned pointer. On partial failure the
 * copied tensor_t is returned before propagating the error so no memory
 * is leaked. The copy is independent of src — mutations to one do not
 * affect the other.
 *
 * @param src     Pointer to the source ldouble_tensor_t. Must not be NULL.
 * @param alloc_v Pointer to the allocator vtable for the new memory.
 *                Pass NULL to inherit the allocator from src.
 *
 * @return ldouble_tensor_expect_t with has_value true on success.
 *         On failure has_value is false and u.error is set.
 *
 * @code{.c}
 * // Copy using src's own allocator
 * ldouble_tensor_expect_t c = copy_ldouble_tensor(arr, NULL);
 * if (!c.has_value) { fprintf(stderr, "%s\n", error_to_string(c.u.error)); }
 * ldouble_tensor_t* copy = c.u.value;
 * // ...
 * return_ldouble_tensor(copy);
 *
 * // Copy using a different allocator
 * allocator_vtable_t arena = arena_allocator(&my_arena);
 * ldouble_tensor_expect_t c2 = copy_ldouble_tensor(arr, &arena);
 * @endcode
 */
ldouble_tensor_expect_t copy_ldouble_tensor(const ldouble_tensor_t* src,
                                            allocator_vtable_t* alloc_v);
// ================================================================================ 
// ================================================================================ 
// INTROSPECTION 

/**
 * @brief Return the number of populated elements in the array.
 *
 * For ARRAY_STRUCT tensors this is the number of elements pushed so far.
 * For TENSOR_STRUCT tensors this equals alloc (all slots are always live).
 * Returns 0 if t is NULL.
 *
 * @code{.c}
 * size_t n = ldouble_tensor_size(arr);   // e.g. 3 after three push_back calls
 * @endcode
 */
static inline size_t ldouble_tensor_size(const ldouble_tensor_t* t) {
    if (t == NULL) return 0u;
    return tensor_size(t->base);
}

// --------------------------------------------------------------------------------

/**
 * @brief Return the allocated capacity of the array in elements.
 *
 * Returns 0 if t is NULL.
 *
 * @code{.c}
 * size_t cap = ldouble_tensor_alloc(arr);   // e.g. 16 after init_ldouble_array(16,...)
 * @endcode
 */
static inline size_t ldouble_tensor_alloc(const ldouble_tensor_t* t) {
    if (t == NULL) return 0u;
    return tensor_alloc(t->base);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return the size of one element in bytes.
 *
 * Always returns sizeof(ldouble) == 1 for a correctly initialised
 * ldouble_tensor_t. Returns 0 if t is NULL.
 *
 * @code{.c}
 * size_t esz = ldouble_tensor_data_size(arr);   // 1
 * @endcode
 */
static inline size_t ldouble_tensor_data_size(const ldouble_tensor_t* t) {
    if (t == NULL) return 0u;
    return tensor_data_size(t->base);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return the dtype identifier of the array.
 *
 * Always returns LDOUBLE_TYPE for a correctly initialised ldouble_tensor_t.
 * Returns UNKNOWN_TYPE if t is NULL.
 *
 * @code{.c}
 * dtype_id_t id = ldouble_tensor_dtype(arr);   // LDOUBLE_TYPE
 * @endcode
 */
static inline dtype_id_t ldouble_tensor_dtype(const ldouble_tensor_t* t) {
    if (t == NULL) return UNKNOWN_TYPE;
    return tensor_dtype(t->base);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return true if the array contains no populated elements.
 *
 * Returns true if t is NULL.
 *
 * @code{.c}
 * ldouble_tensor_expect_t r = init_ldouble_array(8, false, heap_allocator());
 * ldouble_tensor_t* arr = r.u.value;
 * bool empty = is_ldouble_tensor_empty(arr);   // true before any push
 * push_back_ldouble_tensor(arr, 1);
 * empty = is_ldouble_tensor_empty(arr);         // false after push
 * return_ldouble_tensor(arr);
 * @endcode
 */
static inline bool is_ldouble_tensor_empty(const ldouble_tensor_t* t) {
    if (t == NULL) return true;
    return is_tensor_empty(t->base);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return true if the array is at full capacity.
 *
 * Returns true if t is NULL.
 *
 * @code{.c}
 * ldouble_tensor_expect_t r = init_ldouble_array(2, false, heap_allocator());
 * ldouble_tensor_t* arr = r.u.value;
 * push_back_ldouble_tensor(arr, 1.0f);
 * push_back_ldouble_tensor(arr, 2.0f);
 * bool full = is_ldouble_tensor_full(arr);   // true — len == alloc == 2
 * return_ldouble_tensor(arr);
 * @endcode
 */
static inline bool is_ldouble_tensor_full(const ldouble_tensor_t* t) {
    if (t == NULL) return true;
    return is_tensor_full(t->base);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return true if ptr points to a valid element-aligned address
 *        within the live region of the array's data buffer.
 *
 * The pointer must be >= data, < data + len * data_size, and aligned to
 * an element boundary. Returns false if either argument is NULL.
 *
 * @code{.c}
 * ldouble_tensor_expect_t r = init_ldouble_array(4, false, heap_allocator());
 * ldouble_tensor_t* arr = r.u.value;
 * push_back_ldouble_tensor(arr, 10.0f);
 * const ldouble* p = arr->base->data;
 * bool valid = is_ldouble_tensor_ptr(arr, p);   // true — points to element 0
 * return_ldouble_tensor(arr);
 * @endcode
 */
static inline bool is_ldouble_tensor_ptr(const ldouble_tensor_t* t, const long double* ptr) {
    if (t == NULL || ptr == NULL) return false;
    return is_tensor_ptr(t->base, ptr);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return the number of dimensions of the underlying tensor.
 *
 * Always returns 1 for a tensor initialised via init_ldouble_array.
 * Returns 0 if t is NULL.
 *
 * @code{.c}
 * uint8_t ndim = ldouble_tensor_ndim(arr);   // 1
 * @endcode
 */
static inline uint8_t ldouble_tensor_ndim(const ldouble_tensor_t* t) {
    if (t == NULL) return 0u;
    return tensor_ndim(t->base);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return the size of a single dimension.
 *
 * For a 1-D array, dim must be 0. Returns 0 if t is NULL or dim is out
 * of range.
 *
 * @code{.c}
 * ldouble_tensor_expect_t r = init_ldouble_array(8, false, heap_allocator());
 * ldouble_tensor_t* arr = r.u.value;
 * size_t d0 = ldouble_tensor_shape_dim(arr, 0u);   // 8
 * return_ldouble_tensor(arr);
 * @endcode
 */
static inline size_t ldouble_tensor_shape_dim(const ldouble_tensor_t* t, long double dim) {
    if (t == NULL) return 0u;
    return tensor_shape_dim(t->base, dim);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Copy the shape of the tensor into a caller-provided buffer.
 *
 * Copies min(ndim, count) dimension sizes into out. Returns INVALID_ARG
 * if count < ndim (output truncated). Returns NULL_POINTER if t or out
 * is NULL.
 *
 * @code{.c}
 * size_t shape[1];
 * error_code_t err = ldouble_tensor_shape(arr, shape, 1u);
 * // shape[0] now holds the single dimension size
 * @endcode
 */
static inline error_code_t ldouble_tensor_shape(const ldouble_tensor_t* t, size_t* out, long double count) {
    if (t == NULL || out == NULL) return NULL_POINTER;
    return tensor_shape(t->base, out, count);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return a read-only pointer to the internal shape array.
 *
 * The pointer is valid for the lifetime of the tensor and must not be
 * modified or freed. Returns NULL if t is NULL.
 *
 * @code{.c}
 * const size_t* sp = ldouble_tensor_shape_ptr(arr);
 * if (sp) printf("dim0 = %zu\n", sp[0]);
 * @endcode
 */
static inline const size_t* ldouble_tensor_shape_ptr(const ldouble_tensor_t* t) {
    if (t == NULL) return NULL;
    return tensor_shape_ptr(t->base);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return a read-only pointer to the internal strides array.
 *
 * Strides are in bytes. For a contiguous 1-D long double array,
 * strides[0] == 1. The pointer is valid for the lifetime of the tensor
 * and must not be modified or freed. Returns NULL if t is NULL.
 *
 * @code{.c}
 * const size_t* strides = ldouble_tensor_strides_ptr(arr);
 * if (strides) printf("stride0 = %zu\n", strides[0]);   // 1
 * @endcode
 */
static inline const size_t* ldouble_tensor_strides_ptr(const ldouble_tensor_t* t) {
    if (t == NULL) return NULL;
    return tensor_strides_ptr(t->base);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Write a human-readable shape string into a caller-provided buffer.
 *
 * Formats the shape as "(d0)" for a 1-D array. Intended for debugging
 * and logging only. Returns CAPACITY_OVERFLOW if the buffer is too small.
 * Returns NULL_POINTER if t or buf is NULL.
 *
 * @code{.c}
 * char buf[32];
 * error_code_t err = ldouble_tensor_shape_str(arr, buf, sizeof(buf));
 * if (err == NO_ERROR) printf("shape = %s\n", buf);   // e.g. "(8)"
 * @endcode
 */
static inline error_code_t ldouble_tensor_shape_str(const ldouble_tensor_t* t, 
                                                    char* buf, 
                                                    size_t buf_len) {
    if (t == NULL || buf == NULL) return NULL_POINTER;
    return tensor_shape_str(t->base, buf, buf_len);
}
// ================================================================================ 
// ================================================================================ 
// UTILITY OPERATIONS 

/**
 * @brief Reset the array to empty without releasing its allocated buffer.
 *
 * Zeroes all bytes in the data buffer and sets len to 0 if the tensor is an
 * array. The allocated
 * capacity, shape, strides, and mode are preserved. Returns NULL_POINTER
 * if t is NULL.
 *
 * @code{.c}
 * push_back_ldouble_tensor(arr, 1.0f);
 * push_back_ldouble_tensor(arr, 2.0f);
 * clear_ldouble_tensor(arr);
 * size_t n = ldouble_tensor_size(arr);   // 0
 * @endcode
 */
static inline error_code_t clear_ldouble_tensor(ldouble_tensor_t* t) {
    if (t == NULL) return NULL_POINTER;
    return clear_tensor(t->base);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Append all elements of src to the back of dst.
 *
 * Copies src->len elements from src's data buffer into the next available
 * slots in dst's data buffer and increments dst->len accordingly. Both
 * tensors must be in ARRAY_STRUCT mode. If dst is full and growth is true
 * the buffer is reallocated once to cover all of src rather than
 * element-by-element. Returns NULL_POINTER if dst or src is NULL.
 *
 * @code{.c}
 * ldouble_tensor_expect_t r1 = init_ldouble_array(8, false, heap_allocator());
 * ldouble_tensor_expect_t r2 = init_ldouble_array(4, false, heap_allocator());
 * ldouble_tensor_t* dst = r1.u.value;
 * ldouble_tensor_t* src = r2.u.value;
 * push_back_ldouble_tensor(dst, 1.0f);
 * push_back_ldouble_tensor(src, 2.0f);
 * push_back_ldouble_tensor(src, 3.0f);
 * concat_ldouble_tensor_array(dst, src);   // dst = [1, 2, 3]
 * return_ldouble_tensor(dst);
 * return_ldouble_tensor(src);
 * @endcode
 */
static inline error_code_t concat_ldouble_tensor_array(ldouble_tensor_t* dst,
                                                       const ldouble_tensor_t* src) {
    if (dst == NULL || src == NULL) return NULL_POINTER;
    return concat_tensor_array(dst->base, src->base, LDOUBLE_TYPE);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return a new array containing a copy of the elements in src at
 *        positions [start, end).
 *
 * The range is half-open: start is inclusive, end is exclusive. Both must
 * be <= src->len and start must be strictly less than end. The returned
 * array is independent of src — mutations to one do not affect the other.
 * The caller is responsible for calling return_ldouble_tensor on the result.
 *
 * Pass NULL for alloc_v to inherit the allocator from src.
 *
 * @param src     Pointer to the source array. Must not be NULL.
 * @param start   Zero-based index of the first element to include.
 * @param end     Zero-based index one past the last element to include.
 * @param alloc_v Pointer to the allocator vtable. NULL inherits from src.
 *
 * @return ldouble_tensor_expect_t with has_value true on success.
 *
 * @code{.c}
 * // arr = [10, 20, 30, 40, 50]
 * ldouble_tensor_expect_t s = slice_ldouble_tensor_array(arr, 1u, 4u, NULL);
 * if (!s.has_value) { fprintf(stderr, "%s\n", error_to_string(s.u.error)); }
 * ldouble_tensor_t* sl = s.u.value;   // sl = [20, 30, 40]
 * return_ldouble_tensor(sl);
 * @endcode
 */
ldouble_tensor_expect_t slice_ldouble_tensor_array(const ldouble_tensor_t* src,
                                                   size_t start,
                                                   size_t end,
                                                   allocator_vtable_t* alloc_v);
// -------------------------------------------------------------------------------- 

/**
 * @brief Reverse the populated elements of a ldouble_t tensor in place.
 *
 * Reverses the order of all elements in the live region of the tensor's
 * data buffer using a SIMD-accelerated byte-swap routine. The operation
 * is mode-agnostic — for ARRAY_STRUCT tensors it reverses the len
 * populated elements, and for TENSOR_STRUCT tensors it reverses all alloc
 * elements in flat row-major order.
 *
 * The tensor is modified in place. No allocation is performed and the
 * allocator is not consulted.
 *
 * Returns EMPTY rather than NO_ERROR when len < 2 because a zero or
 * single-element sequence has no meaningful reversal. The tensor is
 * left untouched in this case.
 *
 * @param t  Pointer to the target tensor. Must not be NULL.
 *
 * @return NO_ERROR on success, or one of:
 *         - NULL_POINTER if t is NULL
 *         - EMPTY        if t->base->len < 2
 *
 * @code
 * // arr = [1, 2, 3, 4, 5]
 * error_code_t err = reverse_ldouble_tensor(arr);
 * // arr = [5, 4, 3, 2, 1]
 * @endcode
 */
static inline error_code_t reverse_ldouble_tensor(ldouble_tensor_t* t) {
    if (t == NULL) return NULL_POINTER;
    return reverse_tensor(t->base);
}
// -------------------------------------------------------------------------------- 

static int ldouble_cmp(const void* a, const void* b) {
    long double ua = *(const long double*)a;
    long double ub = *(const long double*)b;
    return (ua > ub) - (ua < ub);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Sort the populated elements of a long double tensor in place.
 *
 * Sorts the len elements in the tensor's data buffer using an iterative
 * quicksort with median-of-three pivot selection and an insertion sort
 * fallback for partitions of fewer than 10 elements. The ldouble
 * comparator is supplied internally so the caller only needs to specify
 * the sort direction.
 *
 * The sort operates on the flat element sequence in memory — for an
 * ARRAY_STRUCT tensor this covers only the len populated elements, and
 * for a TENSOR_STRUCT tensor this covers all alloc elements in flat
 * row-major order.
 *
 * @param t    Pointer to the target tensor. Must not be NULL.
 * @param dir  FORWARD for ascending order, REVERSE for descending order.
 *
 * @return NO_ERROR on success, or one of:
 *         - NULL_POINTER if t is NULL
 *         - EMPTY        if t->base->len < 2
 *
 * @code
 * // arr = [3, 1, 4, 1, 5, 9, 2, 6]
 * error_code_t err = sort_ldouble_tensor(arr, FORWARD);
 * // arr = [1, 1, 2, 3, 4, 5, 6, 9]
 *
 * err = sort_ldouble_tensor(arr, REVERSE);
 * // arr = [9, 6, 5, 4, 3, 2, 1, 1]
 * @endcode
 */
static inline error_code_t sort_ldouble_tensor(ldouble_tensor_t* t,
                                               direction_t dir) {
    if (t == NULL) return NULL_POINTER;
    return sort_tensor(t->base, ldouble_cmp, dir);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Search a long double tensor for the first element within
 *        tolerance of a target value.
 *
 * Performs a scalar linear scan of the populated elements in the
 * tensor's data buffer from index 0 to len - 1.  An element matches
 * when fabsl(data[i] - value) <= tolerance.  On the first match,
 * writes the zero-based index of the matching element into *index and
 * returns NO_ERROR.  If no match is found the function returns
 * NOT_FOUND and *index is left unchanged.
 *
 * No SIMD acceleration is available for long double — the size of
 * long double is platform-dependent (80-bit extended precision on
 * x86, 128-bit on AArch64, or 64-bit on MSVC) and no mainstream
 * SIMD ISA provides a corresponding lane type.  The scalar
 * implementation is the reference and the only path for this type.
 *
 * NaN behaviour: fabsl(NaN - value) is NaN, and NaN <= tolerance is
 * false for any finite tolerance, so NaN elements are never matched.
 * Passing tolerance < 0.0L produces no matches since no absolute
 * difference can be less than or equal to a negative number.
 *
 * The search covers only the populated region [0, len) — for
 * ARRAY_STRUCT tensors this is the number of elements pushed so far,
 * and for TENSOR_STRUCT tensors this is alloc (all slots are always
 * live).  When multiple elements are within tolerance the index of
 * the first occurrence is returned.
 *
 * @param t          Pointer to the source tensor. Must not be NULL.
 * @param index      Pointer to a size_t that receives the index of the
 *                   first matching element on success. Must not be NULL.
 *                   Unchanged if no element is within tolerance.
 * @param value      The long double value to search for.
 * @param tolerance  Maximum allowed absolute difference for a match.
 *                   Pass 0.0L for exact equality on non-NaN values.
 *                   Must be >= 0.0L for meaningful results.
 *
 * @return NO_ERROR on success, or one of:
 *         - NULL_POINTER if t or index is NULL
 *         - EMPTY        if t->base->len == 0
 *         - NOT_FOUND    if no element satisfies
 *                        fabsl(data[i] - value) <= tolerance
 *
 * @code{.c}
 * ldouble_tensor_expect_t r = init_ldouble_array(8, false, heap_allocator());
 * ldouble_tensor_t* arr = r.u.value;
 *
 * push_back_ldouble_array(arr, 1.0L);
 * push_back_ldouble_array(arr, 2.0L);
 * push_back_ldouble_array(arr, 3.0L);
 *
 * size_t idx = 0u;
 *
 * // Exact match
 * error_code_t err = ldouble_tensor_lsearch(arr, &idx, 2.0L, 0.0L);
 * // err == NO_ERROR, idx == 1
 *
 * // Tolerance match
 * err = ldouble_tensor_lsearch(arr, &idx, 1.95L, 0.1L);
 * // err == NO_ERROR, idx == 1  (|2.0 - 1.95| == 0.05 <= 0.1)
 *
 * // No match
 * err = ldouble_tensor_lsearch(arr, &idx, 9.9L, 0.01L);
 * // err == NOT_FOUND, idx unchanged
 *
 * return_ldouble_tensor(arr);
 * @endcode
 */
error_code_t ldouble_tensor_lsearch(const ldouble_tensor_t* t,
                                    size_t*                 index,
                                    long double             value,
                                    long double             tolerance);
// -------------------------------------------------------------------------------- 

/**
 * @brief Binary search a sorted long double tensor for an element within
 *        tolerance of a target value.
 *
 * Performs an iterative binary search over the populated elements of
 * the tensor's data buffer to locate the region where elements within
 * tolerance of value would reside, then performs a short linear scan
 * within that region to find the first matching element.
 *
 * The tensor must be sorted in ascending order before calling this
 * function — the result is undefined if the data is unsorted.  Use
 * sort_ldouble_tensor before calling if the sort order is not guaranteed.
 *
 * An element matches when absolute value (data[i] - value) <= tolerance.  The
 * binary search locates the insertion point of (value - tolerance) in
 * O(log n) and then scans forward from that point until an element
 * within tolerance is found or elements exceed (value + tolerance).
 * This scan is O(k) where k is the number of elements within tolerance,
 * which is typically very small.
 *
 * NaN behaviour: if value or any element is NaN the comparison is
 * unordered and that element is never matched.  Passing tolerance < 0.0f
 * produces no matches since no absolute difference can satisfy
 * fabsf(diff) <= negative_number.
 *
 * When duplicates are within tolerance the index of the first such
 * element in the sorted sequence is returned.
 *
 * @param t          Pointer to the source tensor. Must not be NULL.
 *                   Must be sorted in ascending order.
 * @param index      Pointer to a size_t that receives the zero-based
 *                   index of the first matching element on success.
 *                   Must not be NULL. Unchanged if no match is found.
 * @param value      The ldouble value to search for.
 * @param tolerance  Maximum allowed absolute difference for a match.
 *                   Pass 0.0f for exact equality on non-NaN values.
 *                   Must be >= 0.0f for meaningful results.
 *
 * @return NO_ERROR on success, or one of:
 *         - NULL_POINTER if t or index is NULL
 *         - EMPTY        if t->base->len == 0
 *         - NOT_FOUND    if no element satisfies
 *                        fabsf(data[i] - value) <= tolerance
 *
 * @code{.c}
 * ldouble_tensor_expect_t r = init_ldouble_array(8, false, heap_allocator());
 * ldouble_tensor_t* arr = r.u.value;
 *
 * push_back_ldouble_array(arr, 1.0L);
 * push_back_ldouble_array(arr, 2.0L);
 * push_back_ldouble_array(arr, 3.0L);
 * push_back_ldouble_array(arr, 4.0L);
 *
 * sort_ldouble_tensor(arr, FORWARD);
 * // arr = [1.0, 2.0, 3.0, 4.0]
 *
 * size_t idx = 0u;
 *
 * // Exact match
 * error_code_t err = ldouble_tensor_bsearch(arr, &idx, 3.0L, 0.0L);
 * // err == NO_ERROR, idx == 2
 *
 * // Tolerance match
 * err = ldouble_tensor_bsearch(arr, &idx, 2.05L, 0.1L);
 * // err == NO_ERROR, idx == 1  (|2.0 - 2.05| == 0.05 <= 0.1)
 *
 * // No match
 * err = ldouble_tensor_bsearch(arr, &idx, 2.5L, 0.1L);
 * // err == NOT_FOUND, idx unchanged
 *
 * return_ldouble_tensor(arr);
 * @endcode
 */
error_code_t ldouble_tensor_bsearch(const ldouble_tensor_t* t,
                                    size_t*               index,
                                    long double           value,
                                    long double           tolerance);
// -------------------------------------------------------------------------------- 

/**
 * @brief Bracketed binary search of a sorted long double tensor with tolerance.
 *
 * Locates the pair of adjacent indices that bracket value in a sorted
 * ascending tensor.  An element is considered an exact match when
 * fabsl(data[i] - value) <= tolerance.  When an exact match is found
 * lower == upper == index of the first matching element in sorted order.
 * When no exact match exists but value lies within the range of the
 * array, lower and upper are the indices of the largest element below
 * value and the smallest element above value respectively.
 *
 * The tensor must be sorted in ascending order before calling this
 * function — the result is undefined if the data is unsorted.
 *
 * Since no SIMD acceleration is available for long double the search
 * is performed entirely in scalar code.  The tolerance widens the
 * out-of-range checks in the same way as the float and double versions:
 * value is considered below range only when value < data[0] - tolerance,
 * and above range only when value > data[len-1] + tolerance.
 *
 * When multiple elements are within tolerance the left-scan ensures
 * lower == upper always points to the first (lowest index) match in
 * the sorted sequence.
 *
 * On x86 platforms long double is 80-bit extended precision, giving
 * approximately 18-19 significant decimal digits.  The tolerance
 * comparison is performed at full long double precision throughout —
 * no narrowing to double occurs at any point.
 *
 * NaN behaviour: a NaN value is rejected immediately with DOMAIN_ERROR
 * before any comparison is performed, since NaN comparisons are
 * unordered under IEEE 754 and would produce undefined bracket indices
 * if allowed through.
 *
 * @param t          Pointer to the source tensor. Must not be NULL.
 *                   Must be sorted in ascending order.
 * @param value      The long double value to bracket.
 * @param tolerance  Maximum absolute difference for an exact match.
 *                   Pass 0.0L for exact bit-pattern equality on non-NaN
 *                   values.  Negative tolerance produces no exact matches
 *                   and falls through to the bracket path.
 *
 * @return bracket_expect_t:
 *         - has_value true  → exact match or bracket found, u.value
 *                             holds lower and upper indices.
 *                             lower == upper on an exact match.
 *         - has_value false → u.error is one of:
 *             NULL_POINTER  if t is NULL
 *             EMPTY         if t->base->len == 0
 *             DOMAIN_ERROR  if value is NaN
 *             BELOW_RANGE   if value < data[0] - tolerance
 *             ABOVE_RANGE   if value > data[len-1] + tolerance
 *
 * @code{.c}
 * // arr = [-3.0L, -1.0L, 0.0L, 1.0L, 3.0L]
 * bracket_expect_t r;
 *
 * // Exact match within tolerance
 * r = ldouble_tensor_bbsearch(arr, 0.05L, 0.1L);
 * // r.has_value == true, r.u.value.lower == 2, r.u.value.upper == 2
 *
 * // Bracketed
 * r = ldouble_tensor_bbsearch(arr, 0.5L, 0.1L);
 * // r.has_value == true, r.u.value.lower == 2, r.u.value.upper == 3
 * // data[2]==0.0L <= 0.5L <= data[3]==1.0L
 *
 * // Above range
 * r = ldouble_tensor_bbsearch(arr, 4.0L, 0.1L);
 * // r.has_value == false, r.u.error == ABOVE_RANGE
 *
 * // NaN rejected
 * r = ldouble_tensor_bbsearch(arr, (long double)NAN, 0.1L);
 * // r.has_value == false, r.u.error == DOMAIN_ERROR
 *
 * return_ldouble_tensor(arr);
 * @endcode
 */
bracket_expect_t ldouble_tensor_bbsearch(const ldouble_tensor_t* t,
                                         long double             value,
                                         long double             tolerance);
// -------------------------------------------------------------------------------- 

/**
 * @brief Compare two long double tensors for equality within a tolerance.
 *
 * Compares the populated data buffers of two long double tensors element
 * by element using a scalar absolute-difference check.  Element i is
 * considered equal when fabsl(one[i] - two[i]) <= tolerance.  All
 * elements must satisfy this condition for the function to return true.
 *
 * The comparison is always performed on the live region [0, len) — for
 * ARRAY_STRUCT tensors this is the number of populated elements and for
 * TENSOR_STRUCT tensors this is alloc (all slots are always live).
 *
 * No SIMD acceleration is available for long double — the size of long
 * double is platform-dependent (80-bit extended precision on x86,
 * 128-bit on AArch64, or 64-bit on MSVC) and no mainstream SIMD ISA
 * provides a corresponding lane type.  The comparison is performed
 * entirely in scalar code at full long double precision throughout —
 * no narrowing to double occurs at any point.
 *
 * The meta flag controls whether structural metadata is included in
 * the comparison in addition to the element-wise tolerance check:
 *
 *   meta == false:
 *     Only ndim and the data buffer contents are compared within
 *     tolerance.  Two tensors are considered equal if they have the
 *     same number of dimensions and every element satisfies the
 *     tolerance condition.
 *
 *   meta == true:
 *     In addition to the checks above, shape, alloc, mode, and growth
 *     must all match exactly.
 *
 * The allocator vtable is never compared.
 *
 * NaN behaviour: if any element in either tensor is NaN then
 * one[i] - two[i] is NaN, and the portable NaN test diff != diff
 * fires, returning false immediately regardless of tolerance.  Passing
 * tolerance < 0.0L produces no matches since no absolute difference
 * satisfies fabsl(diff) <= negative_number.
 *
 * @param one        Pointer to the first tensor.  Must not be NULL.
 * @param two        Pointer to the second tensor.  Must not be NULL.
 * @param tolerance  Maximum allowed absolute difference per element.
 *                   Pass 0.0L for exact bit-pattern equality on non-NaN
 *                   values.
 * @param meta       If true, include shape, alloc, mode, and growth in
 *                   the comparison.  If false, compare only ndim and
 *                   element values within tolerance.
 *
 * @return true  if all elements are within tolerance and all checked
 *               metadata matches, or if one and two are the same pointer.
 * @return false if either pointer is NULL, either base data pointer is
 *               NULL, lengths differ, ndim differs, any element exceeds
 *               tolerance, or any checked metadata field differs.
 *
 * @code{.c}
 * ldouble_tensor_t* a = init_ldouble_array(4, false, heap_allocator()).u.value;
 * ldouble_tensor_t* b = init_ldouble_array(4, false, heap_allocator()).u.value;
 *
 * push_back_ldouble_array(a, 1.0L);
 * push_back_ldouble_array(a, 2.0L);
 * push_back_ldouble_array(b, 1.001L);
 * push_back_ldouble_array(b, 2.001L);
 *
 * // Within tolerance
 * bool eq = ldouble_tensors_equal(a, b, 0.01L, false);   // true
 *
 * // Outside tolerance
 * eq = ldouble_tensors_equal(a, b, 0.0001L, false);       // false
 *
 * return_ldouble_tensor(a);
 * return_ldouble_tensor(b);
 * @endcode
 */
bool ldouble_tensors_equal(const ldouble_tensor_t* one,
                           const ldouble_tensor_t* two,
                           long double             tolerance,
                           bool                    meta);
// -------------------------------------------------------------------------------- 

/**
 * @brief Find the minimum element in a long double tensor.
 *
 * Scans all len populated elements and writes the smallest value into
 * the caller-provided output.  Uses a scalar loop on all platforms —
 * no SIMD instructions exist for long double (x86 uses 80-bit extended
 * precision; AArch64 uses 128-bit IEEE quad or 64-bit double, depending
 * on the ABI — none fit standard SIMD lanes).
 *
 * NaN semantics — propagate:
 *   If any element is NaN, the result written to *value is NaN and the
 *   function returns NO_ERROR.  Callers can use isnan(*value) to detect
 *   this case.
 *
 * IEEE 754 special values:
 *   - -INFINITY is handled correctly and triggers an early exit.
 *   - +INFINITY is treated as a normal large value.
 *   - -0.0 and +0.0 compare equal per IEEE 754; either may be returned.
 *
 * Works on both TENSOR_STRUCT and ARRAY_STRUCT modes — the scan always
 * covers exactly t->base->len elements.
 *
 * @param t      Pointer to the source ldouble tensor. Must not be NULL.
 * @param value  Pointer to a long double to receive the minimum value.
 *               Must not be NULL.  May be NaN if any element was NaN.
 *
 * @return NO_ERROR on success (including NaN propagation), or one of:
 *         - NULL_POINTER  if t, t->base, or value is NULL
 *         - EMPTY         if t->base->data is NULL or t->base->len == 0
 *
 * @code{.c}
 * long double min_val;
 * error_code_t err = min_ldouble_tensor(arr, &min_val);
 * if (err != NO_ERROR) {
 *     fprintf(stderr, "%s\n", error_to_string(err));
 * } else if (isnan(min_val)) {
 *     printf("Tensor contains NaN\n");
 * } else {
 *     printf("Minimum: %Lg\n", min_val);
 * }
 * @endcode
 */
error_code_t min_ldouble_tensor(const ldouble_tensor_t* t, long double* value);
// --------------------------------------------------------------------------------

/**
 * @brief Computes the maximum value of a long double tensor.
 *
 * Searches all populated elements of the tensor and returns the
 * largest extended-precision floating-point value through the
 * output pointer.
 *
 * This function supports both ARRAY_STRUCT and TENSOR_STRUCT modes.
 * For multidimensional tensors, the maximum is computed across all
 * elements regardless of the dimensionality or shape of the tensor.
 * For dynamically allocated arrays, only populated elements are
 * considered, not unused allocated capacity.
 *
 * Unlike the maximum functions for other numeric tensor types,
 * this function utilizes a scalar implementation rather than
 * architecture-specific SIMD instructions. All comparisons are
 * performed using the native long double data type without
 * conversion to a lower-precision floating-point representation.
 *
 * NaN (Not a Number) values are ignored when computing the maximum.
 * If all populated elements are NaN, negative infinity (-INFINITY)
 * is returned with a status of NO_ERROR.
 *
 * Positive and negative infinity are treated as valid floating-point
 * values. The function terminates early if positive infinity
 * (INFINITY) is encountered, since no larger value can be represented.
 *
 * When positive and negative zero are both present and zero is the
 * maximum value, positive zero is returned. If negative zero is the
 * maximum value and positive zero is not present, negative zero
 * is returned.
 *
 * The tensor is not modified, and no additional memory is allocated.
 * The initial value of the output variable does not influence the
 * result. If an error occurs, the output variable remains unchanged.
 *
 * @param[in] t Pointer to the long double tensor to be evaluated.
 * @param[out] value Pointer to a long double variable in which the
 *                   maximum value will be stored.
 *
 * @return error_code_t indicating the status of the operation.
 *
 * @retval NO_ERROR The maximum value was successfully computed.
 * @retval NULL_POINTER The tensor pointer, underlying base tensor
 *                      pointer, or output pointer is NULL.
 * @retval EMPTY The tensor contains no populated elements or its
 *               underlying data pointer is NULL.
 *
 * @note The maximum is computed using native long double floating-point
 *       comparisons over the range -INFINITY to INFINITY.
 * @note The precision, numerical range, and storage size of long double
 *       are dependent on the target architecture and compiler ABI.
 * @note No architecture-specific SIMD instructions are explicitly used
 *       by this implementation.
 * @note NaN values are ignored. A tensor containing exclusively NaN
 *       values returns -INFINITY rather than an error.
 * @note Positive zero takes precedence over negative zero when
 *       both are present and zero is the maximum value.
 * @note The output pointer must not alias the tensor's data storage.
 * @note This function does not modify errno.
 * @note Floating-point exception flags may be raised when processing
 *       signaling NaN values.
 *
 * @warning Compiler optimizations that disregard NaN, infinity,
 *          or signed-zero semantics, such as -ffast-math and -Ofast,
 *          may produce results inconsistent with this specification.
 * @warning Subnormal value handling depends on the target architecture
 *          and the active floating-point environment.
 *
 * @par Time Complexity
 * O(n), where n is the number of populated elements in the tensor.
 * The best-case time complexity is O(1) when the first element
 * contains positive infinity.
 *
 * @par Space Complexity
 * O(1), since no additional dynamic memory is allocated.
 *
 * @par Example
 * @code
 * #include <math.h>
 * #include <stdio.h>
 *
 * allocator_vtable_t alloc = heap_allocator();
 * ldouble_tensor_expect_t result = init_ldouble_array(6u, false, alloc);
 *
 * if (result.has_value) {
 *     ldouble_tensor_t* arr = result.u.value;
 *
 *     push_back_ldouble_array(arr, -15.125L);
 *     push_back_ldouble_array(arr, -10.0625L);
 *     push_back_ldouble_array(arr, NAN);
 *     push_back_ldouble_array(arr, -80.75L);
 *     push_back_ldouble_array(arr, -5.03125L);
 *     push_back_ldouble_array(arr, -7.25L);
 *
 *     long double max_val;
 *
 *     if (max_ldouble_tensor(arr, &max_val) == NO_ERROR) {
 *         printf("Maximum: %.5Lf\n", max_val);
 *     }
 *
 *     return_ldouble_tensor(arr);
 * }
 *
 * // Expected output: Maximum: -5.03125
 * @endcode
 *
 * @see min_ldouble_tensor
 */
error_code_t max_ldouble_tensor(const ldouble_tensor_t* t,
                               long double* value);
// -------------------------------------------------------------------------------- 

/**
 * @brief Computes the sum of all elements in a long double
 *        floating-point tensor.
 *
 * Computes the arithmetic sum of all elements in the specified
 * tensor using native long double floating-point arithmetic.
 *
 * Elements are accumulated sequentially in their logical storage
 * order using a scalar implementation. No architecture-specific
 * SIMD instructions are utilized.
 *
 * All accumulation operations utilize the long double data type
 * without explicit conversion to a different floating-point
 * precision. This preserves the arithmetic precision associated
 * with the requested data type and target architecture.
 *
 * Numerical overflow detection is performed during each addition
 * operation. Numerical overflow is detected when the addition of
 * two finite floating-point operands produces positive or negative
 * infinity.
 *
 * If numerical overflow is detected, the operation terminates
 * immediately and returns NUMERIC_OVERFLOW without modifying the
 * caller's output variable.
 *
 * Unlike integer summation, floating-point summation is subject
 * to rounding errors and is not associative. Consequently, the
 * computed result may be affected by the order in which elements
 * are accumulated, cancellation, and loss of significance.
 *
 * @param[in] t Pointer to the long double floating-point tensor
 *              whose elements are to be summed.
 * @param[out] value Pointer to a long double variable in which
 *                   the computed sum will be stored upon
 *                   successful completion.
 *
 * @return error_code_t Status code indicating the result of
 *         the operation.
 *
 * @retval NO_ERROR The summation operation completed successfully
 *                  and the result was stored in the variable
 *                  referenced by value. The result may be finite,
 *                  infinite, or NaN according to the supplied
 *                  tensor elements and floating-point arithmetic.
 * @retval NULL_POINTER A required pointer is NULL.
 * @retval EMPTY The tensor contains no accessible elements.
 * @retval NUMERIC_OVERFLOW An addition of two finite floating-point
 *                          operands produced positive or negative
 *                          infinity during accumulation.
 *
 * @par Error Conditions
 * The function returns the following error codes under the
 * specified conditions:
 *
 * - NULL_POINTER:
 *   - The tensor pointer (t) is NULL.
 *   - The output pointer (value) is NULL.
 *   - The underlying base tensor pointer (t->base) is NULL.
 *
 * - EMPTY:
 *   - The underlying data pointer (t->base->data) is NULL.
 *   - The tensor length (t->base->len) is zero.
 *
 * - NUMERIC_OVERFLOW:
 *   - Positive numerical overflow occurs during accumulation.
 *   - Negative numerical overflow occurs during accumulation.
 *
 * @par Floating-Point Special Values
 * Infinity and NaN supplied as tensor elements are supported
 * according to the floating-point semantics of the target
 * architecture.
 *
 * Provided that no finite arithmetic overflow is detected during
 * the operation, the following behavior applies under IEEE 754
 * floating-point arithmetic:
 *
 * - Positive infinity combined with finite values produces
 *   positive infinity.
 * - Negative infinity combined with finite values produces
 *   negative infinity.
 * - Positive infinity combined with negative infinity
 *   produces NaN.
 * - NaN propagates through the summation operation.
 * - Arithmetic underflow does not independently constitute
 *   an error.
 * - Subnormal results are permitted, subject to the floating-point
 *   environment and target architecture.
 *
 * Infinity explicitly supplied as a tensor element does not
 * independently constitute numerical overflow.
 *
 * @par Numerical Precision
 * All arithmetic is expressed using the long double data type.
 * No explicit conversions to float, double, or alternative
 * extended-precision data types are performed.
 *
 * The implementation does not utilize compensated summation,
 * arbitrary-precision accumulators, or exact mathematical
 * accumulation.
 *
 * Consequently, the computed result may be affected by rounding
 * errors, cancellation, and loss of significance.
 *
 * Elements are accumulated sequentially in their logical storage
 * order, beginning with the first element and continuing through
 * the final element unless numerical overflow is detected.
 *
 * Unlike SIMD-accelerated summation implementations, the
 * accumulation order does not depend on the width of a SIMD
 * register.
 *
 * Bit-for-bit numerical equivalence between platforms with
 * different long double representations, floating-point
 * environments, or compiler configurations is not guaranteed.
 *
 * @par Numerical Overflow Behavior
 * Numerical overflow is detected during the arithmetic operations
 * actually performed by the implementation rather than by
 * evaluating the final exact mathematical sum.
 *
 * An intermediate arithmetic operation may overflow even when
 * the final exact mathematical sum would be representable by
 * the long double data type.
 *
 * Subsequent elements are not processed after numerical overflow
 * has been detected. Therefore, subsequent positive or negative
 * elements cannot cancel a previously detected overflow.
 *
 * A mathematical result slightly outside the finite long double
 * range may round to LDBL_MAX or -LDBL_MAX without producing
 * infinity. Such a result does not constitute detected numerical
 * overflow under this implementation.
 *
 * @par Floating-Point Environment Requirements
 * The numerical behavior and overflow detection described by
 * this function assume the following conditions:
 *
 * - Floating-point arithmetic supports IEEE 754-compatible
 *   infinity and NaN semantics.
 * - Round-to-nearest, ties-to-even floating-point rounding mode.
 * - Floating-point exception traps are disabled.
 * - Compiler optimizations preserve NaN and infinity semantics.
 * - Compiler optimizations do not introduce uncontrolled
 *   reassociation of floating-point arithmetic.
 * - The compiler and target architecture preserve the intended
 *   long double arithmetic precision.
 *
 * Compiler options such as -ffast-math, -ffinite-math-only,
 * and -Ofast may invalidate numerical overflow detection
 * and special-value handling.
 *
 * Directed rounding modes may cause overflowing arithmetic
 * operations to produce finite saturated results rather than
 * infinity. Detection of such overflow is not guaranteed.
 *
 * Processor-specific flush-to-zero and denormals-are-zero modes,
 * where applicable, may affect the processing of subnormal
 * floating-point values.
 *
 * This function does not modify the floating-point rounding mode,
 * configure floating-point exception traps, or clear and restore
 * floating-point exception status flags.
 *
 * @par Architecture Compatibility
 * The C standard does not prescribe a specific binary
 * representation, storage size, significand precision, or
 * exponent range for the long double data type.
 *
 * Depending on the target architecture, compiler, and application
 * binary interface, long double may be represented using:
 *
 * - IEEE 754 binary64 floating-point representation.
 * - x87 80-bit extended-precision floating-point representation.
 * - IEEE 754 binary128 floating-point representation.
 * - Other implementation-defined floating-point representations.
 *
 * The implementation does not assume a specific long double
 * representation or require long double to provide greater
 * precision or range than double.
 *
 * Numerical characteristics of the long double data type are
 * determined by the target implementation and may be evaluated
 * using the following standard C macros defined in <float.h>:
 *
 * - FLT_RADIX
 * - LDBL_MANT_DIG
 * - LDBL_DIG
 * - LDBL_DECIMAL_DIG
 * - LDBL_EPSILON
 * - LDBL_MAX
 * - LDBL_MIN
 * - LDBL_TRUE_MIN
 * - LDBL_MAX_EXP
 * - LDBL_MIN_EXP
 * - FLT_EVAL_METHOD
 *
 * No architecture-specific SIMD instructions, compiler-specific
 * floating-point data types, or compiler-specific arithmetic
 * intrinsics are required.
 *
 * Hardware-accelerated or software-emulated long double arithmetic
 * may be utilized by the compiler depending on the capabilities
 * of the target architecture.
 *
 * @note The input tensor is not modified by this operation,
 *       provided the output variable does not alias tensor storage.
 * @note If an error is returned, the variable referenced by value
 *       remains unchanged, provided value is a valid pointer.
 * @note A computed result equal to LDBL_MAX or -LDBL_MAX is valid
 *       and does not constitute numerical overflow.
 * @note A non-empty tensor containing only zero-valued elements
 *       successfully returns a numerical sum of zero.
 * @note The sign of a zero-valued result is not guaranteed.
 * @note Numerical overflow is reported rather than returning
 *       an infinity generated by the addition of finite operands.
 * @note Only elements within the logical length of the tensor
 *       are included in the summation. Unused allocated capacity
 *       is ignored.
 * @note Elements are accumulated sequentially using native
 *       long double arithmetic.
 * @note The implementation does not require long double to
 *       provide greater precision than double.
 * @note No explicit floating-point precision conversions
 *       are performed.
 * @note No architecture-specific SIMD instructions are utilized.
 * @note This function does not allocate or deallocate dynamic
 *       memory.
 * @note This function does not utilize auxiliary arrays,
 *       variable-length arrays, or recursion.
 *
 * @par Time Complexity
 * O(n), where n is the number of elements in the tensor.
 *
 * Each tensor element is processed once using scalar long double
 * arithmetic. The operation may terminate before processing all
 * tensor elements if numerical overflow is detected.
 *
 * Actual execution time depends on the target architecture and
 * whether long double arithmetic is implemented using hardware
 * instructions or software-emulated arithmetic.
 *
 * @par Space Complexity
 * O(1), as the amount of auxiliary storage is independent of
 * the number of elements in the tensor.
 *
 * The implementation requires only a constant number of scalar
 * variables for accumulation, numerical overflow detection,
 * and iteration through the tensor.
 *
 * @par Example
 * @code{.c}
 * #include <stdio.h>
 * #include "c_ldouble.h"
 *
 * ldouble_tensor_t* t = _make_ldouble_array(8u, false);
 *
 * if (t != NULL) {
 *     push_back_ldouble_array(t, 10.0L);
 *     push_back_ldouble_array(t, -5.0L);
 *     push_back_ldouble_array(t, 2.5L);
 *     push_back_ldouble_array(t, -1.0L);
 *
 *     long double value = 0.0L;
 *
 *     error_code_t err = sum_ldouble_tensor(t, &value);
 *
 *     if (err == NO_ERROR) {
 *         printf("Sum: %.2Lf\n", value);
 *     } else if (err == NUMERIC_OVERFLOW) {
 *         printf("Numerical overflow detected.\n");
 *     } else {
 *         printf("Unable to compute tensor sum.\n");
 *     }
 *
 *     return_ldouble_tensor(t);
 * }
 * @endcode
 *
 * Expected output:
 * @code{.unparsed}
 * Sum: 6.50
 * @endcode
 *
 * @par Numerical Overflow Example
 * @code{.c}
 * #include <float.h>
 *
 * ldouble_tensor_t* t = _make_ldouble_array(4u, false);
 *
 * if (t != NULL) {
 *     push_back_ldouble_array(t, LDBL_MAX);
 *     push_back_ldouble_array(t, LDBL_MAX);
 *
 *     long double value = 123.0L;
 *
 *     error_code_t err = sum_ldouble_tensor(t, &value);
 *
 *     if (err == NUMERIC_OVERFLOW) {
 *         // value remains equal to 123.0L.
 *     }
 *
 *     return_ldouble_tensor(t);
 * }
 * @endcode
 *
 * @par Floating-Point Infinity Example
 * @code{.c}
 * #include <math.h>
 *
 * ldouble_tensor_t* t = _make_ldouble_array(4u, false);
 *
 * if (t != NULL) {
 *     push_back_ldouble_array(t, (long double)INFINITY);
 *     push_back_ldouble_array(t, 10.0L);
 *
 *     long double value = 0.0L;
 *
 *     error_code_t err = sum_ldouble_tensor(t, &value);
 *
 *     if (err == NO_ERROR) {
 *         // value is positive infinity.
 *     }
 *
 *     return_ldouble_tensor(t);
 * }
 * @endcode
 *
 * @par Intermediate Overflow Example
 * @code{.c}
 * #include <float.h>
 *
 * ldouble_tensor_t* t = _make_ldouble_array(4u, false);
 *
 * if (t != NULL) {
 *     push_back_ldouble_array(t, LDBL_MAX);
 *     push_back_ldouble_array(t, LDBL_MAX);
 *     push_back_ldouble_array(t, -LDBL_MAX);
 *
 *     long double value = 123.0L;
 *
 *     error_code_t err = sum_ldouble_tensor(t, &value);
 *
 *     if (err == NUMERIC_OVERFLOW) {
 *         // The second addition overflowed.
 *         // The third element was not processed.
 *         // value remains equal to 123.0L.
 *     }
 *
 *     return_ldouble_tensor(t);
 * }
 * @endcode
 *
 * Although the exact mathematical sum of the elements in the
 * preceding example is LDBL_MAX, the intermediate addition
 * produces numerical overflow under the documented
 * floating-point environment.
 *
 * @par Numerical Boundary Behavior
 * The following examples assume the documented floating-point
 * environment.
 *
 * | Tensor Elements                | Return Code      | Result     |
 * |--------------------------------|------------------|------------|
 * | 1.0L, 2.0L, 3.0L              | NO_ERROR         | 6.0L       |
 * | -1.0L, -2.0L, -3.0L           | NO_ERROR         | -6.0L      |
 * | 1.0L, -1.0L                   | NO_ERROR         | Zero       |
 * | 0.0L, 0.0L, 0.0L              | NO_ERROR         | Zero       |
 * | LDBL_MAX                       | NO_ERROR         | LDBL_MAX   |
 * | -LDBL_MAX                      | NO_ERROR         | -LDBL_MAX  |
 * | LDBL_MAX, 0.0L                 | NO_ERROR         | LDBL_MAX   |
 * | LDBL_MAX, 1.0L                 | NO_ERROR         | LDBL_MAX   |
 * | LDBL_MAX, -LDBL_MAX            | NO_ERROR         | Zero       |
 * | LDBL_MAX, LDBL_MAX             | NUMERIC_OVERFLOW | Unchanged  |
 * | -LDBL_MAX, -LDBL_MAX           | NUMERIC_OVERFLOW | Unchanged  |
 * | LDBL_MAX, LDBL_MAX, -LDBL_MAX  | NUMERIC_OVERFLOW | Unchanged  |
 * | LDBL_MAX, -LDBL_MAX, LDBL_MAX  | NO_ERROR         | LDBL_MAX   |
 * | LDBL_MIN, LDBL_MIN             | NO_ERROR         | 2*LDBL_MIN |
 * | INFINITY, 1.0L                 | NO_ERROR         | INFINITY   |
 * | -INFINITY, 1.0L                | NO_ERROR         | -INFINITY  |
 * | INFINITY, INFINITY             | NO_ERROR         | INFINITY   |
 * | -INFINITY, -INFINITY           | NO_ERROR         | -INFINITY  |
 * | INFINITY, -INFINITY            | NO_ERROR         | NaN        |
 * | NAN, 1.0L                      | NO_ERROR         | NaN        |
 *
 * @see min_ldouble_tensor
 * @see max_ldouble_tensor
 * @see sum_float_tensor
 * @see sum_double_tensor
 * @see push_back_ldouble_array
 * @see return_ldouble_tensor
 */
error_code_t sum_ldouble_tensor(const ldouble_tensor_t* t,
                                long double* value);
// -------------------------------------------------------------------------------- 

/**
 * @brief Computes the arithmetic mean of all elements in a
 *        long double floating-point tensor.
 *
 * Computes the arithmetic mean of the elements in the specified
 * tensor by dividing the sum of all elements by the logical
 * number of elements in the tensor.
 *
 * The summation operation is performed using sum_ldouble_tensor(),
 * which accumulates tensor elements sequentially in their
 * logical storage order using scalar arithmetic.
 *
 * All arithmetic is expressed using the native long double
 * data type. No explicit conversion to a different
 * floating-point precision is performed.
 *
 * @param[in] t Pointer to the long double tensor whose arithmetic
 *              mean is to be computed.
 * @param[out] value Pointer to a long double variable in which
 *                   the computed arithmetic mean will be stored
 *                   upon successful completion.
 *
 * @return error_code_t Status code indicating the result of
 *         the operation.
 *
 * @retval NO_ERROR The arithmetic mean was successfully computed
 *                  and stored in the variable referenced by value.
 * @retval NULL_POINTER A required pointer is NULL.
 * @retval EMPTY The tensor contains no accessible elements.
 * @retval NUMERIC_OVERFLOW Numerical overflow was detected during
 *                          the underlying summation operation.
 *
 * @par Mathematical Definition
 * The arithmetic mean is defined as:
 *
 * @f[
 *     \bar{x} = \frac{1}{n}\sum_{i=0}^{n-1} x_i
 * @f]
 *
 * where:
 *
 * - @f$ \bar{x} @f$ is the arithmetic mean.
 * - @f$ n @f$ is the logical number of tensor elements.
 * - @f$ x_i @f$ is the tensor element at index i.
 *
 * @par Error Conditions
 * The function returns the following error codes under the
 * specified conditions:
 *
 * - NULL_POINTER:
 *   - The tensor pointer (t) is NULL.
 *   - The output pointer (value) is NULL.
 *   - The underlying base tensor pointer (t->base) is NULL.
 *
 * - EMPTY:
 *   - The underlying data pointer (t->base->data) is NULL.
 *   - The tensor length (t->base->len) is zero.
 *
 * - NUMERIC_OVERFLOW:
 *   - Numerical overflow is detected by sum_ldouble_tensor()
 *     during the accumulation of tensor elements.
 *
 * Errors returned by sum_ldouble_tensor() are propagated directly
 * to the caller without modifying the output variable.
 *
 * @par Numerical Precision
 * The summation and division operations utilize native long
 * double arithmetic without explicit conversion to a higher-
 * or lower-precision floating-point data type.
 *
 * Floating-point summation is not associative. Consequently,
 * the computed arithmetic mean may be affected by rounding
 * errors, cancellation, loss of significance, and the order
 * in which tensor elements are accumulated.
 *
 * Unlike SIMD-accelerated summation implementations, tensor
 * elements are accumulated sequentially in their logical
 * storage order.
 *
 * The accumulation order does not depend on the width of a
 * SIMD register.
 *
 * The logical tensor length is explicitly converted from size_t
 * to long double before performing the division.
 *
 * For binary floating-point representations, integer tensor
 * lengths greater than:
 *
 * @f[
 *     2^{\mathrm{LDBL\_MANT\_DIG}}
 * @f]
 *
 * may not be exactly representable as long double values.
 * Consequently, conversion of the tensor length may introduce
 * additional rounding error into the computed arithmetic mean.
 *
 * The numerical precision and exponent range of long double
 * are determined by the target implementation.
 *
 * Bit-for-bit numerical equivalence between platforms with
 * different long double representations, floating-point
 * environments, or compiler configurations is not guaranteed.
 *
 * No compensated summation, extended-precision accumulation
 * beyond the native long double data type, or overflow-resistant
 * averaging algorithm is utilized.
 *
 * @par Numerical Overflow Behavior
 * Numerical overflow detection is inherited from
 * sum_ldouble_tensor().
 *
 * An intermediate summation operation may overflow even when
 * the final exact mathematical arithmetic mean would be
 * representable by the long double data type.
 *
 * For example, a tensor containing two elements equal to
 * LDBL_MAX has a mathematical arithmetic mean of LDBL_MAX.
 * However, summing the two elements produces numerical overflow
 * under the documented floating-point environment.
 *
 * In this situation, the function returns NUMERIC_OVERFLOW
 * without performing the division and without modifying the
 * caller's output variable.
 *
 * Subsequent elements cannot cancel an intermediate numerical
 * overflow previously detected by sum_ldouble_tensor().
 *
 * @warning This function does not guarantee successful
 *          computation of every mathematically representable
 *          arithmetic mean. The underlying summation must
 *          complete successfully before division is performed.
 *
 * @par Floating-Point Special Values
 * Provided that no numerical overflow is detected during
 * summation, the following behavior applies under IEEE 754
 * floating-point arithmetic:
 *
 * - Positive infinity produces a positive infinite mean.
 * - Negative infinity produces a negative infinite mean.
 * - Positive and negative infinity in the same tensor produce
 *   a NaN result.
 * - NaN supplied as a tensor element propagates to the result.
 * - Arithmetic underflow does not independently constitute
 *   an error.
 * - Subnormal results are permitted, subject to the target
 *   floating-point environment.
 *
 * Infinity explicitly supplied as a tensor element does not
 * independently constitute numerical overflow.
 *
 * @par Floating-Point Environment Requirements
 * The numerical behavior described by this function assumes
 * the same floating-point environment requirements documented
 * by sum_ldouble_tensor(), including:
 *
 * - IEEE 754-compatible infinity and NaN semantics.
 * - Round-to-nearest, ties-to-even rounding mode.
 * - Disabled floating-point exception traps.
 * - Compiler optimizations that preserve NaN and infinity
 *   semantics.
 * - Compiler optimizations that do not introduce uncontrolled
 *   reassociation of floating-point arithmetic.
 * - Compiler and target architecture configurations that
 *   preserve the intended long double arithmetic precision.
 *
 * Compiler options such as -ffast-math, -ffinite-math-only,
 * and -Ofast may invalidate numerical overflow detection
 * and special-value handling.
 *
 * Processor-specific flush-to-zero and denormals-are-zero
 * modes, where applicable, may affect subnormal inputs
 * and results.
 *
 * Floating-point exception status flags are not cleared
 * or restored by this function.
 *
 * @par Architecture Compatibility
 * The C standard does not prescribe a specific binary
 * representation, storage size, significand precision, or
 * exponent range for the long double data type.
 *
 * Depending on the target architecture, compiler, and
 * application binary interface, long double may be represented
 * using:
 *
 * - IEEE 754 binary64 floating-point representation.
 * - x87 80-bit extended-precision floating-point representation.
 * - IEEE 754 binary128 floating-point representation.
 * - Other implementation-defined floating-point representations.
 *
 * This implementation does not assume a specific long double
 * representation or require long double to provide greater
 * precision or range than double.
 *
 * Both the summation and division operations utilize scalar
 * long double arithmetic.
 *
 * No architecture-specific SIMD instructions, compiler-specific
 * floating-point data types, or compiler-specific arithmetic
 * intrinsics are required.
 *
 * Hardware-accelerated or software-emulated long double
 * arithmetic may be utilized by the compiler depending on
 * the capabilities of the target architecture.
 *
 * @note The input tensor is not modified by this operation,
 *       provided the output variable does not alias tensor
 *       storage.
 * @note If an error is returned, the variable referenced by
 *       value remains unchanged, provided value is a valid
 *       pointer.
 * @note A non-empty tensor containing a single finite element
 *       returns that element as its arithmetic mean, subject
 *       to the floating-point environment.
 * @note A non-empty tensor containing only zero-valued
 *       elements returns an arithmetic mean of zero.
 * @note The sign of a zero-valued result is not guaranteed.
 * @note Only elements within the logical length of the tensor
 *       are included. Unused allocated capacity is ignored.
 * @note Division by zero is prevented by the validation
 *       performed by sum_ldouble_tensor().
 * @note Conversion of the tensor length to long double may
 *       introduce rounding error for sufficiently large tensors.
 * @note The implementation does not require long double to
 *       provide greater precision than double.
 * @note No additional traversal of the tensor is performed
 *       after summation.
 * @note This function does not allocate or deallocate dynamic
 *       memory.
 * @note This function does not utilize auxiliary arrays,
 *       variable-length arrays, or recursion.
 *
 * @par Time Complexity
 * O(n), where n is the number of elements in the tensor.
 *
 * The computational complexity is dominated by the underlying
 * sequential summation operation. Only one additional scalar
 * division is required after successful summation.
 *
 * Actual execution time depends on the target architecture
 * and whether long double arithmetic is implemented using
 * hardware instructions or software-emulated arithmetic.
 *
 * @par Space Complexity
 * O(1), as auxiliary storage requirements are independent
 * of the number of tensor elements.
 *
 * @par Example
 * @code{.c}
 * #include <stdio.h>
 * #include "c_ldouble.h"
 *
 * ldouble_tensor_t* t = _make_ldouble_array(8u, false);
 *
 * if (t != NULL) {
 *     push_back_ldouble_array(t, 10.0L);
 *     push_back_ldouble_array(t, 20.0L);
 *     push_back_ldouble_array(t, 30.0L);
 *     push_back_ldouble_array(t, 40.0L);
 *
 *     long double value = 0.0L;
 *
 *     error_code_t err = avg_ldouble_tensor(t, &value);
 *
 *     if (err == NO_ERROR) {
 *         printf("Average: %.2Lf\n", value);
 *     } else if (err == NUMERIC_OVERFLOW) {
 *         printf("Numerical overflow detected.\n");
 *     } else {
 *         printf("Unable to compute tensor average.\n");
 *     }
 *
 *     return_ldouble_tensor(t);
 * }
 * @endcode
 *
 * Expected output:
 * @code{.unparsed}
 * Average: 25.00
 * @endcode
 *
 * @par Numerical Overflow Example
 * @code{.c}
 * #include <float.h>
 *
 * ldouble_tensor_t* t = _make_ldouble_array(4u, false);
 *
 * if (t != NULL) {
 *     push_back_ldouble_array(t, LDBL_MAX);
 *     push_back_ldouble_array(t, LDBL_MAX);
 *
 *     long double value = 123.0L;
 *
 *     error_code_t err = avg_ldouble_tensor(t, &value);
 *
 *     if (err == NUMERIC_OVERFLOW) {
 *         // value remains equal to 123.0L.
 *     }
 *
 *     return_ldouble_tensor(t);
 * }
 * @endcode
 *
 * @par Numerical Boundary Behavior
 * The following examples assume the documented floating-point
 * environment.
 *
 * | Tensor Elements        | Return Code      | Result       |
 * |------------------------|------------------|--------------|
 * | 10.0L, 20.0L           | NO_ERROR         | 15.0L        |
 * | -10.0L, -20.0L         | NO_ERROR         | -15.0L       |
 * | 10.0L, -10.0L          | NO_ERROR         | Zero         |
 * | 0.0L, 0.0L             | NO_ERROR         | Zero         |
 * | LDBL_MAX               | NO_ERROR         | LDBL_MAX     |
 * | LDBL_MAX, 0.0L         | NO_ERROR         | LDBL_MAX / 2 |
 * | LDBL_MAX, LDBL_MAX      | NUMERIC_OVERFLOW | Unchanged    |
 * | -LDBL_MAX, -LDBL_MAX    | NUMERIC_OVERFLOW | Unchanged    |
 * | HUGE_VALL, 1.0L         | NO_ERROR         | HUGE_VALL    |
 * | -HUGE_VALL, 1.0L        | NO_ERROR         | -HUGE_VALL   |
 * | HUGE_VALL, -HUGE_VALL   | NO_ERROR         | NaN          |
 * | NAN, 1.0L              | NO_ERROR         | NaN          |
 *
 * @see sum_ldouble_tensor
 * @see min_ldouble_tensor
 * @see max_ldouble_tensor
 * @see avg_float_tensor
 * @see avg_double_tensor
 * @see push_back_ldouble_array
 * @see return_ldouble_tensor
 */
error_code_t avg_ldouble_tensor(const ldouble_tensor_t* t,
                                long double* value);
// -------------------------------------------------------------------------------- 

#ifndef CSALT_STDEV_TYPE_DEFINED
#define CSALT_STDEV_TYPE_DEFINED

/**
 * @brief Specifies the type of standard deviation to calculate.
 *
 * @details
 * Determines whether the variance calculation is normalized by
 * the total number of elements (population) or by the total
 * number of elements minus one (sample).
 *
 * Population standard deviation requires at least one element,
 * whereas sample standard deviation requires at least two
 * elements.
 *
 * @see stdev_float_tensor
 * @see stdev_double_tensor
 * @see stdev_ldouble_tensor
 */
typedef enum {
    STDEV_POPULATION = 0, /**< Normalize variance by N. */
    STDEV_SAMPLE     = 1  /**< Normalize variance by N - 1. */
} stdev_type_t;

#endif /* CSALT_STDEV_TYPE_DEFINED */

/**
 * @brief Calculates the population or sample standard deviation of
 *        a long double tensor.
 *
 * @details
 * Computes the standard deviation of the elements within the logical
 * length of a long double tensor using a two-pass algorithm. The first
 * pass calculates the arithmetic mean using avg_ldouble_tensor().
 * The second pass calculates the sum of the squared deviations from
 * the arithmetic mean using native long double scalar arithmetic.
 *
 * The arithmetic mean is calculated as:
 *
 * @f[
 *     \mu = \frac{1}{N}\sum_{i=0}^{N-1}x_i
 * @f]
 *
 * The population standard deviation is calculated as:
 *
 * @f[
 *     \sigma =
 *     \sqrt{\frac{1}{N}\sum_{i=0}^{N-1}(x_i-\mu)^2}
 * @f]
 *
 * The sample standard deviation is calculated as:
 *
 * @f[
 *     s =
 *     \sqrt{\frac{1}{N-1}\sum_{i=0}^{N-1}(x_i-\mu)^2}
 * @f]
 *
 * Where:
 * - @f$N@f$ is the logical number of elements in the tensor.
 * - @f$x_i@f$ is the value of the element at index i.
 * - @f$\mu@f$ is the arithmetic mean of the tensor.
 * - @f$\sigma@f$ is the population standard deviation.
 * - @f$s@f$ is the sample standard deviation.
 *
 * The sample variance uses Bessel's correction by normalizing
 * the sum of squared deviations by N - 1 rather than N.
 * Although this correction provides an unbiased estimator of
 * population variance under the usual sampling assumptions,
 * the resulting sample standard deviation is not necessarily
 * an unbiased estimator of population standard deviation.
 *
 * @param[in] t
 *     Pointer to the constant long double tensor containing the
 *     elements for which the standard deviation is to be calculated.
 *
 * @param[in] type
 *     Specifies the type of standard deviation to calculate.
 *     Supported values are:
 *     - STDEV_POPULATION: Population standard deviation.
 *     - STDEV_SAMPLE: Sample standard deviation.
 *
 * @param[out] value
 *     Pointer to a long double variable in which the calculated
 *     standard deviation will be stored. The value referenced by
 *     this pointer remains unchanged if an error is returned.
 *
 * @return
 *     An error_code_t indicating the result of the operation.
 *
 * @retval NO_ERROR
 *     The standard deviation was successfully calculated and stored
 *     in the variable referenced by value.
 *
 * @retval NULL_POINTER
 *     The tensor pointer, underlying tensor base pointer, or output
 *     pointer is NULL.
 *
 * @retval EMPTY
 *     The tensor contains no elements or its underlying data pointer
 *     is NULL.
 *
 * @retval INVALID_ARG
 *     The specified standard deviation type is invalid, or sample
 *     standard deviation was requested for a nonempty tensor
 *     containing fewer than two elements.
 *
 * @retval NUMERIC_OVERFLOW
 *     An intermediate floating-point arithmetic operation involving
 *     finite operands produced an infinite result during calculation
 *     of the arithmetic mean or sum of squared deviations.
 *
 * @par Numerical Precision
 * All arithmetic operations are performed using native long double
 * floating-point arithmetic. Intermediate values are not intentionally
 * reduced to double or float precision.
 *
 * The square root of the calculated variance is evaluated using
 * sqrtl(), preserving the native long double result type.
 *
 * The two-pass algorithm reduces susceptibility to catastrophic
 * cancellation relative to algorithms that calculate variance by
 * subtracting the square of the arithmetic mean from the arithmetic
 * mean of the squared elements.
 *
 * However, the calculation does not employ compensated summation
 * or scaled sum-of-squares accumulation.
 *
 * The precision and representable range of long double are dependent
 * on the compiler, target architecture, and application binary
 * interface.
 *
 * Common long double representations include:
 * - IEEE 754 binary64 with 53 bits of significand precision.
 * - x87 80-bit extended precision with 64 bits of significand
 *   precision.
 * - IEEE 754 binary128 with 113 bits of significand precision.
 *
 * Other representations may also be supported by the target
 * compiler and platform.
 *
 * The numerical characteristics of the native long double type
 * can be determined using the constants defined in <float.h>,
 * including:
 * - FLT_RADIX: Radix of the floating-point representation.
 * - LDBL_MANT_DIG: Number of radix digits in the significand.
 * - LDBL_DIG: Guaranteed decimal precision.
 * - LDBL_DECIMAL_DIG: Decimal digits required for round-trip
 *   conversion.
 * - LDBL_EPSILON: Difference between one and the next greater
 *   representable long double value.
 * - LDBL_MAX: Maximum finite representable value.
 * - LDBL_MIN: Minimum positive normalized value.
 * - LDBL_TRUE_MIN: Minimum positive representable value.
 *
 * Conversion of the tensor length, or tensor length minus one,
 * to long double may introduce rounding if the divisor exceeds
 * the range over which consecutive integers are exactly
 * representable.
 *
 * For binary floating-point representations, this range extends
 * through 2 raised to the power of LDBL_MANT_DIG.
 *
 * For sample standard deviation, subtraction of one from the
 * tensor length is performed using integer arithmetic before
 * conversion to long double to avoid unnecessary floating-point
 * rounding.
 *
 * @par Extended Precision and Numerical Range
 * On platforms where long double provides greater significand
 * precision than double, this function may reduce rounding errors
 * during calculation of the arithmetic mean, squared deviations,
 * variance, and standard deviation.
 *
 * On platforms where long double provides a larger exponent range
 * than double, this function may successfully calculate standard
 * deviations for datasets that would otherwise encounter
 * intermediate overflow or underflow using double arithmetic.
 *
 * For example, a tensor containing 1.0e200L and -1.0e200L has
 * a mathematical population standard deviation of approximately
 * 1.0e200L.
 *
 * The corresponding squared deviations are approximately 1.0e400,
 * which exceed the representable range of IEEE 754 binary64 but
 * remain representable using x87 extended precision or IEEE 754
 * binary128 arithmetic.
 *
 * These numerical advantages are platform-dependent and are not
 * guaranteed when long double has the same representation as
 * double.
 *
 * @par Numerical Overflow
 * Numerical overflow is detected during the following operations:
 * - Summation of tensor elements during calculation of the mean.
 * - Subtraction of the arithmetic mean from a tensor element.
 * - Multiplication of a deviation by itself.
 * - Accumulation of squared deviations.
 *
 * If an arithmetic operation involving finite operands produces
 * an infinite result, NUMERIC_OVERFLOW is returned and the output
 * variable remains unchanged.
 *
 * For valid finite intermediate results, division by the population
 * or sample divisor cannot produce overflow because the divisor
 * is greater than or equal to one.
 *
 * Similarly, taking the square root of a finite, nonnegative
 * variance cannot produce numerical overflow.
 *
 * @warning
 * The mathematical standard deviation may be representable as a
 * long double even when an intermediate arithmetic operation
 * exceeds the representable range of the native long double type.
 *
 * For example, a tensor containing two elements equal to LDBL_MAX
 * has a mathematical standard deviation of zero. However, the
 * intermediate summation exceeds the representable range of
 * long double, causing the function to return NUMERIC_OVERFLOW
 * under the specified floating-point environment.
 *
 * Similarly, sufficiently large deviations may produce overflow
 * when squared, even when the mathematical standard deviation
 * remains representable.
 *
 * @par Numerical Underflow
 * Floating-point underflow does not independently constitute an
 * error condition. Small deviations may produce subnormal or zero
 * values when squared, depending on the floating-point environment.
 *
 * Underflow may also occur during normalization of the sum of
 * squared deviations by the population or sample divisor.
 *
 * Consequently, the calculated standard deviation may underestimate
 * the mathematical standard deviation for tensors containing very
 * small deviations.
 *
 * For example, a tensor containing LDBL_MIN and -LDBL_MIN has
 * a mathematical population standard deviation of LDBL_MIN.
 * However, on common IEEE 754 binary floating-point representations,
 * the squared deviations underflow to zero, causing the function
 * to return a standard deviation of zero with NO_ERROR under
 * round-to-nearest arithmetic.
 *
 * Platforms providing an extended long double exponent range may
 * reduce susceptibility to underflow relative to float and double
 * implementations, but do not eliminate the possibility of
 * underflow.
 *
 * @par Floating-Point Special Values
 * If no numerical overflow is detected during the calculation,
 * floating-point special values are handled according to the
 * applicable IEEE 754 arithmetic behavior.
 *
 * - A tensor containing NaN produces a NaN standard deviation.
 * - A tensor containing positive infinity produces a NaN standard
 *   deviation.
 * - A tensor containing negative infinity produces a NaN standard
 *   deviation.
 * - A tensor containing both positive and negative infinity
 *   produces a NaN standard deviation.
 *
 * Infinite input values do not independently constitute numerical
 * overflow. However, deviations involving infinite arithmetic means
 * result in invalid operations such as infinity minus infinity,
 * which propagate NaN through the calculation.
 *
 * When a NaN result is produced without a detected numerical
 * overflow, the function returns NO_ERROR.
 *
 * Floating-point special values do not bypass tensor validation
 * or minimum tensor length requirements.
 *
 * @par Minimum Tensor Length
 * Population standard deviation requires at least one element.
 * A tensor containing a single finite element has a population
 * standard deviation of zero.
 *
 * A tensor containing a single NaN or infinite element produces
 * a NaN population standard deviation.
 *
 * Sample standard deviation requires at least two elements.
 * Requesting sample standard deviation for a tensor containing
 * only one element returns INVALID_ARG.
 *
 * An empty tensor returns EMPTY regardless of the requested
 * standard deviation type.
 *
 * @par Constant Tensors
 * A tensor containing identical finite elements has a mathematical
 * standard deviation of zero.
 *
 * However, rounding errors introduced during calculation of the
 * arithmetic mean may produce small nonzero deviations for some
 * constant tensors.
 *
 * Additionally, intermediate summation overflow may occur when
 * calculating the arithmetic mean of a constant tensor containing
 * sufficiently large elements.
 *
 * @par Architecture Compatibility
 * Unlike stdev_float_tensor() and stdev_double_tensor(), this
 * function does not employ explicit architecture-specific SIMD
 * instructions.
 *
 * The calculation is performed using sequential scalar arithmetic
 * with the native long double representation provided by the
 * compiler and target platform.
 *
 * This approach avoids assumptions regarding the size, alignment,
 * significand precision, exponent range, or internal representation
 * of the long double data type.
 *
 * The underlying arithmetic operations may be implemented using
 * hardware floating-point instructions, software-emulated
 * arithmetic, or a combination of both, depending on the target
 * platform.
 *
 * Consequently, computational performance may differ substantially
 * between platforms, particularly when long double arithmetic
 * requires software emulation.
 *
 * The absence of explicit SIMD acceleration does not change the
 * mathematical algorithm, public interface, or error-handling
 * semantics relative to the float and double implementations.
 *
 * Bitwise-identical results across different long double
 * representations, compilers, and architectures are not guaranteed.
 *
 * Fused multiply-add operations are intentionally avoided to
 * preserve separately rounded multiplication and addition
 * operations and permit intermediate overflow detection.
 *
 * @par Floating-Point Environment
 * The numerical behavior described by this function assumes:
 * - IEEE 754-compatible floating-point arithmetic.
 * - Round-to-nearest, ties-to-even arithmetic.
 * - Disabled floating-point exception traps.
 * - Compiler optimizations that preserve NaN and infinity semantics.
 * - Disabled floating-point multiplication and addition contraction.
 * - No unintended reduction or excess intermediate precision.
 *
 * Floating-point environments that use alternative rounding modes,
 * flush-to-zero behavior, reduced numerical precision, or incomplete
 * emulation of the native long double representation may produce
 * different results.
 *
 * In particular, rounding modes that produce a finite saturated
 * result instead of infinity during numerical overflow may prevent
 * the overflow detection mechanism from identifying the condition.
 *
 * Floating-point exception flags may be raised during execution.
 * The function does not clear, preserve, or restore these flags.
 *
 * @par Memory and Computational Complexity
 * - Time complexity: O(N).
 * - Auxiliary space complexity: O(1).
 * - No dynamic memory allocation.
 * - No variable-length arrays.
 * - No recursion.
 * - No intermediate tensor allocation.
 * - No temporary SIMD reduction arrays.
 *
 * The function performs two traversals of the tensor. The first
 * traversal calculates the arithmetic mean and the second calculates
 * the sum of squared deviations.
 *
 * The amount of auxiliary storage required by the algorithm is
 * independent of the number of elements contained in the tensor.
 *
 * Only elements within the logical length of the tensor are
 * processed. Unused allocated tensor capacity is not included
 * in the calculation.
 *
 * @note
 * The input tensor is not modified by the calculation. However,
 * if the output pointer aliases an element within the input tensor,
 * that element will be modified when the result is assigned.
 *
 * @note
 * The output variable is assigned only after all validation and
 * checked intermediate arithmetic operations have completed
 * successfully.
 *
 * @par Example: Population Standard Deviation
 * @code{.c}
 * ldouble_tensor_t* arr = _make_ldouble_array(8u, false);
 *
 * if (arr != NULL) {
 *     push_back_ldouble_array(arr, 10.0L);
 *     push_back_ldouble_array(arr, 20.0L);
 *     push_back_ldouble_array(arr, 30.0L);
 *     push_back_ldouble_array(arr, 40.0L);
 *
 *     long double value = 0.0L;
 *
 *     error_code_t err = stdev_ldouble_tensor(
 *         arr,
 *         STDEV_POPULATION,
 *         &value
 *     );
 *
 *     if (err == NO_ERROR) {
 *         printf("Population standard deviation: %.12Lf\n",
 *                value);
 *     }
 *
 *     return_ldouble_tensor(arr);
 * }
 * @endcode
 *
 * Expected output:
 * @code{.unparsed}
 * Population standard deviation: 11.180339887499
 * @endcode
 *
 * @par Example: Sample Standard Deviation
 * @code{.c}
 * ldouble_tensor_t* arr = _make_ldouble_array(8u, false);
 *
 * if (arr != NULL) {
 *     push_back_ldouble_array(arr, 10.0L);
 *     push_back_ldouble_array(arr, 20.0L);
 *     push_back_ldouble_array(arr, 30.0L);
 *     push_back_ldouble_array(arr, 40.0L);
 *
 *     long double value = 0.0L;
 *
 *     error_code_t err = stdev_ldouble_tensor(
 *         arr,
 *         STDEV_SAMPLE,
 *         &value
 *     );
 *
 *     if (err == NO_ERROR) {
 *         printf("Sample standard deviation: %.12Lf\n",
 *                value);
 *     }
 *
 *     return_ldouble_tensor(arr);
 * }
 * @endcode
 *
 * Expected output:
 * @code{.unparsed}
 * Sample standard deviation: 12.909944487358
 * @endcode
 *
 * @par Example: Extended Numerical Range
 * @code{.c}
 * ldouble_tensor_t* arr = _make_ldouble_array(2u, false);
 *
 * if (arr != NULL) {
 *     push_back_ldouble_array(arr, 1.0e200L);
 *     push_back_ldouble_array(arr, -1.0e200L);
 *
 *     long double value = 0.0L;
 *
 *     error_code_t err = stdev_ldouble_tensor(
 *         arr,
 *         STDEV_POPULATION,
 *         &value
 *     );
 *
 *     if (err == NO_ERROR) {
 *         printf("Population standard deviation: %.6Le\n",
 *                value);
 *     } else if (err == NUMERIC_OVERFLOW) {
 *         printf("Intermediate numerical overflow detected.\n");
 *     }
 *
 *     return_ldouble_tensor(arr);
 * }
 * @endcode
 *
 * Expected output on platforms supporting x87 extended precision
 * or IEEE 754 binary128 arithmetic:
 * @code{.unparsed}
 * Population standard deviation: 1.000000e+200
 * @endcode
 *
 * Expected output on platforms where long double uses IEEE 754
 * binary64 arithmetic:
 * @code{.unparsed}
 * Intermediate numerical overflow detected.
 * @endcode
 *
 * @par Example: Numerical Overflow
 * @code{.c}
 * ldouble_tensor_t* arr = _make_ldouble_array(2u, false);
 *
 * if (arr != NULL) {
 *     push_back_ldouble_array(arr, LDBL_MAX);
 *     push_back_ldouble_array(arr, LDBL_MAX);
 *
 *     long double value = -1.0L;
 *
 *     error_code_t err = stdev_ldouble_tensor(
 *         arr,
 *         STDEV_POPULATION,
 *         &value
 *     );
 *
 *     if (err == NUMERIC_OVERFLOW) {
 *         printf("Numerical overflow detected.\n");
 *         printf("Output remains unchanged: %.1Lf\n", value);
 *     }
 *
 *     return_ldouble_tensor(arr);
 * }
 * @endcode
 *
 * Expected output:
 * @code{.unparsed}
 * Numerical overflow detected.
 * Output remains unchanged: -1.0
 * @endcode
 *
 * @see stdev_type_t
 * @see sum_ldouble_tensor
 * @see avg_ldouble_tensor
 * @see min_ldouble_tensor
 * @see max_ldouble_tensor
 * @see stdev_float_tensor
 * @see stdev_double_tensor
 * @see push_back_ldouble_array
 * @see return_ldouble_tensor
 */
error_code_t stdev_ldouble_tensor(
    const ldouble_tensor_t* t,
    stdev_type_t type,
    long double* value
);
// ================================================================================
// ================================================================================
// ================================================================================ 
// ================================================================================ 
// ADD AND REMOVE DATA 

/**
 * @brief Overwrite the element at a flat index without changing len.
 *
 * For ARRAY_STRUCT mode the index must be < len. For TENSOR_STRUCT mode
 * the index must be < alloc. Returns NULL_POINTER if t is NULL,
 * OUT_OF_BOUNDS if the index is out of range.
 *
 * @code{.c}
 * push_back_ldouble_tensor(arr, 0.0f);   // arr = [0]
 * set_ldouble_tensor_index(arr, 0u, 99.0f);   // arr = [99]
 * @endcode
 */
static inline error_code_t set_ldouble_tensor_index(ldouble_tensor_t* t,
                                                    size_t index,
                                                    long double data) {
    if (t == NULL) return NULL_POINTER;
    return set_tensor_index(t->base, index, &data, LDOUBLE_TYPE);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Overwrite the element at an N-dimensional index without changing len.
 *
 * Only valid for TENSOR_STRUCT mode. Returns ILLEGAL_STATE if called on
 * an ARRAY_STRUCT tensor. idx must point to an array of ndim indices.
 * Returns NULL_POINTER if t or idx is NULL, OUT_OF_BOUNDS if any index
 * exceeds its dimension bound.
 *
 * @code{.c}
 * // For a 3x3 long double matrix initialised via init_tensor
 * size_t idx[] = { 1u, 2u };
 * set_ldouble_tensor_nd_index(mat, idx, 42.0f);   // mat[1][2] = 42
 * @endcode
 */
static inline error_code_t set_ldouble_tensor_nd_index(ldouble_tensor_t* t,
                                                       const size_t* idx,
                                                       long double data) {
    if (t == NULL) return NULL_POINTER;
    return set_tensor_nd_index(t->base, idx, &data, LDOUBLE_TYPE);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Append one element to the back of a dynamic 1-D array.
 *
 * Increments len by one after copying the value. If the array is full
 * and growth is true the buffer is reallocated automatically. Returns
 * CAPACITY_OVERFLOW if the array is full and growth is false, or if the
 * allocator does not support reallocation. Returns NULL_POINTER if t is
 * NULL, PRECONDITION_FAIL if mode != ARRAY_STRUCT.
 *
 * @code{.c}
 * push_back_ldouble_tensor(arr, 10.0f);
 * push_back_ldouble_tensor(arr, 20.0f);
 * // arr = [10, 20], len == 2
 * @endcode
 */
static inline error_code_t push_back_ldouble_array(ldouble_tensor_t* t,
                                                   long double data) {
    if (t == NULL) return NULL_POINTER;
    return push_back_tensor(t->base, &data, LDOUBLE_TYPE);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Prepend one element to the front of a dynamic 1-D array.
 *
 * Shifts all existing elements one slot toward the back then copies the
 * new value into slot 0. O(n) due to the shift. Returns NULL_POINTER if
 * t is NULL, PRECONDITION_FAIL if mode != ARRAY_STRUCT.
 *
 * @code{.c}
 * push_back_ldouble_tensor(arr, 10.0f);
 * push_front_ldouble_tensor(arr, 99.0f);
 * // arr = [99, 10]
 * @endcode
 */
static inline error_code_t push_front_ldouble_array(ldouble_tensor_t* t,
                                                    long double data) {
    if (t == NULL) return NULL_POINTER;
    return push_front_tensor(t->base, &data, LDOUBLE_TYPE);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Insert one element at an arbitrary index in a dynamic 1-D array.
 *
 * Shifts elements at positions [index, len) one slot toward the back then
 * copies the new value into the vacated slot. Valid index range is
 * [0, len]. index == 0 is equivalent to push_front, index == len is
 * equivalent to push_back. O(n) due to the shift. Returns NULL_POINTER if
 * t is NULL, OUT_OF_BOUNDS if index > len, PRECONDITION_FAIL if mode !=
 * ARRAY_STRUCT.
 *
 * @code{.c}
 * // arr = [10, 20, 30]
 * push_at_ldouble_tensor(arr, 99.0f, 1);
 * // arr = [10, 99, 20, 30]
 * @endcode
 */
static inline error_code_t push_at_ldouble_array(ldouble_tensor_t* t,
                                                 long double data,
                                                 size_t index) {
    if (t == NULL) return NULL_POINTER;
    return push_at_tensor(t->base, &data, index, LDOUBLE_TYPE);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Remove and optionally retrieve the last element of a dynamic
 *        1-D array.
 *
 * Decrements len by one. If out is non-NULL, copies the removed value
 * into the caller-provided buffer. Pass NULL for out to discard the
 * value. Returns NULL_POINTER if t is NULL, EMPTY if len == 0,
 * PRECONDITION_FAIL if mode != ARRAY_STRUCT.
 *
 * @code{.c}
 * // arr = [10, 20, 30]
 * long double val;
 * pop_back_ldouble_tensor(arr, &val);   // val == 30, arr = [10, 20]
 * pop_back_ldouble_tensor(arr, NULL);   // discard, arr = [10]
 * @endcode
 */
static inline error_code_t pop_back_ldouble_array(ldouble_tensor_t* t,
                                                  long double* out) {
    if (t == NULL) return NULL_POINTER;
    return pop_back_tensor(t->base, out, LDOUBLE_TYPE);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Remove and optionally retrieve the first element of a dynamic
 *        1-D array.
 *
 * Copies the first element into out (if non-NULL), then shifts all
 * remaining elements one slot toward the front and decrements len. O(n)
 * due to the shift. Returns NULL_POINTER if t is NULL, EMPTY if len == 0,
 * PRECONDITION_FAIL if mode != ARRAY_STRUCT.
 *
 * @code{.c}
 * // arr = [10, 20, 30]
 * long double val;
 * pop_front_ldouble_tensor(arr, &val);   // val == 10, arr = [20, 30]
 * @endcode
 */
static inline error_code_t pop_front_ldouble_array(ldouble_tensor_t* t,
                                                   long double* out) {
    if (t == NULL) return NULL_POINTER;
    return pop_front_tensor(t->base, out, LDOUBLE_TYPE);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Remove and optionally retrieve the element at an arbitrary index
 *        in a dynamic 1-D array.
 *
 * Copies the element at index into out (if non-NULL), shifts all elements
 * after index one slot toward the front, and decrements len. index == 0
 * delegates to pop_front, index == len - 1 delegates to pop_back. O(n)
 * due to the shift. Returns NULL_POINTER if t is NULL, EMPTY if len == 0,
 * OUT_OF_BOUNDS if index >= len, PRECONDITION_FAIL if mode != ARRAY_STRUCT.
 *
 * @code{.c}
 * // arr = [10, 20, 30, 40]
 * long double val;
 * pop_at_ldouble_tensor(arr, &val, 2u);   // val == 30, arr = [10, 20, 40]
 * @endcode
 */
static inline error_code_t pop_at_ldouble_array(ldouble_tensor_t* t,
                                                long double* out,
                                                size_t index) {
    if (t == NULL) return NULL_POINTER;
    return pop_at_tensor(t->base, out, index, LDOUBLE_TYPE);
}
// ================================================================================ 
// ================================================================================ 
// RETRIEVE DATA

/**
 * @brief Copy one element out of the array by flat index.
 *
 * For ARRAY_STRUCT mode the index must be < len. For TENSOR_STRUCT mode
 * the index must be < alloc. Returns NULL_POINTER if t or out is NULL,
 * OUT_OF_BOUNDS if the index is out of range.
 *
 * @code{.c}
 * // arr = [10, 20, 30]
 * long double val;
 * get_ldouble_tensor_index(arr, 1u, &val);   // val == 20
 * @endcode
 */
static inline error_code_t get_ldouble_tensor_index(const ldouble_tensor_t* t,
                                                    size_t index,
                                                    long double* out) {
    if (t == NULL || out == NULL) return NULL_POINTER;
    return get_tensor_index(t->base, index, out, LDOUBLE_TYPE);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Copy one element out of the tensor by N-dimensional index.
 *
 * Only valid for TENSOR_STRUCT mode. Returns ILLEGAL_STATE if called on
 * an ARRAY_STRUCT tensor. idx must point to an array of ndim indices.
 * Returns NULL_POINTER if t, idx, or out is NULL, OUT_OF_BOUNDS if any
 * index exceeds its dimension bound.
 *
 * @code{.c}
 * // For a 3x3 long double matrix
 * size_t idx[] = { 1u, 2u };
 * long double val;
 * get_ldouble_tensor_nd_index(mat, idx, &val);   // val = mat[1][2]
 * @endcode
 */
static inline error_code_t get_ldouble_tensor_nd_index(const ldouble_tensor_t* t,
                                                       const size_t* idx,
                                                       long double* out) {
    if (t == NULL || idx == NULL || out == NULL) return NULL_POINTER;
    return get_tensor_nd_index(t->base, idx, out, LDOUBLE_TYPE);
}
// ================================================================================ 
// ================================================================================ 
#ifdef __cplusplus
}
#endif /* cplusplus */
#endif /* c_ldouble_H */
// ================================================================================
// ================================================================================
// eof
