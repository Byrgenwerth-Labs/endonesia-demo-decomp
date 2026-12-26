/*
====================================================================================================

    memory.c -- the game's own allocator, for a stretch of memory that initialize_memory is given

    The blocks form a ring, in the order of their addresses, that begins and ends with block_chain.
    A block's size includes its head, and is a multiple of 16.

====================================================================================================
*/
#include "common.h"

#define MEMBLOCK_MAGIC 0xA5
#define MEMBLOCK_HEAD 16                  // bytes in front of a block's body

static struct memblock block_chain;
static char *memory_heap;
u_int otk_heap;

/*
================
initialize_memory
================
*/
void initialize_memory(char *top, char *end)
{
    struct memblock *block = (struct memblock *) top;    // our name

    memory_heap = top;

    block_chain.size = sizeof(struct memblock);
    block_chain.magic = MEMBLOCK_MAGIC;
    block_chain.occupied = TRUE;
    block_chain.next = block_chain.prev = block;

    block->size = end - top;
    block->magic = MEMBLOCK_MAGIC;
    block->occupied = FALSE;
    block->next = block->prev = &block_chain;
}

/*
================
_otkMalloc

Takes the first free block that is large enough, and cuts off what isn't needed.
================
*/
void *_otkMalloc(int size)
{
    struct memblock *p;
    struct memblock *s;
    int nbytes;

    nbytes = (size + MEMBLOCK_HEAD + 15) & 0xFFFFFFF0;
    for (p = block_chain.next; p != &block_chain; p = p->next) {
        if (!p->occupied && p->size >= nbytes) {
            if (p->size - nbytes > MEMBLOCK_HEAD) {
                s = (struct memblock *) ((char *) p + nbytes);
                s->size = p->size - nbytes;
                s->magic = MEMBLOCK_MAGIC;
                s->occupied = FALSE;

                p->next->prev = s;
                s->next = p->next;
                p->next = s;
                s->prev = p;

                p->size = nbytes;
                p->occupied = TRUE;
            } else {
                p->occupied = TRUE;
            }
            return p->body;
        }
    }
    return NULL;
}

/*
================
otkMalloc
================
*/
void *otkMalloc(int size)
{
    void *ptr = _otkMalloc(size);

    if ((u_int) ptr > otk_heap) {
        otk_heap = (u_int) ptr;
    }
    return ptr;
}

/*
================
otkFree

Joins the block with its free neighbours.
================
*/
void otkFree(void *block)
{
    struct memblock *mem;

    mem = (struct memblock *) ((char *) block - MEMBLOCK_HEAD);
    if (mem->magic == MEMBLOCK_MAGIC) {
        if (!mem->prev->occupied) {
            mem->next->prev = mem->prev;
            mem->prev->next = mem->next;
            mem->prev->size += mem->size;
            mem = mem->prev;
        }
        if (!mem->next->occupied) {
            mem->next->next->prev = mem;
            mem->size += mem->next->size;
            mem->next = mem->next->next;
        }
        mem->occupied = FALSE;
    }
}
