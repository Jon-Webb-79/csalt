// ================================================================================
// ================================================================================
// - File:    c_uint64.h
// - Purpose: Describe the file purpose here
//
// Source Metadata
// - Author:  Jonathan A. Webb
// - Date:    March 06, 2026
// - Version: 1.0
// - Copyright: Copyright 2026, Jon Webb Inc.
// ================================================================================
// ================================================================================

#ifndef c_uint64_H
#define c_uint64_H

#include <stdint.h>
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
 * @brief Type-safe wrapper for a tensor containing uint64_t elements.
 *
 * Holds a pointer to the underlying generic tensor rather than embedding
 * it by value, which is required because tensor_t contains a flexible
 * array member and cannot legally appear as a struct member in C99/C11.
 * All generic tensor operations are reached through the base pointer.
 * Use the typed wrapper functions (init_uint64_array, push_back_uint64_tensor,
 * etc.) rather than accessing base directly.
 */
typedef struct {
    tensor_t* base; /**< Underlying generic tensor. Do not access directly. */
} uint64_tensor_t;

// --------------------------------------------------------------------------------

/**
 * @brief Expected-value return type for functions that produce a
 *        uint64_tensor_t.
 *
 * has_value must be checked before accessing either union member.
 *
 * @code{.c}
 * uint64_tensor_expect_t r = init_uint64_array(8, true, heap_allocator());
 * if (!r.has_value) { handle(r.u.error); }
 * uint64_tensor_t* a = r.u.value;
 * @endcode
 */
typedef struct {
    bool has_value;
    union {
        uint64_tensor_t* value;
        error_code_t    error;
    } u;
} uint64_tensor_expect_t;

// ================================================================================
// Initialization and teardown
// ================================================================================

/**
 * @brief Initialise a fixed-shape N-dimensional tensor of uint64_t elements.
 *
 * Allocates the underlying tensor_t via init_tensor and then allocates a
 * thin uint64_tensor_t wrapper struct through the same allocator. All slots
 * are zero-initialised at construction and considered live for the lifetime
 * of the tensor — len equals alloc equals the product of all shape
 * dimensions. Both allocations must be returned by calling
 * return_uint64_tensor when the tensor is no longer needed.
 *
 * @param ndim    Number of dimensions. Must be > 0 and <= 255.
 * @param shape   Array of ndim dimension sizes. Must not be NULL.
 *                Each shape[i] must be > 0.
 * @param alloc_v Allocator vtable for all memory operations.
 *                alloc_v.allocate must not be NULL.
 *
 * @return uint64_tensor_expect_t with has_value true on success.
 *         On failure has_value is false and u.error is set.
 *
 * @code{.c}
 * // Create a 3x4 matrix of uint64_t values
 * size_t shape[] = { 3u, 4u };
 * uint64_tensor_expect_t r = init_uint64_tensor(2u, shape, heap_allocator());
 * if (!r.has_value) { fprintf(stderr, "%s\n", error_to_string(r.u.error)); }
 * uint64_tensor_t* mat = r.u.value;
 *
 * // Write to element (1, 2)
 * size_t idx[] = { 1u, 2u };
 * set_uint64_tensor_nd_index(mat, idx, 42u);
 *
 * // Read it back
 * uint64_t val;
 * get_uint64_tensor_nd_index(mat, idx, &val);   // val == 42
 *
 * return_uint64_tensor(mat);
 * @endcode
 */
uint64_tensor_expect_t init_uint64_tensor(uint8_t            ndim,
                                          const size_t*      shape,
                                          allocator_vtable_t alloc_v);

// -------------------------------------------------------------------------------- 

/*
 * Allocator convention for uint64_tensor_t functions:
 *
 * init_uint64_array        — takes allocator_vtable_t by value. An allocator
 *                           is mandatory since there is no existing tensor to
 *                           inherit one from.
 *
 * copy_uint64_tensor       — takes allocator_vtable_t* (pointer). Pass NULL to
 * slice_uint64_tensor_array  inherit the allocator from the source tensor, or
 *                           a non-NULL pointer to use a different allocator.
 */
 
/**
 * @brief Initialise a dynamic 1-D array of uint64_t elements.
 *
 * Allocates the underlying tensor_t via init_tensor_array and then
 * allocates a thin uint64_tensor_t wrapper struct through the same
 * allocator. Both allocations must be returned by calling
 * return_uint64_tensor when the array is no longer needed.
 *
 * @param capacity  Number of elements to allocate. Must be > 0.
 * @param growth    If true, push operations may reallocate the buffer
 *                  when capacity is reached.
 * @param alloc_v   Allocator vtable for all memory operations.
 *                  alloc_v.allocate must not be NULL.
 *
 * @return uint64_tensor_expect_t with has_value true on success.
 *         On failure has_value is false and u.error is set.
 *
 * @code{.c}
 * uint64_tensor_expect_t r = init_uint64_array(16, true, heap_allocator());
 * if (!r.has_value) { fprintf(stderr, "%s\n", error_to_string(r.u.error)); }
 * uint64_tensor_t* arr = r.u.value;
 * push_back_uint64_tensor(arr, 42u);
 * return_uint64_tensor(arr);
 * @endcode
 */
uint64_tensor_expect_t init_uint64_array(size_t capacity,
                                       bool growth,
                                       allocator_vtable_t alloc_v);
// -------------------------------------------------------------------------------- 

/**
 * @brief Return a uint64_tensor_t and its underlying tensor to the allocator.
 *
 * Returns the data buffer and tensor_t struct via return_tensor, then
 * returns the wrapper struct itself. The allocator is read from the tensor
 * before return_tensor is called so it remains valid for the wrapper
 * deallocation. Silently ignored if t is NULL.
 *
 * @param t  Pointer to the wrapper to return. May be NULL.
 *
 * @code{.c}
 * uint64_tensor_expect_t r = init_uint64_array(8, false, heap_allocator());
 * uint64_tensor_t* arr = r.u.value;
 * // ... use arr ...
 * return_uint64_tensor(arr);
 * arr = NULL;   // guard against accidental reuse
 * @endcode
 */
