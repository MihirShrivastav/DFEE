// SPDX-License-Identifier: GPL-3.0-or-later
// Same guarded single-thread framework as RCD, with unmodified upstream kernels.
#include "float_demosaic_kernel.c"
#include <assert.h>
#include <float.h>

#undef FCNxtrans
#define FCNxtrans(row, col, tile) ((tile)[((row) + 600) % 6][((col) + 600) % 6])
#define for_four_channels(c, ...) for (int c = 0; c < 4; ++c)
#define dt_print(...) ((void)0)
static int fcol(int row, int col, uint32_t filters, const uint8_t tile[6][6]) {
    return filters == 9 ? FCNxtrans(row, col, tile) : FC(row, col, filters);
}
static void *research_malloc(size_t bytes) { return allocate_floats((bytes + 3) / 4, 0); }
static void *dt_alloc_perthread(size_t count, size_t size, size_t *stride) {
    *stride = count;
    return research_malloc(count * size); // One worker thread; no hidden per-core allocation.
}
#define dt_get_perthread(base, stride) (base)
static void dt_iop_image_copy(float *out, const float *in, size_t count) { memcpy(out, in, count * sizeof(float)); }
#define malloc(bytes) research_malloc(bytes)
#define free(data) dt_free_align(data)
#include "pinned_xtrans.inc"
#undef malloc
#undef free

int research_xtrans(float *out, const float *in, int width, int height, const uint8_t *tile, int poison,
                    int fail_index) {
    allocation_count = 0;
    poison_scratch = poison;
    fail_allocation = fail_index;
    xtrans_markesteijn_interpolate(out, in, width, height, (const uint8_t(*)[6])tile, 3, 9);
    for (int i = 0; i < 32; ++i)
        if (allocations[i].base)
            fail("upstream X-Trans scratch allocation not released");
    return allocation_count;
}
