// ================================================================================
// ================================================================================
// - File:    c_double.h
// - Purpose: Describe the file purpose here
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    March 08, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef c_double_H
#define c_double_H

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
 * @brief Type-safe wrapper for a tensor containing double elements.
 *
 * Holds a pointer to the underlying generic tensor rather than embedding
 * it by value, which is required because tensor_t contains a flexible
 * array member and cannot legally appear as a struct member in C99/C11.
 * All generic tensor operations are reached through the base pointer.
 * Use the typed wrapper functions (init_double_array, push_back_double_tensor,
 * etc.) rather than accessing base directly.
 */
typedef struct {
    tensor_t* base; /**< Underlying generic tensor. Do not access directly. */
} double_tensor_t;

// --------------------------------------------------------------------------------

/**
 * @brief Expected-value return type for functions that produce a
 *        double_tensor_t.
 *
 * has_value must be checked before accessing either union member.
 *
 * @code{.c}
 * double_tensor_expect_t r = init_double_array(8, true, heap_allocator());
 * if (!r.has_value) { handle(r.u.error); }
 * double_tensor_t* a = r.u.value;
 * @endcode
 */
typedef struct {
    bool has_value;
    union {
        double_tensor_t* value;
        error_code_t    error;
    } u;
} double_tensor_expect_t;

// ================================================================================
// Initialization and teardown
// ================================================================================

/**
 * @brief Initialise a fixed-shape N-dimensional tensor of double elements.
 *
 * Allocates the underlying tensor_t via init_tensor and then allocates a
 * thin double_tensor_t wrapper struct through the same allocator. All slots
 * are zero-initialised at construction and considered live for the lifetime
 * of the tensor — len equals alloc equals the product of all shape
 * dimensions. Both allocations must be returned by calling
 * return_double_tensor when the tensor is no longer needed.
 *
 * @param ndim    Number of dimensions. Must be > 0 and <= 255.
 * @param shape   Array of ndim dimension sizes. Must not be NULL.
 *                Each shape[i] must be > 0.
 * @param alloc_v Allocator vtable for all memory operations.
 *                alloc_v.allocate must not be NULL.
 *
 * @return double_tensor_expect_t with has_value true on success.
 *         On failure has_value is false and u.error is set.
 *
 * @code{.c}
 * // Create a 3x4 matrix of double values
 * size_t shape[] = { 3u, 4u };
 * double_tensor_expect_t r = init_double_tensor(2u, shape, heap_allocator());
 * if (!r.has_value) { fprintf(stderr, "%s\n", error_to_string(r.u.error)); }
 * double_tensor_t* mat = r.u.value;
 *
 * // Write to element (1, 2)
 * size_t idx[] = { 1u, 2u };
 * set_double_tensor_nd_index(mat, idx, 42.0f);
 *
 * // Read it back
 * double val;
 * get_double_tensor_nd_index(mat, idx, &val);   // val == 42.00
 *
 * return_double_tensor(mat);
 * @endcode
 */
double_tensor_expect_t init_double_tensor(uint8_t            ndim,
                                        const size_t*      shape,
                                        allocator_vtable_t alloc_v);

// -------------------------------------------------------------------------------- 

/*
 * Allocator convention for double_tensor_t functions:
 *
 * init_double_array        — takes allocator_vtable_t by value. An allocator
 *                           is mandatory since there is no existing tensor to
 *                           inherit one from.
 *
 * copy_double_tensor       — takes allocator_vtable_t* (pointer). Pass NULL to
 * slice_double_tensor_array  inherit the allocator from the source tensor, or
 *                           a non-NULL pointer to use a different allocator.
 */
 
/**
 * @brief Initialise a dynamic 1-D array of double elements.
 *
 * Allocates the underlying tensor_t via init_tensor_array and then
 * allocates a thin double_tensor_t wrapper struct through the same
 * allocator. Both allocations must be returned by calling
 * return_double_tensor when the array is no longer needed.
 *
 * @param capacity  Number of elements to allocate. Must be > 0.
 * @param growth    If true, push operations may reallocate the buffer
 *                  when capacity is reached.
 * @param alloc_v   Allocator vtable for all memory operations.
 *                  alloc_v.allocate must not be NULL.
 *
 * @return double_tensor_expect_t with has_value true on success.
 *         On failure has_value is false and u.error is set.
 *
 * @code{.c}
 * double_tensor_expect_t r = init_double_array(16, true, heap_allocator());
 * if (!r.has_value) { fprintf(stderr, "%s\n", error_to_string(r.u.error)); }
 * double_tensor_t* arr = r.u.value;
 * push_back_double_tensor(arr, 42.0f);
 * return_double_tensor(arr);
 * @endcode
 */
double_tensor_expect_t init_double_array(size_t capacity,
                                       bool growth,
                                       allocator_vtable_t alloc_v);
// -------------------------------------------------------------------------------- 

/**
 * @brief Return a double_tensor_t and its underlying tensor to the allocator.
 *
 * Returns the data buffer and tensor_t struct via return_tensor, then
 * returns the wrapper struct itself. The allocator is read from the tensor
 * before return_tensor is called so it remains valid for the wrapper
 * deallocation. Silently ignored if t is NULL.
 *
 * @param t  Pointer to the wrapper to return. May be NULL.
 *
 * @code{.c}
 * double_tensor_expect_t r = init_double_array(8, false, heap_allocator());
 * double_tensor_t* arr = r.u.value;
 * // ... use arr ...
 * return_double_tensor(arr);
 * arr = NULL;   // guard against accidental reuse
 * @endcode
 */
void return_double_tensor(double_tensor_t* t);
// -------------------------------------------------------------------------------- 

/**
 * @brief Create a deep copy of a double_tensor_t.
 *
 * Copies the underlying tensor via copy_tensor then allocates a new
 * double_tensor_t wrapper struct. Both allocations are returned by calling
 * return_double_tensor on the returned pointer. On partial failure the
 * copied tensor_t is returned before propagating the error so no memory
 * is leaked. The copy is independent of src — mutations to one do not
 * affect the other.
 *
 * @param src     Pointer to the source double_tensor_t. Must not be NULL.
 * @param alloc_v Pointer to the allocator vtable for the new memory.
 *                Pass NULL to inherit the allocator from src.
 *
 * @return double_tensor_expect_t with has_value true on success.
 *         On failure has_value is false and u.error is set.
 *
 * @code{.c}
 * // Copy using src's own allocator
 * double_tensor_expect_t c = copy_double_tensor(arr, NULL);
 * if (!c.has_value) { fprintf(stderr, "%s\n", error_to_string(c.u.error)); }
 * double_tensor_t* copy = c.u.value;
 * // ...
 * return_double_tensor(copy);
 *
 * // Copy using a different allocator
 * allocator_vtable_t arena = arena_allocator(&my_arena);
 * double_tensor_expect_t c2 = copy_double_tensor(arr, &arena);
 * @endcode
 */
