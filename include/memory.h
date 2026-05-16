#ifndef MEMORY_H
#define MEMORY_H

// Memory management functions
void mem_init(unsigned char __xdata * mem_pool, unsigned int pool_size);
void * mem_alloc(unsigned int size);
void mem_free(void * ptr);

#endif
