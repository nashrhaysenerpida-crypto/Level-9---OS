#include "memory.h"

#define MEMORY_START 0x100000

static unsigned char frame_bitmap[MAX_FRAMES];

static unsigned int total_frames = MAX_FRAMES;
static unsigned int free_frames = MAX_FRAMES;


// ==========================================
// INITIALIZE PHYSICAL MEMORY
// ==========================================

void memory_init(void)
{
    unsigned int i;

    for (i = 0; i < MAX_FRAMES; i++)
    {
        frame_bitmap[i] = 0;
    }

    total_frames = MAX_FRAMES;
    free_frames = MAX_FRAMES;
}


// ==========================================
// ALLOCATE ONE PHYSICAL FRAME
// ==========================================

void* alloc_frame(void)
{
    unsigned int i;

    for (i = 0; i < MAX_FRAMES; i++)
    {
        if (frame_bitmap[i] == 0)
        {
            frame_bitmap[i] = 1;

            free_frames--;

            return (void*)(MEMORY_START +
                            (i * PAGE_SIZE));
        }
    }

    return 0;
}


// ==========================================
// FREE ONE PHYSICAL FRAME
// ==========================================

void free_frame(void* address)
{
    unsigned int frame;

    if (address == 0)
    {
        return;
    }

    if ((unsigned int)address < MEMORY_START)
    {
        return;
    }

    frame =
        ((unsigned int)address - MEMORY_START)
        / PAGE_SIZE;

    if (frame < MAX_FRAMES &&
        frame_bitmap[frame] == 1)
    {
        frame_bitmap[frame] = 0;

        free_frames++;
    }
}


// ==========================================
// ALLOCATE CONTIGUOUS FRAMES
// (needed for the heap and for process stacks)
// ==========================================

void* alloc_contiguous_frames(unsigned int count)
{
    unsigned int start;
    unsigned int run;
    unsigned int i;

    if (count == 0 || count > MAX_FRAMES)
    {
        return 0;
    }

    run = 0;

    for (start = 0; start < MAX_FRAMES; start++)
    {
        if (frame_bitmap[start] == 0)
        {
            run++;

            if (run == count)
            {
                unsigned int first = start - count + 1;

                for (i = first; i <= start; i++)
                {
                    frame_bitmap[i] = 1;
                }

                free_frames -= count;

                return (void*)(MEMORY_START +
                               (first * PAGE_SIZE));
            }
        }
        else
        {
            run = 0;
        }
    }

    return 0;
}

void free_contiguous_frames(void* address, unsigned int count)
{
    unsigned int i;

    for (i = 0; i < count; i++)
    {
        free_frame((void*)((unsigned int)address +
                           i * PAGE_SIZE));
    }
}


// ==========================================
// GET TOTAL FRAMES
// ==========================================

unsigned int get_total_frames(void)
{
    return total_frames;
}


// ==========================================
// GET FREE FRAMES
// ==========================================

unsigned int get_free_frames(void)
{
    return free_frames;
}


// ==================================================
// KERNEL HEAP  -  first-fit allocator with splitting
// and coalescing.  Every block remembers its owner
// (PID) so exit() can reclaim a dead process's memory.
// ==================================================

#define HEAP_MAGIC 0x48454150      /* "HEAP" */

struct HeapBlock
{
    unsigned int magic;
    unsigned int size;             /* payload bytes (multiple of 8)    */
    int free;                      /* 1 = free, 0 = in use             */
    int owner;                     /* PID, 0 = kernel                  */
    struct HeapBlock *next;
    unsigned int reserved;         /* keeps the header 24 bytes        */
};

#define HEADER_SIZE ((unsigned int)sizeof(struct HeapBlock))

static struct HeapBlock *heap_head = 0;
static unsigned int heap_size = 0;


void heap_init(void)
{
    void *base = alloc_contiguous_frames(HEAP_FRAMES);

    if (base == 0)
    {
        heap_head = 0;
        heap_size = 0;
        return;
    }

    heap_size = HEAP_FRAMES * PAGE_SIZE;

    heap_head = (struct HeapBlock *)base;
    heap_head->magic = HEAP_MAGIC;
    heap_head->size = heap_size - HEADER_SIZE;
    heap_head->free = 1;
    heap_head->owner = 0;
    heap_head->next = 0;
    heap_head->reserved = 0;
}

