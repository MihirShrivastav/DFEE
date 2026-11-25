// SPDX-License-Identifier: GPL-3.0-or-later
// Framework adapters only. The included pinned C arithmetic is unmodified.
#include <math.h>
#include <malloc.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int gboolean;
typedef __declspec(align(16)) float dt_aligned_pixel_t[4];
#define DT_ALIGNED_PIXEL __declspec(align(16))
#define DT_OMP_DECLARE_SIMD(...)
#define DT_OMP_FOR(...)
#define DT_OMP_PRAGMA(...)
#define for_each_channel(c, ...) for (int c = 0; c < 4; ++c)
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define __builtin_expect(value, expected) (value)
#define FC(row, col, filters) (((filters) >> (((((row) & 7) * 2) + ((col) & 1)) * 2)) & 3)
#define FCNxtrans(row, col, tile) ((tile)[(row) % 6][(col) % 6])

typedef struct {
    unsigned char *base;
    float *data;
    size_t bytes;
} Allocation;
static Allocation allocations[32];
static int allocation_count, poison_scratch, fail_allocation;

static void fail(const char *message) {
    fprintf(stderr, "float_demosaic_kernel: %s\n", message);
    exit(EXIT_FAILURE); // Standalone worker only; never called from the application.
}

static void check_guard(const Allocation *allocation) {
    for (size_t i = 0; i < 64; ++i)
        if (allocation->base[i] != 0xa5 || allocation->base[64 + allocation->bytes + i] != 0xa5)
            fail("upstream scratch buffer overrun");
}

static float *allocate_floats(size_t count, int clear) {
    ++allocation_count;
    if (allocation_count == fail_allocation)
        fail("authored allocation failure");
    if (!count || count > SIZE_MAX / sizeof(float) - 128)
        fail("invalid scratch allocation size");
    int slot = 0;
    while (slot < 32 && allocations[slot].base)
        ++slot;
    if (slot == 32)
        fail("too many live scratch allocations");
    const size_t bytes = count * sizeof(float);
    unsigned char *base = _aligned_malloc(bytes + 128, 64);
    if (!base)
        fail("scratch allocation failed");
    memset(base, 0xa5, 64);
    memset(base + 64 + bytes, 0xa5, 64);
    float *data = (float *)(base + 64);
    if (clear)
        memset(data, 0, bytes);
    else if (poison_scratch)
        for (size_t i = 0; i < count; ++i)
            data[i] = NAN;
    allocations[slot] = (Allocation){base, data, bytes};
    return data;
}

static float *dt_alloc_align_float(size_t count) { return allocate_floats(count, 0); }
static float *dt_calloc_align_float(size_t count) { return allocate_floats(count, 1); }
static void dt_free_align(void *data) {
    for (int i = 0; i < 32; ++i) {
        if (allocations[i].data != data)
            continue;
        check_guard(&allocations[i]);
        _aligned_free(allocations[i].base);
        allocations[i] = (Allocation){0};
        return;
    }
    fail("unknown scratch allocation released");
}
static void dt_iop_image_copy_by_size(float *out, const float *in, int width, int height, int channels) {
    memcpy(out, in, (size_t)width * height * channels * sizeof(float));
}

#include "pinned_demosaic.inc"

int research_rcd(float *out, const float *in, int width, int height, uint32_t filters, float scale, int poison,
                 int fail_index) {
    allocation_count = 0;
    poison_scratch = poison;
    fail_allocation = fail_index;
    rcd_demosaic(out, in, width, height, filters, scale);
    for (int i = 0; i < 32; ++i)
        if (allocations[i].base)
            fail("upstream scratch allocation not released");
    return allocation_count;
}
