#ifndef MEMORY_H
#define MEMORY_H

#define PAGE_SIZE 4096
#define MAX_FRAMES 1024

/* Kernel heap (backs the malloc()/free() system calls) */
#define HEAP_FRAMES      16          /* 16 x 4 KB = 64 KB heap          */
#define HEAP_ERR_INVALID (-1)        /* pointer is not a heap block     */
#define HEAP_ERR_DOUBLE  (-2)        /* block was already freed         */

void memory_init(void);

void* alloc_frame(void);
void free_frame(void* address);

/* Allocate / release `count` physically contiguous frames. */
void* alloc_contiguous_frames(unsigned int count);
void free_contiguous_frames(void* address, unsigned int count);

unsigned int get_total_frames(void);
unsigned int get_free_frames(void);

/* ---------- heap ---------- */
void  heap_init(void);

/* owner = PID that owns the block (0 = kernel). Returns 0 on failure. */
void *heap_alloc(unsigned int size, int owner);

/* Returns 0 on success, HEAP_ERR_INVALID or HEAP_ERR_DOUBLE. */
int   heap_free(void *pointer);

/* Free every block owned by `owner`; returns how many were freed. */
int   heap_free_owner(int owner);

unsigned int heap_total_bytes(void);
unsigned int heap_used_bytes(void);
unsigned int heap_free_bytes(void);
int          heap_used_blocks(void);
int          heap_block_count(void);

/* Walk the block list: returns 1 and fills the outputs, 0 past the end. */
int heap_get_block(int index, unsigned int *address, unsigned int *size,
                   int *is_free, int *owner);

#endif