void return_uint64_tensor(uint64_tensor_t* t);
// -------------------------------------------------------------------------------- 

/**
 * @brief Create a deep copy of a uint64_tensor_t.
 *
 * Copies the underlying tensor via copy_tensor then allocates a new
 * uint64_tensor_t wrapper struct. Both allocations are returned by calling
 * return_uint64_tensor on the returned pointer. On partial failure the
 * copied tensor_t is returned before propagating the error so no memory
 * is leaked. The copy is independent of src — mutations to one do not
 * affect the other.
 *
 * @param src     Pointer to the source uint64_tensor_t. Must not be NULL.
 * @param alloc_v Pointer to the allocator vtable for the new memory.
 *                Pass NULL to inherit the allocator from src.
 *
 * @return uint64_tensor_expect_t with has_value true on success.
 *         On failure has_value is false and u.error is set.
 *
 * @code{.c}
 * // Copy using src's own allocator
 * uint64_tensor_expect_t c = copy_uint64_tensor(arr, NULL);
 * if (!c.has_value) { fprintf(stderr, "%s\n", error_to_string(c.u.error)); }
 * uint64_tensor_t* copy = c.u.value;
 * // ...
 * return_uint64_tensor(copy);
 *
 * // Copy using a different allocator
 * allocator_vtable_t arena = arena_allocator(&my_arena);
 * uint64_tensor_expect_t c2 = copy_uint64_tensor(arr, &arena);
 * @endcode
 */
