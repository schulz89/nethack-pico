/* Optional single-threaded glibc heap sampler for the Linux smoke test.
 * Sample allocator accounting after alloc/free operations; no target inference. */
#include <malloc.h>
#include <stdio.h>
#include <unistd.h>

extern void *__libc_malloc(size_t);
extern void *__libc_calloc(size_t, size_t);
extern void *__libc_realloc(void *, size_t);
extern void __libc_free(void *);

static size_t peak_live;
static size_t peak_reserved;

static void sample_heap(void)
{
    struct mallinfo2 info = mallinfo2();
    size_t live = info.uordblks + info.hblkhd;
    size_t reserved = info.arena + info.hblkhd;
    if (live > peak_live)
        peak_live = live;
    if (reserved > peak_reserved)
        peak_reserved = reserved;
}

void *malloc(size_t bytes)
{
    void *result = __libc_malloc(bytes);
    sample_heap();
    return result;
}

void *calloc(size_t count, size_t bytes)
{
    void *result = __libc_calloc(count, bytes);
    sample_heap();
    return result;
}

void *realloc(void *pointer, size_t bytes)
{
    void *result = __libc_realloc(pointer, bytes);
    sample_heap();
    return result;
}

void free(void *pointer)
{
    __libc_free(pointer);
    sample_heap();
}

__attribute__((destructor)) static void report_heap(void)
{
    fprintf(stderr, "NH_HEAP pid=%ld peak live=%zu reserved=%zu bytes\n",
            (long) getpid(), peak_live, peak_reserved);
}
