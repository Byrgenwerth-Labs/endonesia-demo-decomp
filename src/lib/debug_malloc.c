/*
====================================================================================================

    debug_malloc.c -- malloc and free of the game and of Sony's libraries, with the highest address
                      that they have given so far, for the memory display

====================================================================================================
*/
#include "common.h"

static int malloc_cnt = 0;
int exo_heap_top = 0;
int sce_heap_top = 0;

/*
================
debug_malloc
================
*/
void *debug_malloc(size_t size)
{
    void *ptr = malloc(size);

    if ((void *) sce_heap_top < ptr) {
        sce_heap_top = (int) ptr;
    }
    malloc_cnt++;
    return ptr;
}

/*
================
debug_free
================
*/
void debug_free(void *ptr)
{
    free(ptr);
    malloc_cnt--;
}

/*
================
sce_malloc
================
*/
void *sce_malloc(size_t size)
{
    void *ptr = malloc(size);

    if ((void *) sce_heap_top < ptr) {
        sce_heap_top = (int) ptr;
    }
    return ptr;
}

/*
================
sce_free
================
*/
void sce_free(void *ptr)
{
    free(ptr);
}