/* Merge neighbouring free blocks. */
static void heap_coalesce(void)
{
    struct HeapBlock *block = heap_head;

    while (block != 0)
    {
        if (block->free &&
            block->next != 0 &&
            block->next->free)
        {
            block->size += HEADER_SIZE + block->next->size;
            block->next = block->next->next;
        }
        else
        {
            block = block->next;
        }
    }
}

void *heap_alloc(unsigned int size, int owner)
{
    struct HeapBlock *block;
    unsigned int i;
    unsigned char *payload;

    if (heap_head == 0 || size == 0 || size > heap_size)
    {
        return 0;
    }

    /* round up to a multiple of 8 */
    size = (size + 7) & ~7u;

    for (block = heap_head; block != 0; block = block->next)
    {
        if (block->free && block->size >= size)
        {
            /* split when the remainder can hold a header + 8 bytes */
            if (block->size >= size + HEADER_SIZE + 8)
            {
                struct HeapBlock *rest =
                    (struct HeapBlock *)((unsigned char *)block +
                                         HEADER_SIZE + size);

                rest->magic = HEAP_MAGIC;
                rest->size = block->size - size - HEADER_SIZE;
                rest->free = 1;
                rest->owner = 0;
                rest->next = block->next;
                rest->reserved = 0;

                block->next = rest;
                block->size = size;
            }

            block->free = 0;
            block->owner = owner;

            /* zero-fill so stale data never leaks between users */
            payload = (unsigned char *)block + HEADER_SIZE;

            for (i = 0; i < block->size; i++)
            {
                payload[i] = 0;
            }

            return payload;
        }
    }

    return 0;
}

int heap_free(void *pointer)
{
    struct HeapBlock *block;

    if (pointer == 0 || heap_head == 0)
    {
        return HEAP_ERR_INVALID;
    }

    /*
     * Do NOT trust the pointer: walk the block list and only accept
     * an address that is exactly the start of a block's payload.
     */
    for (block = heap_head; block != 0; block = block->next)
    {
        if ((void *)((unsigned char *)block + HEADER_SIZE) == pointer)
        {
            if (block->free)
            {
                return HEAP_ERR_DOUBLE;
            }

            block->free = 1;
            block->owner = 0;

            heap_coalesce();

            return 0;
        }
    }

    return HEAP_ERR_INVALID;
}

int heap_free_owner(int owner)
{
    struct HeapBlock *block;
    int count = 0;

    for (block = heap_head; block != 0; block = block->next)
    {
        if (!block->free && block->owner == owner)
        {
            block->free = 1;
            block->owner = 0;
            count++;
        }
    }

    if (count > 0)
    {
        heap_coalesce();
    }

    return count;
}

unsigned int heap_total_bytes(void)
{
    return heap_size;
}

unsigned int heap_used_bytes(void)
{
    struct HeapBlock *block;
    unsigned int used = 0;

    for (block = heap_head; block != 0; block = block->next)
    {
        if (!block->free)
        {
            used += block->size;
        }
    }

    return used;
}

unsigned int heap_free_bytes(void)
{
    struct HeapBlock *block;
    unsigned int total = 0;

    for (block = heap_head; block != 0; block = block->next)
    {
        if (block->free)
        {
            total += block->size;
        }
    }

    return total;
}

int heap_used_blocks(void)
{
    struct HeapBlock *block;
    int count = 0;

    for (block = heap_head; block != 0; block = block->next)
    {
        if (!block->free)
        {
            count++;
        }
    }

    return count;
}

int heap_block_count(void)
{
    struct HeapBlock *block;
    int count = 0;

    for (block = heap_head; block != 0; block = block->next)
    {
        count++;
    }

    return count;
}

int heap_get_block(int index, unsigned int *address, unsigned int *size,
                   int *is_free, int *owner)
{
    struct HeapBlock *block = heap_head;

    while (block != 0 && index > 0)
    {
        block = block->next;
        index--;
    }

    if (block == 0)
    {
        return 0;
    }

    *address = (unsigned int)block + HEADER_SIZE;
    *size = block->size;
    *is_free = block->free;
    *owner = block->owner;

    return 1;
}
