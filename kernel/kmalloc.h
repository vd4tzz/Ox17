#pragma once

#include <stddef.h>

int   kmalloc_init();
void *kmalloc(size_t size);
void  kfree(void *ptr);