double_tensor_expect_t copy_double_tensor(const double_tensor_t* src,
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
 * size_t n = double_tensor_size(arr);   // e.g. 3 after three push_back calls
 * @endcode
 */
static inline size_t double_tensor_size(const double_tensor_t* t) {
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
 * size_t cap = double_tensor_alloc(arr);   // e.g. 16 after init_double_array(16,...)
 * @endcode
 */
static inline size_t double_tensor_alloc(const double_tensor_t* t) {
    if (t == NULL) return 0u;
    return tensor_alloc(t->base);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return the size of one element in bytes.
 *
 * Always returns sizeof(double) == 1 for a correctly initialised
 * double_tensor_t. Returns 0 if t is NULL.
 *
 * @code{.c}
 * size_t esz = double_tensor_data_size(arr);   // 1
 * @endcode
 */
static inline size_t double_tensor_data_size(const double_tensor_t* t) {
    if (t == NULL) return 0u;
    return tensor_data_size(t->base);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return the dtype identifier of the array.
 *
 * Always returns DOUBLE_TYPE for a correctly initialised double_tensor_t.
 * Returns UNKNOWN_TYPE if t is NULL.
 *
 * @code{.c}
 * dtype_id_t id = double_tensor_dtype(arr);   // DOUBLE_TYPE
 * @endcode
 */
static inline dtype_id_t double_tensor_dtype(const double_tensor_t* t) {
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
 * double_tensor_expect_t r = init_double_array(8, false, heap_allocator());
 * double_tensor_t* arr = r.u.value;
 * bool empty = is_double_tensor_empty(arr);   // true before any push
 * push_back_double_tensor(arr, 1);
 * empty = is_double_tensor_empty(arr);         // false after push
 * return_double_tensor(arr);
 * @endcode
 */
static inline bool is_double_tensor_empty(const double_tensor_t* t) {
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
 * double_tensor_expect_t r = init_double_array(2, false, heap_allocator());
 * double_tensor_t* arr = r.u.value;
 * push_back_double_tensor(arr, 1.0f);
 * push_back_double_tensor(arr, 2.0f);
 * bool full = is_double_tensor_full(arr);   // true — len == alloc == 2
 * return_double_tensor(arr);
 * @endcode
 */
static inline bool is_double_tensor_full(const double_tensor_t* t) {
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
 * double_tensor_expect_t r = init_double_array(4, false, heap_allocator());
 * double_tensor_t* arr = r.u.value;
 * push_back_double_tensor(arr, 10.0f);
 * const double* p = arr->base->data;
 * bool valid = is_double_tensor_ptr(arr, p);   // true — points to element 0
 * return_double_tensor(arr);
 * @endcode
 */
static inline bool is_double_tensor_ptr(const double_tensor_t* t, const double* ptr) {
    if (t == NULL || ptr == NULL) return false;
    return is_tensor_ptr(t->base, ptr);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return the number of dimensions of the underlying tensor.
 *
 * Always returns 1 for a tensor initialised via init_double_array.
 * Returns 0 if t is NULL.
 *
 * @code{.c}
 * uint8_t ndim = double_tensor_ndim(arr);   // 1
 * @endcode
 */
static inline uint8_t double_tensor_ndim(const double_tensor_t* t) {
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
 * double_tensor_expect_t r = init_double_array(8, false, heap_allocator());
 * double_tensor_t* arr = r.u.value;
 * size_t d0 = double_tensor_shape_dim(arr, 0u);   // 8
 * return_double_tensor(arr);
 * @endcode
 */
static inline size_t double_tensor_shape_dim(const double_tensor_t* t, double dim) {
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
 * error_code_t err = double_tensor_shape(arr, shape, 1u);
 * // shape[0] now holds the single dimension size
 * @endcode
 */
static inline error_code_t double_tensor_shape(const double_tensor_t* t, size_t* out, double count) {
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
 * const size_t* sp = double_tensor_shape_ptr(arr);
 * if (sp) printf("dim0 = %zu\n", sp[0]);
 * @endcode
 */
static inline const size_t* double_tensor_shape_ptr(const double_tensor_t* t) {
    if (t == NULL) return NULL;
    return tensor_shape_ptr(t->base);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return a read-only pointer to the internal strides array.
 *
 * Strides are in bytes. For a contiguous 1-D double array,
 * strides[0] == 1. The pointer is valid for the lifetime of the tensor
 * and must not be modified or freed. Returns NULL if t is NULL.
 *
 * @code{.c}
 * const size_t* strides = double_tensor_strides_ptr(arr);
 * if (strides) printf("stride0 = %zu\n", strides[0]);   // 1
 * @endcode
 */
static inline const size_t* double_tensor_strides_ptr(const double_tensor_t* t) {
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
 * error_code_t err = double_tensor_shape_str(arr, buf, sizeof(buf));
 * if (err == NO_ERROR) printf("shape = %s\n", buf);   // e.g. "(8)"
 * @endcode
 */
static inline error_code_t double_tensor_shape_str(const double_tensor_t* t, 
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
 * push_back_double_tensor(arr, 1.0f);
 * push_back_double_tensor(arr, 2.0f);
 * clear_double_tensor(arr);
 * size_t n = double_tensor_size(arr);   // 0
 * @endcode
 */
static inline error_code_t clear_double_tensor(double_tensor_t* t) {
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
 * double_tensor_expect_t r1 = init_double_array(8, false, heap_allocator());
 * double_tensor_expect_t r2 = init_double_array(4, false, heap_allocator());
 * double_tensor_t* dst = r1.u.value;
 * double_tensor_t* src = r2.u.value;
 * push_back_double_tensor(dst, 1.0f);
 * push_back_double_tensor(src, 2.0f);
 * push_back_double_tensor(src, 3.0f);
 * concat_double_tensor_array(dst, src);   // dst = [1, 2, 3]
 * return_double_tensor(dst);
 * return_double_tensor(src);
 * @endcode
 */
static inline error_code_t concat_double_tensor_array(double_tensor_t* dst,
                                                     const double_tensor_t* src) {
    if (dst == NULL || src == NULL) return NULL_POINTER;
    return concat_tensor_array(dst->base, src->base, DOUBLE_TYPE);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return a new array containing a copy of the elements in src at
 *        positions [start, end).
 *
 * The range is half-open: start is inclusive, end is exclusive. Both must
 * be <= src->len and start must be strictly less than end. The returned
 * array is independent of src — mutations to one do not affect the other.
 * The caller is responsible for calling return_double_tensor on the result.
 *
 * Pass NULL for alloc_v to inherit the allocator from src.
 *
 * @param src     Pointer to the source array. Must not be NULL.
 * @param start   Zero-based index of the first element to include.
 * @param end     Zero-based index one past the last element to include.
 * @param alloc_v Pointer to the allocator vtable. NULL inherits from src.
 *
 * @return double_tensor_expect_t with has_value true on success.
 *
 * @code{.c}
 * // arr = [10, 20, 30, 40, 50]
 * double_tensor_expect_t s = slice_double_tensor_array(arr, 1u, 4u, NULL);
 * if (!s.has_value) { fprintf(stderr, "%s\n", error_to_string(s.u.error)); }
 * double_tensor_t* sl = s.u.value;   // sl = [20, 30, 40]
 * return_double_tensor(sl);
 * @endcode
 */
double_tensor_expect_t slice_double_tensor_array(const double_tensor_t* src,
                                               size_t start,
                                               size_t end,
                                               allocator_vtable_t* alloc_v);
// -------------------------------------------------------------------------------- 

/**
 * @brief Reverse the populated elements of a double tensor in place.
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
 * error_code_t err = reverse_double_tensor(arr);
 * // arr = [5, 4, 3, 2, 1]
 * @endcode
 */
static inline error_code_t reverse_double_tensor(double_tensor_t* t) {
    if (t == NULL) return NULL_POINTER;
    return reverse_tensor(t->base);
}
// -------------------------------------------------------------------------------- 

static int double_cmp(const void* a, const void* b) {
    double ua = *(const double*)a;
    double ub = *(const double*)b;
    return (ua > ub) - (ua < ub);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Sort the populated elements of a double tensor in place.
 *
 * Sorts the len elements in the tensor's data buffer using an iterative
 * quicksort with median-of-three pivot selection and an insertion sort
 * fallback for partitions of fewer than 10 elements. The double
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
 * error_code_t err = sort_double_tensor(arr, FORWARD);
 * // arr = [1, 1, 2, 3, 4, 5, 6, 9]
 *
 * err = sort_double_tensor(arr, REVERSE);
 * // arr = [9, 6, 5, 4, 3, 2, 1, 1]
 * @endcode
 */
static inline error_code_t sort_double_tensor(double_tensor_t* t,
                                             direction_t dir) {
    if (t == NULL) return NULL_POINTER;
    return sort_tensor(t->base, double_cmp, dir);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Search a double tensor for the first element within tolerance
 *        of a target value.
 *
 * Performs a SIMD-accelerated linear scan of the populated elements in
 * the tensor's data buffer from index 0 to len - 1.  An element matches
 * when |data[i] - value| <= tolerance.  On the first match, writes the
 * zero-based index of the matching element into *index and returns
 * NO_ERROR.  If no match is found the function returns NOT_FOUND and
 * *index is left unchanged.
 *
 * The internal SIMD helper uses SIZE_MAX as a sentinel for not-found.
 * After the search returns a candidate index the function verifies the
 * element at that index satisfies the tolerance condition before
 * reporting success, guarding against any edge case in the helper and
 * ensuring *index is only written when a confirmed match exists.
 *
 * NaN behaviour: if value or any element is NaN the comparison is
 * unordered and that element is never matched, consistent with IEEE 754
 * quiet comparison semantics.  Passing tolerance < 0.0f produces no
 * matches since no absolute difference can be less than a negative
 * number.
 *
 * The search covers only the populated region [0, len) — for
 * ARRAY_STRUCT tensors this is the number of elements pushed so far,
 * and for TENSOR_STRUCT tensors this is alloc (all slots are always
 * live).  When multiple elements are within tolerance the index of the
 * first occurrence is returned.
 *
 * @param t          Pointer to the source tensor. Must not be NULL.
 * @param index      Pointer to a size_t that receives the index of the
 *                   first matching element on success. Must not be NULL.
 *                   Unchanged if no element is within tolerance.
 * @param value      The double value to search for.
 * @param tolerance  Maximum allowed absolute difference for a match.
 *                   Pass 0.0f for exact bit-pattern equality on
 *                   non-NaN values.  Must be >= 0.0f for meaningful
 *                   results.
 *
 * @return NO_ERROR on success, or one of:
 *         - NULL_POINTER if t or index is NULL
 *         - EMPTY        if t->base->len == 0
 *         - NOT_FOUND    if no element satisfies |data[i] - value| <= tolerance
 *
 * @code{.c}
 * double_tensor_expect_t r = init_double_array(8, false, heap_allocator());
 * double_tensor_t* arr = r.u.value;
 *
 * push_back_double_array(arr, 1.0f);
 * push_back_double_array(arr, 2.0f);
 * push_back_double_array(arr, 3.0f);
 * push_back_double_array(arr, 2.01f);
 * // arr = [1.0, 2.0, 3.0, 2.01]
 *
 * size_t idx = 0u;
 *
 * // Exact match
 * error_code_t err = double_tensor_lsearch(arr, &idx, 3.0f, 0.0f);
 * // err == NO_ERROR, idx == 2
 *
 * // Tolerance match — finds first element within 0.05 of 2.0
 * err = double_tensor_lsearch(arr, &idx, 2.0f, 0.05f);
 * // err == NO_ERROR, idx == 1  (2.0 is closer than 2.01 and comes first)
 *
 * // No match
 * err = double_tensor_lsearch(arr, &idx, 9.9f, 0.01f);
 * // err == NOT_FOUND, idx unchanged
 *
 * return_double_tensor(arr);
 * @endcode
 */
error_code_t double_tensor_lsearch(const double_tensor_t* t,
                                  size_t*               index,
                                  double                 value,
                                  double                 tolerance);
// -------------------------------------------------------------------------------- 

/**
 * @brief Binary search a sorted double tensor for an element within
 *        tolerance of a target value.
 *
 * Performs an iterative binary search over the populated elements of
 * the tensor's data buffer to locate the region where elements within
 * tolerance of value would reside, then performs a short linear scan
 * within that region to find the first matching element.
 *
 * The tensor must be sorted in ascending order before calling this
 * function — the result is undefined if the data is unsorted.  Use
 * sort_double_tensor before calling if the sort order is not guaranteed.
 *
 * An element matches when abslute valuee (data[i] - value) <= tolerance.  The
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
 * @param value      The double value to search for.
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
 * double_tensor_expect_t r = init_double_array(8, false, heap_allocator());
 * double_tensor_t* arr = r.u.value;
 *
 * push_back_double_array(arr, 1.0);
 * push_back_double_array(arr, 2.0);
 * push_back_double_array(arr, 3.0);
 * push_back_double_array(arr, 4.0);
 *
 * sort_double_tensor(arr, FORWARD);
 * // arr = [1.0, 2.0, 3.0, 4.0]
 *
 * size_t idx = 0u;
 *
 * // Exact match
 * error_code_t err = double_tensor_bsearch(arr, &idx, 3.0, 0.0);
 * // err == NO_ERROR, idx == 2
 *
 * // Tolerance match
 * err = double_tensor_bsearch(arr, &idx, 2.05, 0.1);
 * // err == NO_ERROR, idx == 1  (|2.0 - 2.05| == 0.05 <= 0.1)
 *
 * // No match
 * err = double_tensor_bsearch(arr, &idx, 2.5, 0.1);
 * // err == NOT_FOUND, idx unchanged
 *
 * return_double_tensor(arr);
 * @endcode
 */
error_code_t double_tensor_bsearch(const double_tensor_t* t,
                                   size_t*               index,
                                   double                 value,
                                   double                 tolerance);
// -------------------------------------------------------------------------------- 

/**
 * @brief Bracketed binary search of a sorted double tensor with tolerance.
 *
 * Locates the pair of adjacent indices that bracket value in a sorted
 * ascending tensor.  An element is considered an exact match when
 * fabs(data[i] - value) <= tolerance.  When an exact match is found
 * lower == upper == index of the first matching element in sorted order.
 * When no exact match exists but value lies within the range of the
 * array, lower and upper are the indices of the largest element below
 * value and the smallest element above value respectively.
 *
 * The tensor must be sorted in ascending order before calling this
 * function — the result is undefined if the data is unsorted.
 *
 * The tolerance also widens the out-of-range checks: value is considered
 * below range only when value < data[0] - tolerance, and above range
 * only when value > data[len-1] + tolerance.  This means a value just
 * outside the array boundary can still produce a bracket or exact match
 * rather than an out-of-range error if it is within tolerance of the
 * nearest element.
 *
 * When multiple elements are within tolerance the left-scan ensures
 * lower == upper always points to the first (lowest index) match in
 * the sorted sequence.
 *
 * NaN behaviour: a NaN value is rejected immediately with DOMAIN_ERROR
 * before any comparison is performed, since NaN comparisons are
 * unordered under IEEE 754 and would produce undefined bracket indices
 * if allowed through.
 *
 * @param t          Pointer to the source tensor. Must not be NULL.
 *                   Must be sorted in ascending order.
 * @param value      The double value to bracket.
 * @param tolerance  Maximum absolute difference for an exact match.
 *                   Pass 0.0 for exact bit-pattern equality on non-NaN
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
 * // arr = [-3.0, -1.0, 0.0, 1.0, 3.0]
 * bracket_expect_t r;
 *
 * // Exact match within tolerance
 * r = double_tensor_bbsearch(arr, 0.05, 0.1);
 * // r.has_value == true, r.u.value.lower == 2, r.u.value.upper == 2
 *
 * // Bracketed
 * r = double_tensor_bbsearch(arr, 0.5, 0.1);
 * // r.has_value == true, r.u.value.lower == 2, r.u.value.upper == 3
 * // data[2]==0.0 <= 0.5 <= data[3]==1.0
 *
 * // Below range
 * r = double_tensor_bbsearch(arr, -4.0, 0.1);
 * // r.has_value == false, r.u.error == BELOW_RANGE
 *
 * // NaN rejected
 * r = double_tensor_bbsearch(arr, (double)NAN, 0.1);
 * // r.has_value == false, r.u.error == DOMAIN_ERROR
 *
 * return_double_tensor(arr);
 * @endcode
 */
bracket_expect_t double_tensor_bbsearch(const double_tensor_t* t,
                                        double                 value,
                                        double                 tolerance);
// -------------------------------------------------------------------------------- 

/**
 * @brief Compare two double tensors for equality within a tolerance.
 *
 * Compares the populated data buffers of two double tensors element by
 * element using a SIMD-accelerated absolute-difference check.  Element
 * i is considered equal when fabs(one[i] - two[i]) <= tolerance.  All
 * elements must satisfy this condition for the function to return true.
 *
 * The comparison is always performed on the live region [0, len) — for
 * ARRAY_STRUCT tensors this is the number of populated elements and for
 * TENSOR_STRUCT tensors this is alloc (all slots are always live).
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
 * NaN behaviour: if any element in either tensor is NaN the comparison
 * for that element returns false under IEEE 754 ordered comparison,
 * causing the function to return false regardless of tolerance.  This
 * is handled correctly in both the SIMD and scalar paths.  Passing
 * tolerance < 0.0 produces no matches since no absolute difference
 * satisfies fabs(diff) <= negative_number.
 *
 * @param one        Pointer to the first tensor.  Must not be NULL.
 * @param two        Pointer to the second tensor.  Must not be NULL.
 * @param tolerance  Maximum allowed absolute difference per element.
 *                   Pass 0.0 for exact bit-pattern equality on non-NaN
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
 * double_tensor_t* a = init_double_array(4, false, heap_allocator()).u.value;
 * double_tensor_t* b = init_double_array(4, false, heap_allocator()).u.value;
 *
 * push_back_double_array(a, 1.0);
 * push_back_double_array(a, 2.0);
 * push_back_double_array(b, 1.001);
 * push_back_double_array(b, 2.001);
 *
 * // Within tolerance
 * bool eq = double_tensors_equal(a, b, 0.01, false);   // true
 *
 * // Outside tolerance
 * eq = double_tensors_equal(a, b, 0.0001, false);       // false
 *
 * return_double_tensor(a);
 * return_double_tensor(b);
 * @endcode
 */
bool double_tensors_equal(const double_tensor_t* one,
                          const double_tensor_t* two,
                          double                 tolerance,
                          bool                   meta);
// -------------------------------------------------------------------------------- 

/**
 * @brief Find the minimum element in a double tensor.
 *
 * Scans all len populated elements and writes the smallest value into
 * the caller-provided output.  Uses a SIMD fast path when available
 * (SSE2/SSSE3/SSE4.1/AVX/AVX2/AVX-512F on x86-64,
 * SVE/SVE2 on AArch64) and falls back to scalar iteration otherwise.
 * NEON uses scalar (no horizontal f64 min intrinsic).
 *
 * NaN semantics — propagate:
 *   If any element is NaN, the result written to *value is NaN and the
 *   function returns NO_ERROR.  Callers can use isnan(*value) to detect
 *   this case.  This matches NumPy's np.min behavior.
 *
 * IEEE 754 special values:
 *   - -INFINITY is handled correctly and triggers an early exit (nothing
 *     can be smaller).
 *   - +INFINITY is treated as a normal large value.
 *   - -0.0 and +0.0 compare equal per IEEE 754; either may be returned.
 *
 * All ISAs use separate NaN tracking because IEEE 754 MINPD/minNum
 * semantics return the non-NaN operand when one input is NaN.
 *
 * Works on both TENSOR_STRUCT and ARRAY_STRUCT modes — the scan always
 * covers exactly t->base->len elements.
 *
 * @param t      Pointer to the source double tensor. Must not be NULL.
 * @param value  Pointer to a double to receive the minimum value.
 *               Must not be NULL.  May be NaN if any element was NaN.
 *
 * @return NO_ERROR on success (including NaN propagation), or one of:
 *         - NULL_POINTER  if t, t->base, or value is NULL
 *         - EMPTY         if t->base->data is NULL or t->base->len == 0
 *
 * @code{.c}
 * double min_val;
 * error_code_t err = min_double_tensor(arr, &min_val);
 * if (err != NO_ERROR) {
 *     fprintf(stderr, "%s\n", error_to_string(err));
 * } else if (isnan(min_val)) {
 *     printf("Tensor contains NaN\n");
 * } else {
 *     printf("Minimum: %g\n", min_val);
 * }
 * @endcode
 */
error_code_t min_double_tensor(const double_tensor_t* t, double* value);
// --------------------------------------------------------------------------------

/**
 * @brief Computes the maximum value of a double tensor.
 *
 * Searches all populated elements of the tensor and returns the
 * largest double-precision floating-point value through the
 * output pointer.
 *
 * This function supports both ARRAY_STRUCT and TENSOR_STRUCT modes.
 * For multidimensional tensors, the maximum is computed across all
 * elements regardless of the dimensionality or shape of the tensor.
 * For dynamically allocated arrays, only populated elements are
 * considered, not unused allocated capacity.
 *
 * The implementation utilizes architecture-specific SIMD instructions
 * when supported by the target processor, with a scalar fallback
 * otherwise. The appropriate implementation is selected at compile
 * time.
 *
 * NaN (Not a Number) values are ignored when computing the maximum.
 * If all populated elements are NaN, negative infinity (-INFINITY)
 * is returned with a status of NO_ERROR.
 *
 * Positive and negative infinity are treated as valid floating-point
 * values. The function may terminate early if positive infinity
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
 * @param[in] t Pointer to the double tensor to be evaluated.
 * @param[out] value Pointer to a double variable in which the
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
 * @note The maximum is computed using double-precision floating-point
 *       comparisons over the range -INFINITY to INFINITY.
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
 * SIMD acceleration may reduce the number of comparison instructions.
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
 * double_tensor_expect_t result = init_double_array(6u, false, alloc);
 *
 * if (result.has_value) {
 *     double_tensor_t* arr = result.u.value;
 *
 *     push_back_double_array(arr, -15.125);
 *     push_back_double_array(arr, -10.0625);
 *     push_back_double_array(arr, NAN);
 *     push_back_double_array(arr, -80.75);
 *     push_back_double_array(arr, -5.03125);
 *     push_back_double_array(arr, -7.25);
 *
 *     double max_val;
 *
 *     if (max_double_tensor(arr, &max_val) == NO_ERROR) {
 *         printf("Maximum: %.5f\n", max_val);
 *     }
 *
 *     return_double_tensor(arr);
 * }
 *
 * // Expected output: Maximum: -5.03125
 * @endcode
 *
 * @see min_double_tensor
 */
error_code_t max_double_tensor(const double_tensor_t* t, double* value);
// -------------------------------------------------------------------------------- 

/**
 * @brief Computes the sum of all elements in a double-precision
 *        floating-point tensor.
 *
 * Computes the arithmetic sum of all elements in the specified
 * tensor using native double-precision floating-point arithmetic.
 * The operation utilizes SIMD acceleration when supported by the
 * target architecture, with a portable scalar implementation
 * provided as a fallback.
 *
 * All accumulation, horizontal reduction, and scalar remainder
 * operations utilize the double data type without explicit widening
 * to long double precision. This preserves the requested arithmetic
 * precision and avoids introducing dependencies on extended-precision
 * floating-point hardware.
 *
 * Numerical overflow detection is performed throughout the
 * summation operation, including SIMD lane accumulation,
 * horizontal reduction, and scalar remainder processing.
 *
 * Numerical overflow is detected when the addition of two finite
 * floating-point operands produces positive or negative infinity.
 * If numerical overflow is detected, the operation terminates
 * immediately and returns NUMERIC_OVERFLOW without modifying the
 * caller's output variable.
 *
 * Unlike integer summation, floating-point summation is subject
 * to rounding errors and is not associative. Consequently, the
 * computed result and numerical overflow behavior may vary
 * between scalar and SIMD implementations due to differences
 * in the order of arithmetic operations.
 *
 * @param[in] t Pointer to the double-precision floating-point
 *              tensor whose elements are to be summed.
 * @param[out] value Pointer to a double variable in which the
 *                   computed sum will be stored upon successful
 *                   completion.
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
 *                          infinity during accumulation or reduction.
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
 *   - Positive numerical overflow occurs during SIMD lane
 *     accumulation.
 *   - Negative numerical overflow occurs during SIMD lane
 *     accumulation.
 *   - Numerical overflow occurs during horizontal reduction
 *     of SIMD accumulator lanes.
 *   - Numerical overflow occurs during scalar accumulation
 *     or scalar remainder processing.
 *
 * @par Floating-Point Special Values
 * Infinity and NaN supplied as tensor elements are supported
 * according to IEEE 754 floating-point arithmetic.
 *
 * Provided that no finite arithmetic overflow is detected during
 * the operation, the following behavior applies:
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
 * All arithmetic is expressed using the double data type.
 * No explicit conversions to long double are performed.
 *
 * The implementation does not utilize compensated summation,
 * extended-precision accumulators, or exact mathematical
 * accumulation.
 *
 * Consequently, the computed result may be affected by rounding
 * errors, cancellation, loss of significance, and the order
 * in which tensor elements are accumulated.
 *
 * Bit-for-bit numerical equivalence between different SIMD
 * architectures and the scalar implementation is not guaranteed.
 *
 * @par Numerical Overflow Behavior
 * Numerical overflow is detected during the arithmetic operations
 * actually performed by the selected implementation rather than
 * by evaluating the final exact mathematical sum.
 *
 * An intermediate arithmetic operation may overflow even when
 * the final exact mathematical sum would be representable by
 * the double data type.
 *
 * Subsequent elements are not processed after numerical overflow
 * has been detected. Therefore, subsequent positive or negative
 * elements cannot cancel a previously detected overflow.
 *
 * Because SIMD implementations may accumulate tensor elements
 * in a different order than the scalar implementation, numerical
 * overflow behavior may differ between target architectures.
 *
 * A mathematical result slightly outside the finite double range
 * may round to DBL_MAX or -DBL_MAX without producing infinity.
 * Such a result does not constitute detected numerical overflow
 * under this implementation.
 *
 * @par Floating-Point Environment Requirements
 * The numerical behavior and overflow detection described by
 * this function assume the following conditions:
 *
 * - IEEE 754 binary64 floating-point representation.
 * - Round-to-nearest, ties-to-even floating-point rounding mode.
 * - Floating-point exception traps are disabled.
 * - Compiler optimizations preserve NaN and infinity semantics.
 * - Compiler optimizations do not introduce uncontrolled
 *   reassociation of floating-point arithmetic.
 * - The compiler and target architecture provide appropriate
 *   control of excess floating-point evaluation precision.
 *
 * Compiler options such as -ffast-math, -ffinite-math-only,
 * and -Ofast may invalidate numerical overflow detection
 * and special-value handling.
 *
 * Directed rounding modes may cause overflowing arithmetic
 * operations to produce finite saturated results rather than
 * infinity. Detection of such overflow is not guaranteed.
 *
 * Processor-specific flush-to-zero and denormals-are-zero modes
 * may affect the processing of subnormal floating-point values.
 *
 * This function does not modify the floating-point rounding mode,
 * configure floating-point exception traps, or clear and restore
 * floating-point exception status flags.
 *
 * @par Architecture Compatibility
 * SIMD acceleration is provided for supported x86 and ARM
 * architectures that implement native double-precision
 * vector arithmetic.
 *
 * Supported SIMD implementations include:
 *
 * - SSE2
 * - SSE3
 * - SSE4.1
 * - AVX
 * - AVX2
 * - AVX-512F
 * - AArch64 NEON
 * - ARM SVE
 * - ARM SVE2
 *
 * ARM32 NEON does not provide native double-precision SIMD
 * arithmetic. Consequently, ARM32 NEON targets utilize the
 * scalar double-precision implementation.
 *
 * Architectures without supported double-precision SIMD
 * capabilities also utilize the scalar implementation.
 *
 * No conversion to single-precision arithmetic is performed
 * when double-precision SIMD hardware is unavailable.
 *
 * @note The input tensor is not modified by this operation,
 *       provided the output variable does not alias tensor storage.
 * @note If an error is returned, the variable referenced by value
 *       remains unchanged, provided value is a valid pointer.
 * @note A computed result equal to DBL_MAX or -DBL_MAX is valid
 *       and does not constitute numerical overflow.
 * @note A non-empty tensor containing only zero-valued elements
 *       successfully returns a numerical sum of zero.
 * @note The sign of a zero-valued result is not guaranteed.
 * @note Numerical overflow is reported rather than returning
 *       an infinity generated by the addition of finite operands.
 * @note Only elements within the logical length of the tensor
 *       are included in the summation. Unused allocated capacity
 *       is ignored.
 * @note SIMD implementations use unaligned memory loads where
 *       applicable. Special SIMD memory alignment is not required.
 * @note SIMD instruction selection is determined at compile time
 *       based on the supported target architecture.
 * @note SIMD accumulator lanes are horizontally reduced using
 *       checked scalar double-precision arithmetic.
 * @note This function does not require explicit extended-precision
 *       floating-point arithmetic.
 * @note This function does not allocate or deallocate dynamic
 *       memory.
 * @note This function does not utilize variable-length arrays
 *       or recursion.
 *
 * @par Time Complexity
 * O(n), where n is the number of elements in the tensor.
 *
 * SIMD acceleration allows multiple elements to be processed
 * simultaneously. The operation may terminate before processing
 * all tensor elements if numerical overflow is detected.
 *
 * @par Space Complexity
 * O(1), as the amount of auxiliary storage is independent of
 * the number of elements in the tensor.
 *
 * SIMD implementations utilize a fixed-size local array for
 * checked horizontal reduction. The size of this array is
 * determined by the supported SIMD architecture.
 *
 * @par Example
 * @code{.c}
 * #include <stdio.h>
 * #include "c_double.h"
 *
 * double_tensor_t* t = _make_double_array(8u, false);
 *
 * if (t != NULL) {
 *     push_back_double_array(t, 10.0);
 *     push_back_double_array(t, -5.0);
 *     push_back_double_array(t, 2.5);
 *     push_back_double_array(t, -1.0);
 *
 *     double value = 0.0;
 *
 *     error_code_t err = sum_double_tensor(t, &value);
 *
 *     if (err == NO_ERROR) {
 *         printf("Sum: %.2f\n", value);
 *     } else if (err == NUMERIC_OVERFLOW) {
 *         printf("Numerical overflow detected.\n");
 *     } else {
 *         printf("Unable to compute tensor sum.\n");
 *     }
 *
 *     return_double_tensor(t);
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
 * double_tensor_t* t = _make_double_array(4u, false);
 *
 * if (t != NULL) {
 *     push_back_double_array(t, DBL_MAX);
 *     push_back_double_array(t, DBL_MAX);
 *
 *     double value = 123.0;
 *
 *     error_code_t err = sum_double_tensor(t, &value);
 *
 *     if (err == NUMERIC_OVERFLOW) {
 *         // value remains equal to 123.0.
 *     }
 *
 *     return_double_tensor(t);
 * }
 * @endcode
 *
 * @par Floating-Point Infinity Example
 * @code{.c}
 * #include <math.h>
 *
 * double_tensor_t* t = _make_double_array(4u, false);
 *
 * if (t != NULL) {
 *     push_back_double_array(t, (double)INFINITY);
 *     push_back_double_array(t, 10.0);
 *
 *     double value = 0.0;
 *
 *     error_code_t err = sum_double_tensor(t, &value);
 *
 *     if (err == NO_ERROR) {
 *         // value is positive infinity.
 *     }
 *
 *     return_double_tensor(t);
 * }
 * @endcode
 *
 * @par Numerical Boundary Behavior
 * The following examples assume the documented floating-point
 * environment and that no unrelated arithmetic overflow occurs.
 *
 * | Tensor Elements          | Return Code      | Result     |
 * |--------------------------|------------------|------------|
 * | 1.0, 2.0, 3.0            | NO_ERROR         | 6.0        |
 * | -1.0, -2.0, -3.0         | NO_ERROR         | -6.0       |
 * | 1.0, -1.0                | NO_ERROR         | Zero       |
 * | 0.0, 0.0, 0.0            | NO_ERROR         | Zero       |
 * | DBL_MAX                  | NO_ERROR         | DBL_MAX    |
 * | -DBL_MAX                 | NO_ERROR         | -DBL_MAX   |
 * | DBL_MAX, 0.0             | NO_ERROR         | DBL_MAX    |
 * | DBL_MAX, 1.0             | NO_ERROR         | DBL_MAX    |
 * | DBL_MAX, -DBL_MAX        | NO_ERROR         | Zero       |
 * | DBL_MAX, DBL_MAX         | NUMERIC_OVERFLOW | Unchanged  |
 * | -DBL_MAX, -DBL_MAX       | NUMERIC_OVERFLOW | Unchanged  |
 * | DBL_MIN, DBL_MIN         | NO_ERROR         | 2*DBL_MIN  |
 * | INFINITY, 1.0            | NO_ERROR         | INFINITY   |
 * | -INFINITY, 1.0           | NO_ERROR         | -INFINITY  |
 * | INFINITY, INFINITY       | NO_ERROR         | INFINITY   |
 * | -INFINITY, -INFINITY     | NO_ERROR         | -INFINITY  |
 * | INFINITY, -INFINITY      | NO_ERROR         | NaN        |
 * | NAN, 1.0                 | NO_ERROR         | NaN        |
 *
 * @see min_double_tensor
 * @see max_double_tensor
 * @see sum_float_tensor
 * @see sum_ldouble_tensor
 * @see push_back_double_array
 * @see return_double_tensor
 */
error_code_t sum_double_tensor(const double_tensor_t* t,
                               double* value);
// -------------------------------------------------------------------------------- 

/**
 * @brief Computes the arithmetic mean of all elements in a
 *        double-precision floating-point tensor.
 *
 * Computes the arithmetic mean of the elements in the specified
 * tensor by dividing the sum of all elements by the logical
 * number of elements in the tensor.
 *
 * The summation operation is performed using sum_double_tensor(),
 * which utilizes architecture-specific SIMD instructions where
 * supported and scalar arithmetic otherwise.
 *
 * All arithmetic is performed using native double precision.
 * No explicit widening to long double precision or narrowing
 * to float precision is performed.
 *
 * @param[in] t Pointer to the double tensor whose arithmetic
 *              mean is to be computed.
 * @param[out] value Pointer to a double variable in which the
 *                   computed arithmetic mean will be stored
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
 *   - Numerical overflow is detected by sum_double_tensor()
 *     during the accumulation of tensor elements.
 *
 * Errors returned by sum_double_tensor() are propagated directly
 * to the caller without modifying the output variable.
 *
 * @par Numerical Precision
 * The summation and division operations utilize native double
 * arithmetic without explicit conversion to a higher- or
 * lower-precision floating-point data type.
 *
 * Floating-point summation is not associative. Consequently,
 * the computed arithmetic mean may be affected by rounding
 * errors, cancellation, loss of significance, and the order
 * in which tensor elements are accumulated.
 *
 * The underlying summation order may vary depending on the
 * selected SIMD architecture and register width. Bit-for-bit
 * numerical equivalence across architectures is not guaranteed.
 *
 * The logical tensor length is explicitly converted from size_t
 * to double before performing the division.
 *
 * On IEEE 754 binary64 platforms, integer tensor lengths greater
 * than 2^53 may not be exactly representable as double values.
 * Consequently, conversion of the tensor length may introduce
 * additional rounding error into the computed arithmetic mean.
 *
 * No compensated summation, extended-precision accumulation,
 * or overflow-resistant averaging algorithm is utilized.
 *
 * @par Numerical Overflow Behavior
 * Numerical overflow detection is inherited from
 * sum_double_tensor().
 *
 * An intermediate summation operation may overflow even when
 * the final exact mathematical arithmetic mean would be
 * representable by the double data type.
 *
 * For example, a tensor containing two elements equal to
 * DBL_MAX has a mathematical arithmetic mean of DBL_MAX.
 * However, summing the two elements produces numerical overflow
 * under the documented floating-point environment.
 *
 * In this situation, the function returns NUMERIC_OVERFLOW
 * without performing the division and without modifying the
 * caller's output variable.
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
 * by sum_double_tensor(), including:
 *
 * - IEEE 754-compatible binary64 arithmetic.
 * - Round-to-nearest, ties-to-even rounding mode.
 * - Disabled floating-point exception traps.
 * - Compiler optimizations that preserve NaN and infinity
 *   semantics.
 * - Compiler optimizations that preserve the intended native
 *   floating-point precision.
 *
 * Compiler options such as -ffast-math, -ffinite-math-only,
 * and -Ofast may invalidate numerical overflow detection
 * and special-value handling.
 *
 * Processor-specific flush-to-zero and denormals-are-zero
 * modes may affect subnormal inputs and results.
 *
 * Floating-point exception status flags are not cleared
 * or restored by this function.
 *
 * @par Architecture Compatibility
 * SIMD acceleration is inherited from sum_double_tensor().
 * No additional architecture-specific SIMD implementation
 * is required to compute the arithmetic mean.
 *
 * Platforms without native double-precision SIMD support
 * utilize the scalar summation implementation.
 *
 * The final division is performed using scalar double
 * arithmetic.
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
 *       performed by sum_double_tensor().
 * @note Conversion of the tensor length to double may introduce
 *       rounding error for sufficiently large tensors.
 * @note No additional traversal of the tensor is performed
 *       after summation.
 * @note This function does not allocate or deallocate dynamic
 *       memory.
 * @note This function does not utilize variable-length arrays
 *       or recursion.
 *
 * @par Time Complexity
 * O(n), where n is the number of elements in the tensor.
 *
 * The computational complexity is dominated by the underlying
 * summation operation. Only one additional scalar division
 * is required after successful summation.
 *
 * @par Space Complexity
 * O(1), as auxiliary storage requirements are independent
 * of the number of tensor elements.
 *
 * @par Example
 * @code{.c}
 * #include <stdio.h>
 * #include "c_double.h"
 *
 * double_tensor_t* t = _make_double_array(8u, false);
 *
 * if (t != NULL) {
 *     push_back_double_array(t, 10.0);
 *     push_back_double_array(t, 20.0);
 *     push_back_double_array(t, 30.0);
 *     push_back_double_array(t, 40.0);
 *
 *     double value = 0.0;
 *
 *     error_code_t err = avg_double_tensor(t, &value);
 *
 *     if (err == NO_ERROR) {
 *         printf("Average: %.2f\n", value);
 *     } else if (err == NUMERIC_OVERFLOW) {
 *         printf("Numerical overflow detected.\n");
 *     } else {
 *         printf("Unable to compute tensor average.\n");
 *     }
 *
 *     return_double_tensor(t);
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
 * double_tensor_t* t = _make_double_array(4u, false);
 *
 * if (t != NULL) {
 *     push_back_double_array(t, DBL_MAX);
 *     push_back_double_array(t, DBL_MAX);
 *
 *     double value = 123.0;
 *
 *     error_code_t err = avg_double_tensor(t, &value);
 *
 *     if (err == NUMERIC_OVERFLOW) {
 *         // value remains equal to 123.0.
 *     }
 *
 *     return_double_tensor(t);
 * }
 * @endcode
 *
 * @par Numerical Boundary Behavior
 * The following examples assume the documented floating-point
 * environment.
 *
 * | Tensor Elements       | Return Code      | Result      |
 * |-----------------------|------------------|-------------|
 * | 10.0, 20.0            | NO_ERROR         | 15.0        |
 * | -10.0, -20.0          | NO_ERROR         | -15.0       |
 * | 10.0, -10.0           | NO_ERROR         | Zero        |
 * | 0.0, 0.0              | NO_ERROR         | Zero        |
 * | DBL_MAX               | NO_ERROR         | DBL_MAX     |
 * | DBL_MAX, 0.0          | NO_ERROR         | DBL_MAX / 2 |
 * | DBL_MAX, DBL_MAX      | NUMERIC_OVERFLOW | Unchanged   |
 * | -DBL_MAX, -DBL_MAX    | NUMERIC_OVERFLOW | Unchanged   |
 * | INFINITY, 1.0         | NO_ERROR         | INFINITY    |
 * | -INFINITY, 1.0        | NO_ERROR         | -INFINITY   |
 * | INFINITY, -INFINITY   | NO_ERROR         | NaN         |
 * | NAN, 1.0              | NO_ERROR         | NaN         |
 *
 * @see sum_double_tensor
 * @see min_double_tensor
 * @see max_double_tensor
 * @see avg_float_tensor
 * @see avg_ldouble_tensor
 * @see push_back_double_array
 * @see return_double_tensor
 */
error_code_t avg_double_tensor(const double_tensor_t* t,
                               double* value);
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
 *        a double tensor.
 *
 * @details
 * Computes the standard deviation of the elements within the logical
 * length of a double tensor using a two-pass algorithm. The first pass
 * calculates the arithmetic mean using avg_double_tensor(). The second
 * pass calculates the sum of the squared deviations from the mean
 * using architecture-specific SIMD instructions where supported.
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
 *     Pointer to the constant double tensor containing the elements
 *     for which the standard deviation is to be calculated.
 *
 * @param[in] type
 *     Specifies the type of standard deviation to calculate.
 *     Supported values are:
 *     - STDEV_POPULATION: Population standard deviation.
 *     - STDEV_SAMPLE: Sample standard deviation.
 *
 * @param[out] value
 *     Pointer to a double variable in which the calculated standard
 *     deviation will be stored. The value referenced by this pointer
 *     remains unchanged if an error is returned.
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
 *     standard deviation was requested for a tensor containing fewer
 *     than two elements.
 *
 * @retval NUMERIC_OVERFLOW
 *     An intermediate floating-point arithmetic operation involving
 *     finite operands produced an infinite result during calculation
 *     of the arithmetic mean or sum of squared deviations.
 *
 * @par Numerical Precision
 * All arithmetic operations are performed using native double-precision
 * floating-point arithmetic. Intermediate values are not intentionally
 * promoted to long double precision or reduced to float precision.
 *
 * The square root of the calculated variance is evaluated using
 * sqrt(), preserving the native double result type.
 *
 * The two-pass algorithm reduces susceptibility to catastrophic
 * cancellation relative to algorithms that calculate variance by
 * subtracting the square of the arithmetic mean from the arithmetic
 * mean of the squared elements.
 *
 * However, the calculation does not employ compensated summation,
 * scaled sum-of-squares accumulation, or extended-precision
 * intermediate arithmetic.
 *
 * On IEEE 754 binary64 platforms, double-precision arithmetic
 * provides 53 bits of significand precision, corresponding to
 * approximately 15 to 17 significant decimal digits.
 *
 * Conversion of the tensor length, or tensor length minus one, to
 * double may introduce rounding when the divisor exceeds the range
 * over which consecutive integers are exactly representable in
 * double-precision floating-point arithmetic.
 *
 * For IEEE 754 binary64, this range extends through 2^53.
 *
 * For sample standard deviation, subtraction of one from the tensor
 * length is performed using integer arithmetic before conversion
 * to double to avoid unnecessary floating-point rounding.
 *
 * @par Numerical Overflow
 * Numerical overflow is detected during the following operations:
 * - Summation of tensor elements during calculation of the mean.
 * - Subtraction of the arithmetic mean from a tensor element.
 * - Multiplication of a deviation by itself.
 * - Accumulation of squared deviations.
 * - Horizontal reduction of SIMD partial accumulators.
 *
 * If an arithmetic operation involving finite operands produces
 * an infinite result, NUMERIC_OVERFLOW is returned and the output
 * variable remains unchanged.
 *
 * For valid finite intermediate results, division by the population
 * or sample divisor cannot produce overflow because the divisor is
 * greater than or equal to one.
 *
 * Similarly, taking the square root of a finite, nonnegative
 * variance cannot produce numerical overflow.
 *
 * @warning
 * The mathematical standard deviation may be representable as a
 * double even when an intermediate arithmetic operation exceeds the
 * representable range of the double data type.
 *
 * For example, the population standard deviation of a tensor
 * containing 1.0e200 and -1.0e200 is approximately 1.0e200.
 * However, the squared deviations exceed DBL_MAX, causing this
 * function to return NUMERIC_OVERFLOW.
 *
 * Similarly, overflow may occur during calculation of the arithmetic
 * mean even when the mathematical mean and standard deviation are
 * both representable.
 *
 * For example, a tensor containing two elements equal to DBL_MAX
 * has a mathematical standard deviation of zero. However, the
 * intermediate summation exceeds the representable range of double,
 * causing the function to return NUMERIC_OVERFLOW.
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
 * For example, a tensor containing 1.0e-200 and -1.0e-200 has a
 * representable mathematical population standard deviation of
 * approximately 1.0e-200 on an IEEE 754 binary64 platform.
 * However, the squared deviations underflow to zero, causing
 * the function to return a standard deviation of zero with NO_ERROR.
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
 * - A tensor containing both positive and negative infinity produces
 *   a NaN standard deviation.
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
 * @par SIMD Compatibility
 * The calculation utilizes architecture-specific SIMD implementations
 * where supported by the target platform, including:
 * - SSE2: Two double elements per vector.
 * - SSE3: Two double elements per vector.
 * - SSE4.1: Two double elements per vector.
 * - AVX: Four double elements per vector.
 * - AVX2: Four double elements per vector.
 * - AVX512F: Eight double elements per vector.
 * - ARM NEON (AArch64): Two double elements per vector.
 * - ARM SVE: Runtime-dependent vector length.
 * - ARM SVE2: Runtime-dependent vector length.
 *
 * A scalar implementation is provided for platforms that do not
 * support the applicable double-precision SIMD instructions.
 *
 * In particular, AArch32 NEON platforms use the scalar fallback
 * because AArch32 NEON does not provide the required vectorized
 * double-precision floating-point arithmetic instructions.
 *
 * SIMD implementations process multiple squared deviations
 * simultaneously using independent floating-point accumulators.
 * Partial accumulators are subsequently combined using checked
 * scalar addition.
 *
 * Elements remaining after full-vector processing are evaluated
 * using checked scalar arithmetic.
 *
 * SIMD loads do not require vector-aligned input data. The input
 * data must still satisfy the alignment requirements of the
 * underlying double data type.
 *
 * Differences in SIMD register widths and accumulation order may
 * produce numerical differences between architectures.
 * Bitwise-identical results across architectures are not guaranteed.
 *
 * Differences in accumulation order may also cause intermediate
 * numerical overflow to be detected on one architecture but not
 * another for the same input tensor.
 *
 * Fused multiply-add operations are intentionally avoided to
 * preserve separately rounded multiplication and addition
 * operations and permit intermediate overflow detection.
 *
 * @par Floating-Point Environment
 * The numerical behavior described by this function assumes:
 * - IEEE 754 binary64 floating-point representation.
 * - Round-to-nearest, ties-to-even arithmetic.
 * - Disabled floating-point exception traps.
 * - Compiler optimizations that preserve NaN and infinity semantics.
 * - Disabled floating-point multiplication and addition contraction.
 * - No unintended excess intermediate arithmetic precision.
 *
 * Floating-point environments that use alternative rounding modes,
 * flush-to-zero behavior, or reduced numerical precision may
 * produce different results.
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
 *
 * The function performs two traversals of the tensor. The first
 * traversal calculates the arithmetic mean and the second calculates
 * the sum of squared deviations.
 *
 * Architecture-specific SIMD implementations may use fixed-size
 * temporary arrays to perform checked horizontal reduction of
 * vector accumulators.
 *
 * On SVE and SVE2 platforms, the maximum temporary array contains
 * 32 double elements, corresponding to the maximum architectural
 * vector width of 2048 bits.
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
 * double_tensor_t* arr = _make_double_array(8u, false);
 *
 * if (arr != NULL) {
 *     push_back_double_array(arr, 10.0);
 *     push_back_double_array(arr, 20.0);
 *     push_back_double_array(arr, 30.0);
 *     push_back_double_array(arr, 40.0);
 *
 *     double value = 0.0;
 *
 *     error_code_t err = stdev_double_tensor(
 *         arr,
 *         STDEV_POPULATION,
 *         &value
 *     );
 *
 *     if (err == NO_ERROR) {
 *         printf("Population standard deviation: %.12f\n",
 *                value);
 *     }
 *
 *     return_double_tensor(arr);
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
 * double_tensor_t* arr = _make_double_array(8u, false);
 *
 * if (arr != NULL) {
 *     push_back_double_array(arr, 10.0);
 *     push_back_double_array(arr, 20.0);
 *     push_back_double_array(arr, 30.0);
 *     push_back_double_array(arr, 40.0);
 *
 *     double value = 0.0;
 *
 *     error_code_t err = stdev_double_tensor(
 *         arr,
 *         STDEV_SAMPLE,
 *         &value
 *     );
 *
 *     if (err == NO_ERROR) {
 *         printf("Sample standard deviation: %.12f\n",
 *                value);
 *     }
 *
 *     return_double_tensor(arr);
 * }
 * @endcode
 *
 * Expected output:
 * @code{.unparsed}
 * Sample standard deviation: 12.909944487358
 * @endcode
 *
 * @par Example: Numerical Overflow
 * @code{.c}
 * double_tensor_t* arr = _make_double_array(2u, false);
 *
 * if (arr != NULL) {
 *     push_back_double_array(arr, 1.0e200);
 *     push_back_double_array(arr, -1.0e200);
 *
 *     double value = -1.0;
 *
 *     error_code_t err = stdev_double_tensor(
 *         arr,
 *         STDEV_POPULATION,
 *         &value
 *     );
 *
 *     if (err == NUMERIC_OVERFLOW) {
 *         printf("Numerical overflow detected.\n");
 *         printf("Output remains unchanged: %.1f\n", value);
 *     }
 *
 *     return_double_tensor(arr);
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
 * @see sum_double_tensor
 * @see avg_double_tensor
 * @see min_double_tensor
 * @see max_double_tensor
 * @see stdev_float_tensor
 * @see stdev_ldouble_tensor
 * @see push_back_double_array
 * @see return_double_tensor
 */
error_code_t stdev_double_tensor(
    const double_tensor_t* t,
    stdev_type_t type,
    double* value
);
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
 * push_back_double_tensor(arr, 0.0f);   // arr = [0]
 * set_double_tensor_index(arr, 0u, 99.0f);   // arr = [99]
 * @endcode
 */
static inline error_code_t set_double_tensor_index(double_tensor_t* t,
                                                  size_t index,
                                                  double data) {
    if (t == NULL) return NULL_POINTER;
    return set_tensor_index(t->base, index, &data, DOUBLE_TYPE);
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
 * // For a 3x3 double matrix initialised via init_tensor
 * size_t idx[] = { 1u, 2u };
 * set_double_tensor_nd_index(mat, idx, 42.0f);   // mat[1][2] = 42
 * @endcode
 */
static inline error_code_t set_double_tensor_nd_index(double_tensor_t* t,
                                                     const size_t* idx,
                                                     double data) {
    if (t == NULL) return NULL_POINTER;
    return set_tensor_nd_index(t->base, idx, &data, DOUBLE_TYPE);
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
 * push_back_double_tensor(arr, 10.0f);
 * push_back_double_tensor(arr, 20.0f);
 * // arr = [10, 20], len == 2
 * @endcode
 */
static inline error_code_t push_back_double_array(double_tensor_t* t,
                                                 double data) {
    if (t == NULL) return NULL_POINTER;
    return push_back_tensor(t->base, &data, DOUBLE_TYPE);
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
 * push_back_double_tensor(arr, 10.0f);
 * push_front_double_tensor(arr, 99.0f);
 * // arr = [99, 10]
 * @endcode
 */
static inline error_code_t push_front_double_array(double_tensor_t* t,
                                                  double data) {
    if (t == NULL) return NULL_POINTER;
    return push_front_tensor(t->base, &data, DOUBLE_TYPE);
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
 * push_at_double_tensor(arr, 99.0f, 1);
 * // arr = [10, 99, 20, 30]
 * @endcode
 */
static inline error_code_t push_at_double_array(double_tensor_t* t,
                                               double data,
                                               size_t index) {
    if (t == NULL) return NULL_POINTER;
    return push_at_tensor(t->base, &data, index, DOUBLE_TYPE);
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
 * double val;
 * pop_back_double_tensor(arr, &val);   // val == 30, arr = [10, 20]
 * pop_back_double_tensor(arr, NULL);   // discard, arr = [10]
 * @endcode
 */
static inline error_code_t pop_back_double_array(double_tensor_t* t,
                                                double* out) {
    if (t == NULL) return NULL_POINTER;
    return pop_back_tensor(t->base, out, DOUBLE_TYPE);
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
 * double val;
 * pop_front_double_tensor(arr, &val);   // val == 10, arr = [20, 30]
 * @endcode
 */
static inline error_code_t pop_front_double_array(double_tensor_t* t,
                                                 double* out) {
    if (t == NULL) return NULL_POINTER;
    return pop_front_tensor(t->base, out, DOUBLE_TYPE);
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
 * double val;
 * pop_at_double_tensor(arr, &val, 2u);   // val == 30, arr = [10, 20, 40]
 * @endcode
 */
static inline error_code_t pop_at_double_array(double_tensor_t* t,
                                              double* out,
                                              size_t index) {
    if (t == NULL) return NULL_POINTER;
    return pop_at_tensor(t->base, out, index, DOUBLE_TYPE);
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
 * double val;
 * get_double_tensor_index(arr, 1u, &val);   // val == 20
 * @endcode
 */
static inline error_code_t get_double_tensor_index(const double_tensor_t* t,
                                                  size_t index,
                                                  double* out) {
    if (t == NULL || out == NULL) return NULL_POINTER;
    return get_tensor_index(t->base, index, out, DOUBLE_TYPE);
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
 * // For a 3x3 double matrix
 * size_t idx[] = { 1u, 2u };
 * double val;
 * get_double_tensor_nd_index(mat, idx, &val);   // val = mat[1][2]
 * @endcode
 */
static inline error_code_t get_double_tensor_nd_index(const double_tensor_t* t,
                                                     const size_t* idx,
                                                     double* out) {
    if (t == NULL || idx == NULL || out == NULL) return NULL_POINTER;
    return get_tensor_nd_index(t->base, idx, out, DOUBLE_TYPE);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Compute the cumulative sum of a double-precision floating-point tensor.
 *
 * Computes the inclusive cumulative sum (prefix sum) of all elements
 * in the specified tensor and stores the results in a newly allocated
 * one-dimensional array of type double_tensor_t.
 *
 * The input tensor may have any dimensionality and may be configured
 * in either TENSOR_STRUCT or ARRAY_STRUCT mode. Elements are traversed
 * in contiguous row-major memory order, independent of the shape or
 * dimensionality of the input tensor.
 *
 * Each element in the resulting array is computed as:
 *
 * @f[
 *     y_i = \sum_{j=0}^{i} x_j
 * @f]
 *
 * where @f$x_j@f$ represents an element of the input tensor and
 * @f$y_i@f$ represents an element of the resulting array.
 *
 * The resulting array is allocated using the allocator supplied by
 * the caller. Its capacity and populated length are equal to the
 * populated length of the input tensor. Automatic capacity growth
 * is disabled.
 *
 * A long double accumulator is used internally to reduce the
 * accumulation of floating-point rounding errors on platforms
 * where long double provides greater precision than double.
 *
 * Each intermediate cumulative sum is converted to double precision
 * before being stored in the resulting array. The converted value
 * is not fed back into the accumulator.
 *
 * Consequently, the resulting cumulative sums may be more accurate
 * than those produced using a double-precision accumulator. However,
 * rounding errors may still occur during accumulation and conversion
 * to the output data type.
 *
 * On platforms where long double and double have equivalent
 * floating-point representations, no additional accumulation
 * precision or exponent range is provided.
 *
 * @par Floating-Point Range Overflow
 * If an intermediate cumulative sum exceeds DBL_MAX, positive
 * infinity is stored in the corresponding output element. If an
 * intermediate cumulative sum falls below -DBL_MAX, negative
 * infinity is stored in the corresponding output element.
 *
 * These range checks are performed before converting the accumulator
 * to double to avoid out-of-range floating-point narrowing conversions.
 *
 * Floating-point range overflow does not cause the function to return
 * NUMERIC_OVERFLOW.
 *
 * The internal long double accumulator is preserved when an output
 * element exceeds the finite range of double. Consequently,
 * subsequent input elements may bring the cumulative sum back
 * within the finite range of double, provided the accumulator
 * remains finite.
 *
 * Recovery from output range overflow depends on the exponent range
 * supported by long double on the target platform.
 *
 * If the internal accumulator itself overflows to infinity,
 * subsequent additions of finite values cannot restore a finite
 * cumulative sum under IEEE 754 arithmetic.
 *
 * @par NaN and Infinity Handling
 * Under IEEE 754 floating-point arithmetic, the following behavior
 * applies:
 *
 * - A NaN input causes the corresponding cumulative sum and all
 *   subsequent cumulative sums to be NaN.
 *
 * - Adding positive infinity to a finite accumulator produces
 *   positive infinity, which propagates through subsequent
 *   additions unless negative infinity or NaN is encountered.
 *
 * - Adding negative infinity to a finite accumulator produces
 *   negative infinity, which propagates through subsequent
 *   additions unless positive infinity or NaN is encountered.
 *
 * - Adding infinities of the same sign preserves the infinity
 *   and its sign.
 *
 * - Adding positive infinity and negative infinity produces
 *   NaN, which propagates through all subsequent cumulative sums.
 *
 * NaN and infinity are considered valid floating-point values and
 * do not cause the function to return an error.
 *
 * @param[in] t Pointer to the constant double-precision floating-point
 *              tensor whose cumulative sum is to be computed.
 * @param[in] alloc_v Allocator vtable used to allocate the resulting
 *                    array and its associated memory.
 *
 * @return double_tensor_expect_t Structure containing either the
 *         resulting cumulative sum array or an error code.
 *
 *         On success:
 *         - has_value is true.
 *         - u.value points to the newly allocated array.
 *
 *         On failure:
 *         - has_value is false.
 *         - u.error contains the corresponding error_code_t value.
 *
 * @par Error Conditions
 * The function returns the following error codes under the
 * specified conditions:
 *
 * - NULL_POINTER:
 *   - The input tensor pointer (t) is NULL.
 *   - The underlying base tensor pointer (t->base) is NULL.
 *
 * - EMPTY:
 *   - The underlying data pointer (t->base->data) is NULL.
 *   - The input tensor length (t->base->len) is zero.
 *
 * - Allocation errors:
 *   - Any error returned by init_double_array() is propagated
 *     directly to the caller.
 *
 * @pre Any non-NULL input tensor must be a valid, initialized
 *      double_tensor_t.
 * @pre The supplied allocator vtable must be valid.
 * @pre The documented NaN, infinity, and overflow behavior assumes
 *      IEEE 754-compatible floating-point arithmetic with
 *      non-trapping floating-point exceptions.
 *
 * @post On success, the resulting tensor has the following properties:
 *       - dtype == DOUBLE_TYPE
 *       - mode == ARRAY_STRUCT
 *       - ndim == 1
 *       - len == t->base->len
 *       - alloc == t->base->len
 *       - data_size == sizeof(double)
 *       - growth == false
 *       - shape[0] == t->base->len
 *       - strides[0] == sizeof(double)
 *
 * @note The input tensor is not modified by this operation.
 * @note The resulting array is independent of the input tensor.
 * @note The allocator used for the resulting array may differ from
 *       the allocator associated with the input tensor.
 * @note Positive, negative, and zero-valued elements are supported.
 * @note The resulting cumulative sum is not necessarily monotonic
 *       because negative input elements may decrease its value.
 * @note A non-empty tensor containing only zero-valued elements
 *       produces an array containing only zero-valued elements.
 * @note Only populated elements of the input tensor are processed.
 *       Unused allocated capacity is ignored.
 * @note A long double accumulator is used regardless of the
 *       dimensionality of the input tensor.
 * @note The output array retains the original double-precision
 *       floating-point data type.
 * @note The precision and exponent range of long double are
 *       platform dependent.
 * @note Additional accumulation precision is available when
 *       LDBL_MANT_DIG is greater than DBL_MANT_DIG.
 * @note A greater exponent range may permit recovery from
 *       intermediate output range overflow.
 * @note Floating-point results may vary between platforms due to
 *       differences in floating-point representation, evaluation
 *       precision, exponent range, and rounding modes.
 * @note The explicit output range checks produce infinity whenever
 *       the accumulator exceeds the finite range of double, even
 *       when ordinary floating-point rounding might otherwise
 *       produce DBL_MAX or -DBL_MAX.
 * @note This function uses a scalar implementation and does not
 *       require architecture-specific SIMD instructions.
 * @note No partially populated array is returned on failure.
 *
 * @warning The caller is responsible for releasing the resulting
 *          array using return_double_tensor().
 * @warning Compiler optimizations that disregard IEEE 754 semantics,
 *          such as -ffast-math, may alter NaN propagation, infinity
 *          handling, and floating-point rounding behavior.
 * @warning Floating-point emulation environments may not reproduce
 *          the full precision or exponent range of native long double
 *          arithmetic. Results obtained under such environments may
 *          differ from results obtained during native execution.
 *
 * @par Time Complexity
 * O(n), where n is the number of populated elements in the input
 * tensor. Each element is visited exactly once on successful
 * completion.
 *
 * @par Space Complexity
 * O(n) for the newly allocated output array and O(1) for auxiliary
 * working storage.
 *
 * @par Example
 * @code{.c}
 * #include "c_double.h"
 *
 * double_tensor_expect_t input =
 *     init_double_array(5u, false, heap_allocator());
 *
 * if (input.has_value) {
 *     double_tensor_t* t = input.u.value;
 *
 *     push_back_double_array(t, 1.5);
 *     push_back_double_array(t, 2.5);
 *     push_back_double_array(t, -1.0);
 *     push_back_double_array(t, 0.0);
 *     push_back_double_array(t, 3.5);
 *
 *     double_tensor_expect_t result =
 *         cum_sum_double_array(t, heap_allocator());
 *
 *     if (result.has_value) {
 *         double_tensor_t* cumulative = result.u.value;
 *
 *         // cumulative contains:
 *         // {1.5, 4.0, 3.0, 3.0, 6.5}
 *
 *         return_double_tensor(cumulative);
 *     } else {
 *         // Handle result.u.error.
 *     }
 *
 *     return_double_tensor(t);
 * }
 * @endcode
 *
 * @see init_double_array()
 * @see return_double_tensor()
 * @see sum_double_tensor()
 * @see cum_sum_float_array()
 * @see cum_sum_ldouble_array()
 */
double_tensor_expect_t cum_sum_double_array(
    const double_tensor_t* t,
    allocator_vtable_t alloc_v);
// --------------------------------------------------------------------------------
// ================================================================================ 
// ================================================================================ 
#ifdef __cplusplus
}
#endif /* cplusplus */
#endif /* c_double_H */
// ================================================================================
// ================================================================================
// eof
