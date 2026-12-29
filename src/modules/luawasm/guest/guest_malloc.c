/*
 * Copyright (c) Valkey Contributors
 * All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Small-object allocator in front of wasi-libc's dlmalloc. The guest is
 * linked with --wrap for malloc, free, realloc, calloc and
 * malloc_usable_size, so every caller (Lua, the engine module, libc) comes
 * here first.
 *
 * Lua allocates and frees many small objects per script call (strings,
 * tables, call frames), and dlmalloc's bin management dominated that path.
 * Requests up to MAX_SMALL bytes are served from slabs: SLAB-sized, SLAB-aligned
 * blocks from dlmalloc, each holding objects of one size class. A slab whose
 * objects are all free goes back to dlmalloc (one per class is kept), so
 * memory a script frees stays available for any size. A bitmap over the 4 GiB address space tells slab
 * objects from dlmalloc blocks.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void *__real_malloc(size_t n);
void __real_free(void *p);
void *__real_realloc(void *p, size_t n);
size_t __real_malloc_usable_size(void *p);

#define STEP 16
#define MAX_SMALL 512
#define NCLASS (MAX_SMALL / STEP)
#define SLAB_SHIFT 16
#define SLAB ((size_t)1 << SLAB_SHIFT)

typedef struct slab {
    struct slab *prev, *next; /* in its class's list of slabs with free objects */
    void *free;               /* free objects in this slab */
    uint32_t cls;
    uint32_t used; /* objects handed out */
    char *bump;    /* objects never handed out start here */
} slab;

#define SLAB_DATA ((sizeof(slab) + STEP - 1) & ~(size_t)(STEP - 1))

static slab *partial[NCLASS + 1];
/* One empty slab per class is kept, so an object allocated and freed in a
 * loop does not allocate and release a slab every time. */
static slab *empty[NCLASS + 1];
static uint8_t is_slab[(1ull << 32) >> SLAB_SHIFT >> 3];

static inline int isSlab(const void *p) {
    uintptr_t i = (uintptr_t)p >> SLAB_SHIFT;
    return is_slab[i >> 3] & (1 << (i & 7));
}

static inline slab *slabOf(const void *p) {
    return (slab *)((uintptr_t)p & ~(uintptr_t)(SLAB - 1));
}

static void markSlab(slab *s, int on) {
    uintptr_t i = (uintptr_t)s >> SLAB_SHIFT;
    if (on)
        is_slab[i >> 3] |= 1 << (i & 7);
    else
        is_slab[i >> 3] &= ~(1 << (i & 7));
}

static void unlinkSlab(slab *s) {
    if (s->prev)
        s->prev->next = s->next;
    else
        partial[s->cls] = s->next;
    if (s->next) s->next->prev = s->prev;
    s->prev = s->next = NULL;
}

static void pushSlab(slab *s) {
    s->prev = NULL;
    s->next = partial[s->cls];
    if (s->next) s->next->prev = s;
    partial[s->cls] = s;
}

static void *smallAlloc(size_t c) {
    size_t size = c * STEP;
    slab *s = partial[c];
    if (!s) {
        s = aligned_alloc(SLAB, SLAB);
        /* Near the memory cap there may be room for the object but not for
         * a slab; dlmalloc serves it then, as it did before. */
        if (!s) return __real_malloc(size);
        s->free = NULL;
        s->cls = c;
        s->used = 0;
        s->bump = (char *)s + SLAB_DATA;
        markSlab(s, 1);
        pushSlab(s);
    }
    if (empty[c] == s) empty[c] = NULL;
    void *p;
    if (s->free) {
        p = s->free;
        s->free = *(void **)p;
    } else {
        p = s->bump;
        s->bump += size;
    }
    s->used++;
    if (!s->free && s->bump + size > (char *)s + SLAB) unlinkSlab(s); /* full */
    return p;
}

static void smallFree(void *p) {
    slab *s = slabOf(p);
    size_t size = s->cls * STEP;
    int was_full = !s->free && s->bump + size > (char *)s + SLAB;
    *(void **)p = s->free;
    s->free = p;
    if (was_full) pushSlab(s);
    if (--s->used == 0) {
        if (!empty[s->cls]) {
            empty[s->cls] = s;
            return;
        }
        unlinkSlab(s);
        markSlab(s, 0);
        __real_free(s);
    }
}

void *__wrap_malloc(size_t n) {
    if (n <= MAX_SMALL) return smallAlloc(n ? (n + STEP - 1) / STEP : 1);
    return __real_malloc(n);
}

void __wrap_free(void *p) {
    if (!p) return;
    if (isSlab(p))
        smallFree(p);
    else
        __real_free(p);
}

size_t __wrap_malloc_usable_size(void *p) {
    if (!p) return 0;
    return isSlab(p) ? slabOf(p)->cls * STEP : __real_malloc_usable_size(p);
}

void *__wrap_realloc(void *p, size_t n) {
    if (!p) return __wrap_malloc(n);
    if (n == 0) {
        __wrap_free(p);
        return NULL;
    }
    if (!isSlab(p) && n > MAX_SMALL) return __real_realloc(p, n);
    size_t old = __wrap_malloc_usable_size(p);
    if (isSlab(p) && n <= old && n > old - STEP) return p;
    void *r = __wrap_malloc(n);
    if (!r) return NULL;
    memcpy(r, p, old < n ? old : n);
    __wrap_free(p);
    return r;
}

void *__wrap_calloc(size_t count, size_t size) {
    if (size && count > (size_t)-1 / size) return NULL;
    size_t n = count * size;
    void *p = __wrap_malloc(n);
    if (p) memset(p, 0, n);
    return p;
}