uint64_tensor_expect_t copy_uint64_tensor(const uint64_tensor_t* src,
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
 * size_t n = uint64_tensor_size(arr);   // e.g. 3 after three push_back calls
 * @endcode
 */
static inline size_t uint64_tensor_size(const uint64_tensor_t* t) {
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
 * size_t cap = uint64_tensor_alloc(arr);   // e.g. 16 after init_uint64_array(16,...)
 * @endcode
 */
static inline size_t uint64_tensor_alloc(const uint64_tensor_t* t) {
    if (t == NULL) return 0u;
    return tensor_alloc(t->base);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return the size of one element in bytes.
 *
 * Always returns sizeof(uint64_t) == 1 for a correctly initialised
 * uint64_tensor_t. Returns 0 if t is NULL.
 *
 * @code{.c}
 * size_t esz = uint64_tensor_data_size(arr);   // 1
 * @endcode
 */
static inline size_t uint64_tensor_data_size(const uint64_tensor_t* t) {
    if (t == NULL) return 0u;
    return tensor_data_size(t->base);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return the dtype identifier of the array.
 *
 * Always returns UINT64_TYPE for a correctly initialised uint64_tensor_t.
 * Returns UNKNOWN_TYPE if t is NULL.
 *
 * @code{.c}
 * dtype_id_t id = uint64_tensor_dtype(arr);   // UINT64_TYPE
 * @endcode
 */
static inline dtype_id_t uint64_tensor_dtype(const uint64_tensor_t* t) {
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
 * uint64_tensor_expect_t r = init_uint64_array(8, false, heap_allocator());
 * uint64_tensor_t* arr = r.u.value;
 * bool empty = is_uint64_tensor_empty(arr);   // true before any push
 * push_back_uint64_tensor(arr, 1u);
 * empty = is_uint64_tensor_empty(arr);         // false after push
 * return_uint64_tensor(arr);
 * @endcode
 */
static inline bool is_uint64_tensor_empty(const uint64_tensor_t* t) {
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
 * uint64_tensor_expect_t r = init_uint64_array(2, false, heap_allocator());
 * uint64_tensor_t* arr = r.u.value;
 * push_back_uint64_tensor(arr, 1u);
 * push_back_uint64_tensor(arr, 2u);
 * bool full = is_uint64_tensor_full(arr);   // true — len == alloc == 2
 * return_uint64_tensor(arr);
 * @endcode
 */
static inline bool is_uint64_tensor_full(const uint64_tensor_t* t) {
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
 * uint64_tensor_expect_t r = init_uint64_array(4, false, heap_allocator());
 * uint64_tensor_t* arr = r.u.value;
 * push_back_uint64_tensor(arr, 10u);
 * const uint64_t* p = arr->base->data;
 * bool valid = is_uint64_tensor_ptr(arr, p);   // true — points to element 0
 * return_uint64_tensor(arr);
 * @endcode
 */
static inline bool is_uint64_tensor_ptr(const uint64_tensor_t* t, const uint64_t* ptr) {
    if (t == NULL || ptr == NULL) return false;
    return is_tensor_ptr(t->base, ptr);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return the number of dimensions of the underlying tensor.
 *
 * Always returns 1 for a tensor initialised via init_uint64_array.
 * Returns 0 if t is NULL.
 *
 * @code{.c}
 * uint8_t ndim = uint64_tensor_ndim(arr);   // 1
 * @endcode
 */
static inline uint8_t uint64_tensor_ndim(const uint64_tensor_t* t) {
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
 * uint64_tensor_expect_t r = init_uint64_array(8, false, heap_allocator());
 * uint64_tensor_t* arr = r.u.value;
 * size_t d0 = uint64_tensor_shape_dim(arr, 0u);   // 8
 * return_uint64_tensor(arr);
 * @endcode
 */
static inline size_t uint64_tensor_shape_dim(const uint64_tensor_t* t, uint64_t dim) {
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
 * error_code_t err = uint64_tensor_shape(arr, shape, 1u);
 * // shape[0] now holds the single dimension size
 * @endcode
 */
static inline error_code_t uint64_tensor_shape(const uint64_tensor_t* t, size_t* out, uint64_t count) {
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
 * const size_t* sp = uint64_tensor_shape_ptr(arr);
 * if (sp) printf("dim0 = %zu\n", sp[0]);
 * @endcode
 */
static inline const size_t* uint64_tensor_shape_ptr(const uint64_tensor_t* t) {
    if (t == NULL) return NULL;
    return tensor_shape_ptr(t->base);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return a read-only pointer to the internal strides array.
 *
 * Strides are in bytes. For a contiguous 1-D uint64_t array,
 * strides[0] == 1. The pointer is valid for the lifetime of the tensor
 * and must not be modified or freed. Returns NULL if t is NULL.
 *
 * @code{.c}
 * const size_t* strides = uint64_tensor_strides_ptr(arr);
 * if (strides) printf("stride0 = %zu\n", strides[0]);   // 1
 * @endcode
 */
static inline const size_t* uint64_tensor_strides_ptr(const uint64_tensor_t* t) {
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
 * error_code_t err = uint64_tensor_shape_str(arr, buf, sizeof(buf));
 * if (err == NO_ERROR) printf("shape = %s\n", buf);   // e.g. "(8)"
 * @endcode
 */
static inline error_code_t uint64_tensor_shape_str(const uint64_tensor_t* t, 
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
 * push_back_uint64_tensor(arr, 1u);
 * push_back_uint64_tensor(arr, 2u);
 * clear_uint64_tensor(arr);
 * size_t n = uint64_tensor_size(arr);   // 0
 * @endcode
 */
static inline error_code_t clear_uint64_tensor(uint64_tensor_t* t) {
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
 * uint64_tensor_expect_t r1 = init_uint64_array(8, false, heap_allocator());
 * uint64_tensor_expect_t r2 = init_uint64_array(4, false, heap_allocator());
 * uint64_tensor_t* dst = r1.u.value;
 * uint64_tensor_t* src = r2.u.value;
 * push_back_uint64_tensor(dst, 1u);
 * push_back_uint64_tensor(src, 2u);
 * push_back_uint64_tensor(src, 3u);
 * concat_uint64_tensor_array(dst, src);   // dst = [1, 2, 3]
 * return_uint64_tensor(dst);
 * return_uint64_tensor(src);
 * @endcode
 */
static inline error_code_t concat_uint64_tensor_array(uint64_tensor_t* dst,
                                                     const uint64_tensor_t* src) {
    if (dst == NULL || src == NULL) return NULL_POINTER;
    return concat_tensor_array(dst->base, src->base, UINT64_TYPE);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Return a new array containing a copy of the elements in src at
 *        positions [start, end).
 *
 * The range is half-open: start is inclusive, end is exclusive. Both must
 * be <= src->len and start must be strictly less than end. The returned
 * array is independent of src — mutations to one do not affect the other.
 * The caller is responsible for calling return_uint64_tensor on the result.
 *
 * Pass NULL for alloc_v to inherit the allocator from src.
 *
 * @param src     Pointer to the source array. Must not be NULL.
 * @param start   Zero-based index of the first element to include.
 * @param end     Zero-based index one past the last element to include.
 * @param alloc_v Pointer to the allocator vtable. NULL inherits from src.
 *
 * @return uint64_tensor_expect_t with has_value true on success.
 *
 * @code{.c}
 * // arr = [10, 20, 30, 40, 50]
 * uint64_tensor_expect_t s = slice_uint64_tensor_array(arr, 1u, 4u, NULL);
 * if (!s.has_value) { fprintf(stderr, "%s\n", error_to_string(s.u.error)); }
 * uint64_tensor_t* sl = s.u.value;   // sl = [20, 30, 40]
 * return_uint64_tensor(sl);
 * @endcode
 */
uint64_tensor_expect_t slice_uint64_tensor_array(const uint64_tensor_t* src,
                                               size_t start,
                                               size_t end,
                                               allocator_vtable_t* alloc_v);
// -------------------------------------------------------------------------------- 

/**
 * @brief Reverse the populated elements of a uint64_t tensor in place.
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
 * error_code_t err = reverse_uint64_tensor(arr);
 * // arr = [5, 4, 3, 2, 1]
 * @endcode
 */
static inline error_code_t reverse_uint64_tensor(uint64_tensor_t* t) {
    if (t == NULL) return NULL_POINTER;
    return reverse_tensor(t->base);
}
// -------------------------------------------------------------------------------- 

static int uint64_cmp(const void* a, const void* b) {
    uint64_t ua = *(const uint64_t*)a;
    uint64_t ub = *(const uint64_t*)b;
    return (ua > ub) - (ua < ub);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Sort the populated elements of a uint64_t tensor in place.
 *
 * Sorts the len elements in the tensor's data buffer using an iterative
 * quicksort with median-of-three pivot selection and an insertion sort
 * fallback for partitions of fewer than 10 elements. The uint64_t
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
 * error_code_t err = sort_uint64_tensor(arr, FORWARD);
 * // arr = [1, 1, 2, 3, 4, 5, 6, 9]
 *
 * err = sort_uint64_tensor(arr, REVERSE);
 * // arr = [9, 6, 5, 4, 3, 2, 1, 1]
 * @endcode
 */
static inline error_code_t sort_uint64_tensor(uint64_tensor_t* t,
                                             direction_t dir) {
    if (t == NULL) return NULL_POINTER;
    return sort_tensor(t->base, uint64_cmp, dir);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Search a uint64_t tensor for the first occurrence of a value.
 *
 * Performs a SIMD-accelerated linear scan of the populated elements in
 * the tensor's data buffer from index 0 to len - 1. On the first match,
 * writes the zero-based index of the matching element into *index and
 * returns NO_ERROR. If no match is found the function returns NOT_FOUND
 * and *index is left unchanged.
 *
 * The internal SIMD helper uses SIZE_MAX as a sentinel for not-found.
 * After the search returns a candidate index the function verifies the
 * element at that index against value before reporting success, guarding
 * against any platform where SIZE_MAX could theoretically collide with a
 * valid result and ensuring correctness is not dependent on the sentinel
 * convention of the underlying helper.
 *
 * The search covers only the populated region [0, len) — for
 * ARRAY_STRUCT tensors this is the number of elements pushed so far,
 * and for TENSOR_STRUCT tensors this is alloc (all slots are always
 * live). When duplicates are present the index of the first occurrence
 * is returned.
 *
 * @param t      Pointer to the source tensor. Must not be NULL.
 * @param index  Pointer to a size_t that receives the index of the
 *               first matching element on success. Must not be NULL.
 *               Unchanged if the value is not found.
 * @param value  The uint64_t value to search for.
 *
 * @return NO_ERROR on success, or one of:
 *         - NULL_POINTER if t or index is NULL
 *         - EMPTY        if t->base->len == 0
 *         - NOT_FOUND    if value is not present in the tensor
 *
 * @code{.c}
 * uint64_tensor_expect_t r = init_uint64_array(8, false, heap_allocator());
 * uint64_tensor_t* arr = r.u.value;
 *
 * push_back_uint64_array(arr, 100u);
 * push_back_uint64_array(arr, 200u);
 * push_back_uint64_array(arr, 300u);
 * push_back_uint64_array(arr, 200u);
 * // arr = [100, 200, 300, 200]
 *
 * size_t idx = 0u;
 * error_code_t err = find_uint64_tensor_value(arr, &idx, 200u);
 * // err == NO_ERROR, idx == 1  (first occurrence)
 *
 * err = find_uint64_tensor_value(arr, &idx, 999u);
 * // err == NOT_FOUND, idx unchanged
 *
 * return_uint64_tensor(arr);
 * @endcode
 */
error_code_t uint64_tensor_lsearch(const uint64_tensor_t* t,
                                   size_t*                index,
                                   uint64_t               value);
// -------------------------------------------------------------------------------- 

/**
 * @brief Binary search a sorted uint64_t tensor for a target value.
 *
 * Performs an iterative binary search over the populated elements of
 * the tensor's data buffer.  The tensor must be sorted in ascending
 * order before calling this function — the result is undefined if the
 * data is unsorted.  Use sort_uint64_tensor before calling if the
 * sort order is not guaranteed.
 *
 * When duplicates are present binary search does not guarantee which
 * occurrence is returned — only that the returned index satisfies
 * data[*index] == value.  Use uint64_tensor_lsearch if the first
 * occurrence is required.
 *
 * An underflow guard prevents size_t wraparound when the target is
 * smaller than every element: if the midpoint reaches index 0 and the
 * element there does not match, the loop exits cleanly rather than
 * decrementing high below zero.
 *
 * @param t      Pointer to the source tensor. Must not be NULL.
 *               The tensor must be sorted in ascending order.
 * @param index  Pointer to a size_t that receives the zero-based index
 *               of the matching element on success. Must not be NULL.
 *               Unchanged if the value is not found.
 * @param value  The uint64_t value to search for.
 *
 * @return NO_ERROR on success, or one of:
 *         - NULL_POINTER if t or index is NULL
 *         - EMPTY        if t->base->len == 0
 *         - NOT_FOUND    if value is not present in the tensor
 *
 * @code{.c}
 * uint64_tensor_expect_t r = init_uint64_array(8, false, heap_allocator());
 * uint64_tensor_t* arr = r.u.value;
 *
 * push_back_uint64_array(arr, 10u);
 * push_back_uint64_array(arr, 40u);
 * push_back_uint64_array(arr, 20u);
 * push_back_uint64_array(arr, 30u);
 *
 * // Sort before searching
 * sort_uint64_tensor(arr, FORWARD);
 * // arr = [10, 20, 30, 40]
 *
 * size_t idx = 0u;
 * error_code_t err = uint64_tensor_bsearch(arr, &idx, 30u);
 * // err == NO_ERROR, idx == 2
 *
 * err = uint64_tensor_bsearch(arr, &idx, 25u);
 * // err == NOT_FOUND, idx unchanged
 *
 * return_uint64_tensor(arr);
 * @endcode
 */
error_code_t uint64_tensor_bsearch(const uint64_tensor_t* t,
                                   size_t* index,
                                   uint64_t value);
// --------------------------------------------------------------------------------

/**
 * @brief Bracketed binary search of a sorted uint64_t tensor.
 *
 * Locates the pair of adjacent indices that bracket value in a sorted
 * ascending tensor.  Unlike uint64_tensor_bsearch which returns
 * NOT_FOUND when an exact match is absent, this function always returns
 * the nearest enclosing indices, making it suitable for interpolation,
 * range queries, and nearest-neighbour lookups where the value is
 * unlikely to exist exactly in the array.
 *
 * The tensor must be sorted in ascending order before calling this
 * function — the result is undefined if the data is unsorted.
 *
 * Return cases:
 *
 *   Exact match:
 *     has_value == true, lower == upper == index of matching element.
 *
 *   Value bracketed:
 *     has_value == true, lower is the index of the largest element
 *     <= value, upper is the index of the smallest element >= value.
 *
 *   Value below all elements (value < data[0]):
 *     has_value == false, error == BELOW_RANGE,
 *     u.value.lower == 0, u.value.upper == 0.
 *     The caller can read the lower bound via u.value.upper.
 *
 *   Value above all elements (value > data[len-1]):
 *     has_value == false, error == ABOVE_RANGE,
 *     u.value.lower == len-1, u.value.upper == len-1.
 *     The caller can read the upper bound via u.value.lower.
 *
 * @param t      Pointer to the source tensor. Must not be NULL.
 *               Must be sorted in ascending order.
 * @param value  The uint64_t value to bracket.
 *
 * @return bracket_expect_t:
 *         - has_value true  → exact match or bracket found, u.value
 *                             holds lower and upper indices.
 *         - has_value false → u.error is one of:
 *             NULL_POINTER  if t is NULL
 *             EMPTY         if t->base->len == 0
 *             BELOW_RANGE   if value < data[0];  u.value.upper == 0
 *             ABOVE_RANGE   if value > data[len-1]; u.value.lower == len-1
 *
 * @code{.c}
 * // arr = [10, 20, 30, 40, 50]
 * bracket_expect_t r;
 *
 * // Exact match
 * r = uint64_tensor_bbsearch(arr, 30u);
 * // r.has_value == true, r.u.value.lower == 2, r.u.value.upper == 2
 *
 * // Bracketed
 * r = uint64_tensor_bbsearch(arr, 25u);
 * // r.has_value == true, r.u.value.lower == 1, r.u.value.upper == 2
 * // data[1]==20 <= 25 <= data[2]==30
 *
 * // Below range
 * r = uint64_tensor_bbsearch(arr, 5u);
 * // r.has_value == false, r.u.error == BELOW_RANGE
 * // r.u.value.upper == 0  (nearest element is data[0]==10)
 *
 * // Above range
 * r = uint64_tensor_bbsearch(arr, 99u);
 * // r.has_value == false, r.u.error == ABOVE_RANGE
 * // r.u.value.lower == 4  (nearest element is data[4]==50)
 * @endcode
 */
bracket_expect_t uint64_tensor_bbsearch(const uint64_tensor_t* t,
                                       uint64_t               value);
// -------------------------------------------------------------------------------- 

/**
 * @brief Compare two uint64_t tensors for equality.
 *
 * Compares the populated data buffers of two uint64_t tensors using
 * memcmp.  The comparison is always performed on the live region
 * [0, len) — for ARRAY_STRUCT tensors this is the number of populated
 * elements and for TENSOR_STRUCT tensors this is alloc (all slots are
 * always live).
 *
 * The meta flag controls whether structural metadata is included in
 * the comparison:
 *
 *   meta == false:
 *     Only ndim and the data buffer contents are compared.  Two tensors
 *     are considered equal if they have the same number of dimensions
 *     and identical byte content in the populated region, regardless of
 *     capacity, shape, mode, or growth policy.  This is the appropriate
 *     comparison for value equality — "do these two tensors contain the
 *     same data?"
 *
 *   meta == true:
 *     In addition to the checks above, shape, alloc, mode, and growth
 *     must all match.  This is the appropriate comparison for structural
 *     equality — "are these two tensors the same object in every respect
 *     except their allocator and memory address?"
 *
 * The allocator vtable is never compared.  Two tensors can be
 * structurally identical and logically equal even if they were allocated
 * by different allocators.
 *
 * @param one   Pointer to the first tensor.  Must not be NULL.
 * @param two   Pointer to the second tensor.  Must not be NULL.
 * @param meta  If true, include shape, alloc, mode, and growth in the
 *              comparison in addition to ndim and data contents.
 *              If false, compare only ndim and data contents.
 *
 * @return true  if the tensors are equal under the selected comparison,
 *               or if one and two are the same pointer.
 * @return false if either pointer is NULL, either base data pointer is
 *               NULL, or any compared field differs.
 *
 * @code{.c}
 * uint64_tensor_t* a = init_uint64_array(8, false, heap_allocator()).u.value;
 * uint64_tensor_t* b = init_uint64_array(4, false, heap_allocator()).u.value;
 *
 * push_back_uint64_array(a, 1u);
 * push_back_uint64_array(a, 2u);
 * push_back_uint64_array(b, 1u);
 * push_back_uint64_array(b, 2u);
 *
 * // Value equality — content matches, capacity difference ignored
 * bool eq = uint64_tensors_equal(a, b, false);   // true
 *
 * // Structural equality — capacity differs (8 vs 4)
 * eq = uint64_tensors_equal(a, b, true);          // false
 *
 * return_uint64_tensor(a);
 * return_uint64_tensor(b);
 * @endcode
 */
bool uint64_tensors_equal(const uint64_tensor_t* one,
                         const uint64_tensor_t* two,
                         bool                  meta);
// -------------------------------------------------------------------------------- 

/**
 * @brief Find the minimum element in a uint64 tensor.
 *
 * Scans all len populated elements and writes the smallest value into
 * the caller-provided output.  Uses a SIMD fast path when available
 * (AVX2 via emulated unsigned min, AVX-512F via native _mm512_min_epu64,
 * SVE/SVE2 via native svmin_u64_x) and falls back to scalar iteration
 * otherwise.  The search short-circuits as soon as the global minimum
 * for the type (0) is encountered.
 *
 * Note: SSE2/SSSE3/SSE4.1/AVX and NEON all use scalar loops because
 * 64-bit elements yield only 2 lanes per 128-bit vector, making
 * vectorized emulation slower than scalar.
 *
 * Works on both TENSOR_STRUCT and ARRAY_STRUCT modes — the scan always
 * covers exactly t->base->len elements.
 *
 * @param t      Pointer to the source uint64 tensor. Must not be NULL.
 * @param value  Pointer to a uint64_t to receive the minimum value.
 *               Must not be NULL.
 *
 * @return NO_ERROR on success, or one of:
 *         - NULL_POINTER  if t, t->base, or value is NULL
 *         - EMPTY         if t->base->data is NULL or t->base->len == 0
 *
 * @code{.c}
 * uint64_t min_val;
 * error_code_t err = min_uint64_tensor(arr, &min_val);
 * if (err != NO_ERROR) {
 *     fprintf(stderr, "%s\n", error_to_string(err));
 * }
 * printf("Minimum: %" PRIu64 "\n", min_val);
 * @endcode
 */
error_code_t min_uint64_tensor(const uint64_tensor_t* t, uint64_t* value);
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
 * push_back_uint64_tensor(arr, 0u);   // arr = [0]
 * set_uint64_tensor_index(arr, 0u, 99u);   // arr = [99]
 * @endcode
 */
static inline error_code_t set_uint64_tensor_index(uint64_tensor_t* t,
                                                  size_t index,
                                                  uint64_t data) {
    if (t == NULL) return NULL_POINTER;
    return set_tensor_index(t->base, index, &data, UINT64_TYPE);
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
 * // For a 3x3 uint64 matrix initialised via init_tensor
 * size_t idx[] = { 1u, 2u };
 * set_uint64_tensor_nd_index(mat, idx, 42u);   // mat[1][2] = 42
 * @endcode
 */
static inline error_code_t set_uint64_tensor_nd_index(uint64_tensor_t* t,
                                                     const size_t* idx,
                                                     uint64_t data) {
    if (t == NULL) return NULL_POINTER;
    return set_tensor_nd_index(t->base, idx, &data, UINT64_TYPE);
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
 * push_back_uint64_tensor(arr, 10u);
 * push_back_uint64_tensor(arr, 20u);
 * // arr = [10, 20], len == 2
 * @endcode
 */
static inline error_code_t push_back_uint64_array(uint64_tensor_t* t,
                                                 uint64_t data) {
    if (t == NULL) return NULL_POINTER;
    return push_back_tensor(t->base, &data, UINT64_TYPE);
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
 * push_back_uint64_tensor(arr, 10u);
 * push_front_uint64_tensor(arr, 99u);
 * // arr = [99, 10]
 * @endcode
 */
static inline error_code_t push_front_uint64_array(uint64_tensor_t* t,
                                                  uint64_t data) {
    if (t == NULL) return NULL_POINTER;
    return push_front_tensor(t->base, &data, UINT64_TYPE);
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
 * push_at_uint64_tensor(arr, 99u, 1u);
 * // arr = [10, 99, 20, 30]
 * @endcode
 */
static inline error_code_t push_at_uint64_array(uint64_tensor_t* t,
                                               uint64_t data,
                                               size_t index) {
    if (t == NULL) return NULL_POINTER;
    return push_at_tensor(t->base, &data, index, UINT64_TYPE);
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
 * uint64_t val;
 * pop_back_uint64_tensor(arr, &val);   // val == 30, arr = [10, 20]
 * pop_back_uint64_tensor(arr, NULL);   // discard, arr = [10]
 * @endcode
 */
static inline error_code_t pop_back_uint64_array(uint64_tensor_t* t,
                                                uint64_t* out) {
    if (t == NULL) return NULL_POINTER;
    return pop_back_tensor(t->base, out, UINT64_TYPE);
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
 * uint64_t val;
 * pop_front_uint64_tensor(arr, &val);   // val == 10, arr = [20, 30]
 * @endcode
 */
static inline error_code_t pop_front_uint64_array(uint64_tensor_t* t,
                                                 uint64_t* out) {
    if (t == NULL) return NULL_POINTER;
    return pop_front_tensor(t->base, out, UINT64_TYPE);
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
 * uint64_t val;
 * pop_at_uint64_tensor(arr, &val, 2u);   // val == 30, arr = [10, 20, 40]
 * @endcode
 */
static inline error_code_t pop_at_uint64_array(uint64_tensor_t* t,
                                              uint64_t* out,
                                              size_t index) {
    if (t == NULL) return NULL_POINTER;
    return pop_at_tensor(t->base, out, index, UINT64_TYPE);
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
 * uint64_t val;
 * get_uint64_tensor_index(arr, 1u, &val);   // val == 20
 * @endcode
 */
static inline error_code_t get_uint64_tensor_index(const uint64_tensor_t* t,
                                                  size_t index,
                                                  uint64_t* out) {
    if (t == NULL || out == NULL) return NULL_POINTER;
    return get_tensor_index(t->base, index, out, UINT64_TYPE);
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
 * // For a 3x3 uint64 matrix
 * size_t idx[] = { 1u, 2u };
 * uint64_t val;
 * get_uint64_tensor_nd_index(mat, idx, &val);   // val = mat[1][2]
 * @endcode
 */
static inline error_code_t get_uint64_tensor_nd_index(const uint64_tensor_t* t,
                                                     const size_t* idx,
                                                     uint64_t* out) {
    if (t == NULL || idx == NULL || out == NULL) return NULL_POINTER;
    return get_tensor_nd_index(t->base, idx, out, UINT64_TYPE);
}
// -------------------------------------------------------------------------------- 

/**
 * @brief Computes the maximum value of a uint64 tensor.
 *
 * Searches all populated elements of the tensor and returns the
 * largest unsigned 64-bit integer value through the output pointer.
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
 * The function may terminate early if UINT64_MAX
 * (18446744073709551615) is encountered, since no larger value
 * can be represented by a uint64_t.
 *
 * The tensor is not modified, and no additional memory is allocated.
 * The initial value of the output variable does not influence the
 * result. If an error occurs, the output variable remains unchanged.
 *
 * @param[in] t Pointer to the uint64 tensor to be evaluated.
 * @param[out] value Pointer to a uint64_t variable in which the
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
 * @note The maximum is computed using unsigned integer comparisons
 *       over the range 0 to UINT64_MAX (18446744073709551615).
 * @note The output pointer must not alias the tensor's data storage.
 * @note This function does not modify errno.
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
 * #include <inttypes.h>
 * #include <stdio.h>
 *
 * allocator_vtable_t alloc = heap_allocator();
 * uint64_tensor_expect_t result = init_uint64_array(5u, false, alloc);
 *
 * if (result.has_value) {
 *     uint64_tensor_t* arr = result.u.value;
 *
 *     push_back_uint64_array(arr, UINT64_C(1000000000000000000));
 *     push_back_uint64_array(arr, UINT64_C(15000000000000000000));
 *     push_back_uint64_array(arr, UINT64_C(5000000000000000000));
 *     push_back_uint64_array(arr, UINT64_C(12000000000000000000));
 *     push_back_uint64_array(arr, UINT64_C(8000000000000000000));
 *
 *     uint64_t max_val;
 *
 *     if (max_uint64_tensor(arr, &max_val) == NO_ERROR) {
 *         printf("Maximum: %" PRIu64 "\n", max_val);
 *     }
 *
 *     return_uint64_tensor(arr);
 * }
 *
 * // Expected output: Maximum: 15000000000000000000
 * @endcode
 *
 * @see min_uint64_tensor
 */
error_code_t max_uint64_tensor(const uint64_tensor_t* t, uint64_t* value);
// -------------------------------------------------------------------------------- 

/**
 * @brief Computes the sum of all elements in an unsigned 64-bit tensor.
 *
 * Computes the arithmetic sum of all elements in the specified tensor.
 * The operation utilizes SIMD acceleration when supported by the target
 * architecture, with a scalar implementation provided as a fallback.
 *
 * Unlike summation operations involving smaller integer types, unsigned
 * 64-bit elements cannot be widened into larger native SIMD integer
 * accumulator lanes. Consequently, the implementation explicitly detects
 * numerical overflow during SIMD accumulation, horizontal reduction,
 * accumulation across SIMD batches, and remainder processing.
 *
 * Because all elements are unsigned, the mathematical sum is
 * monotonically non-decreasing. If numerical overflow is detected at
 * any stage of the summation, the operation may terminate early and
 * return NUMERIC_OVERFLOW.
 *
 * The implementation does not require compiler-specific 128-bit
 * integer types.
 *
 * @param[in] t Pointer to the unsigned 64-bit tensor whose elements
 *              are to be summed.
 * @param[out] value Pointer to a uint64_t variable in which the
 *                   computed sum will be stored upon successful
 *                   completion.
 *
 * @return error_code_t Status code indicating the result of the
 *         operation.
 *
 * @retval NO_ERROR The sum was successfully computed and stored
 *                  in the variable referenced by value.
 * @retval NULL_POINTER A required pointer is NULL.
 * @retval EMPTY The tensor contains no accessible elements.
 * @retval NUMERIC_OVERFLOW The mathematical sum exceeds the maximum
 *                          representable value of a uint64_t
 *                          (UINT64_MAX).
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
 *   - Numerical overflow is detected during SIMD lane accumulation.
 *   - Numerical overflow is detected during horizontal reduction
 *     of the SIMD accumulator lanes.
 *   - Numerical overflow is detected when combining the results
 *     of multiple SIMD batches.
 *   - Numerical overflow is detected during scalar or predicated
 *     remainder processing.
 *   - Numerical overflow is detected during scalar accumulation
 *     when SIMD acceleration is unavailable.
 *
 * @note The tensor is not modified by this operation.
 * @note If an error is returned, the variable referenced by value
 *       remains unchanged, provided value is a valid pointer.
 * @note A sum equal to UINT64_MAX is valid and does not constitute
 *       numerical overflow.
 * @note A non-empty tensor containing only zero-valued elements
 *       successfully returns a sum of zero.
 * @note Numerical overflow is reported rather than returning a
 *       wrapped or saturated result.
 * @note Only elements within the logical length of the tensor are
 *       included in the summation. Unused allocated capacity is ignored.
 * @note SIMD implementations use unaligned memory loads where
 *       applicable. Special SIMD memory alignment is not required.
 * @note SIMD instruction selection is determined at compile time
 *       based on the supported target architecture.
 * @note SIMD implementations may defer checking accumulated overflow
 *       flags until the completion of a vector batch to reduce
 *       conditional branching within the accumulation loop.
 * @note This function does not allocate or deallocate dynamic memory.
 *
 * @par Time Complexity
 * O(n) in the worst case, where n is the number of elements in
 * the tensor. SIMD acceleration allows multiple elements to be
 * processed simultaneously. The operation may terminate before
 * processing all elements if numerical overflow is detected.
 *
 * @par Space Complexity
 * O(1), as the amount of auxiliary storage is independent of the
 * number of elements in the tensor.
 *
 * @par Example
 * @code{.c}
 * #include <stdio.h>
 * #include <inttypes.h>
 * #include "c_uint64.h"
 *
 * uint64_tensor_t* t = _make_uint64_array(8u, false);
 *
 * if (t != NULL) {
 *     push_back_uint64_array(t, UINT64_C(10000000000));
 *     push_back_uint64_array(t, UINT64_C(20000000000));
 *     push_back_uint64_array(t, UINT64_C(30000000000));
 *
 *     uint64_t value = 0u;
 *     error_code_t err = sum_uint64_tensor(t, &value);
 *
 *     if (err == NO_ERROR) {
 *         printf("Sum: %" PRIu64 "\n", value);
 *     } else if (err == NUMERIC_OVERFLOW) {
 *         printf("Numerical overflow detected.\n");
 *     } else {
 *         printf("Unable to compute tensor sum.\n");
 *     }
 *
 *     return_uint64_tensor(t);
 * }
 * @endcode
 *
 * Expected output:
 * @code{.unparsed}
 * Sum: 60000000000
 * @endcode
 *
 * @par Numerical Overflow Example
 * @code{.c}
 * uint64_tensor_t* t = _make_uint64_array(4u, false);
 *
 * if (t != NULL) {
 *     push_back_uint64_array(t, UINT64_MAX);
 *     push_back_uint64_array(t, UINT64_C(1));
 *
 *     uint64_t value = UINT64_C(123);
 *     error_code_t err = sum_uint64_tensor(t, &value);
 *
 *     if (err == NUMERIC_OVERFLOW) {
 *         printf("Numerical overflow detected.\n");
 *         printf("Output remains: %" PRIu64 "\n", value);
 *     }
 *
 *     return_uint64_tensor(t);
 * }
 * @endcode
 *
 * Expected output:
 * @code{.unparsed}
 * Numerical overflow detected.
 * Output remains: 123
 * @endcode
 *
 * @par Numerical Boundary Behavior
 * The following examples illustrate the numerical overflow behavior:
 *
 * | Tensor Elements                     | Return Code      | Result         |
 * |-------------------------------------|------------------|----------------|
 * | 10, 20, 30                          | NO_ERROR         | 60             |
 * | 0, 0, 0                             | NO_ERROR         | 0              |
 * | UINT64_MAX                          | NO_ERROR         | UINT64_MAX     |
 * | UINT64_MAX, 0                       | NO_ERROR         | UINT64_MAX     |
 * | UINT64_MAX - 1, 1                   | NO_ERROR         | UINT64_MAX     |
 * | UINT64_MAX, 1                       | NUMERIC_OVERFLOW | Unchanged      |
 * | UINT64_MAX, UINT64_MAX              | NUMERIC_OVERFLOW | Unchanged      |
 * | 0x8000000000000000, 1               | NO_ERROR         | 0x8000000000000001 |
 * | 0x8000000000000000, 0x8000000000000000 | NUMERIC_OVERFLOW | Unchanged    |
 *
 * @see min_uint64_tensor
 * @see max_uint64_tensor
 * @see sum_uint32_tensor
 * @see sum_int32_tensor
 * @see push_back_uint64_array
 * @see return_uint64_tensor
 */
error_code_t sum_uint64_tensor(const uint64_tensor_t* t,
                               uint64_t* value);
// -------------------------------------------------------------------------------- 

/**
 * @brief Compute the cumulative sum of an unsigned 64-bit tensor.
 *
 * Computes the inclusive cumulative sum (prefix sum) of all elements
 * in the specified tensor and stores the results in a newly allocated
 * one-dimensional array of type uint64_tensor_t.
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
 * Arithmetic overflow is checked before each addition to prevent
 * unsigned integer wraparound. If any intermediate cumulative sum
 * exceeds UINT64_MAX, the destination array is released and
 * NUMERIC_OVERFLOW is returned.
 *
 * Arithmetic overflow is detected using a native uint64_t accumulator
 * without requiring a wider integer data type or compiler-specific
 * extensions.
 *
 * @param[in] t Pointer to the constant unsigned 64-bit tensor whose
 *              cumulative sum is to be computed.
 * @param[in] alloc_v Allocator vtable used to allocate the resulting
 *                    array and its associated memory.
 *
 * @return uint64_tensor_expect_t Structure containing either the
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
 * - NUMERIC_OVERFLOW:
 *   - An intermediate cumulative sum exceeds UINT64_MAX.
 *
 * - Allocation errors:
 *   - Any error returned by init_uint64_array() is propagated
 *     directly to the caller.
 *
 * @pre Any non-NULL input tensor must be a valid, initialized
 *      uint64_tensor_t.
 * @pre The supplied allocator vtable must be valid.
 *
 * @post On success, the resulting tensor has the following properties:
 *       - dtype == UINT64_TYPE
 *       - mode == ARRAY_STRUCT
 *       - ndim == 1
 *       - len == t->base->len
 *       - alloc == t->base->len
 *       - data_size == sizeof(uint64_t)
 *       - growth == false
 *       - shape[0] == t->base->len
 *       - strides[0] == sizeof(uint64_t)
 *
 * @note The input tensor is not modified by this operation.
 * @note The resulting array is independent of the input tensor.
 * @note The allocator used for the resulting array may differ from
 *       the allocator associated with the input tensor.
 * @note A cumulative sum equal to UINT64_MAX is valid and does not
 *       constitute an overflow.
 * @note The resulting cumulative sum is monotonically non-decreasing.
 * @note Zero-valued input elements do not change the cumulative sum.
 * @note A non-empty tensor containing only zero-valued elements
 *       produces an array containing only zero-valued elements.
 * @note Only populated elements of the input tensor are processed.
 *       Unused allocated capacity is ignored.
 * @note This function does not require a 128-bit integer data type.
 * @note This function uses a scalar implementation and does not
 *       require architecture-specific SIMD instructions.
 * @note No partially populated array is returned on failure.
 *
 * @warning The caller is responsible for releasing the resulting
 *          array using return_uint64_tensor().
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
 * #include "c_uint64.h"
 *
 * uint64_tensor_expect_t input =
 *     init_uint64_array(5u, false, heap_allocator());
 *
 * if (input.has_value) {
 *     uint64_tensor_t* t = input.u.value;
 *
 *     push_back_uint64_array(t, UINT64_C(1000000000));
 *     push_back_uint64_array(t, UINT64_C(2000000000));
 *     push_back_uint64_array(t, UINT64_C(0));
 *     push_back_uint64_array(t, UINT64_C(3000000000));
 *     push_back_uint64_array(t, UINT64_C(4000000000));
 *
 *     uint64_tensor_expect_t result =
 *         cum_sum_uint64_array(t, heap_allocator());
 *
 *     if (result.has_value) {
 *         uint64_tensor_t* cumulative = result.u.value;
 *
 *         // cumulative contains:
 *         // {1000000000, 3000000000, 3000000000,
 *         //  6000000000, 10000000000}
 *
 *         return_uint64_tensor(cumulative);
 *     } else {
 *         // Handle result.u.error.
 *     }
 *
 *     return_uint64_tensor(t);
 * }
 * @endcode
 *
 * @see init_uint64_array()
 * @see return_uint64_tensor()
 * @see sum_uint64_tensor()
 * @see cum_sum_uint32_array()
 */
uint64_tensor_expect_t cum_sum_uint64_array(
    const uint64_tensor_t* t,
    allocator_vtable_t alloc_v);
// --------------------------------------------------------------------------------
// ================================================================================ 
// ================================================================================ 
#ifdef __cplusplus
}
#endif /* cplusplus */
#endif /* c_uint64_H */
// ================================================================================
// ================================================================================
// eof
