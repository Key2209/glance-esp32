#pragma once
#include <stdlib.h>
#define heap_caps_aligned_calloc(alignment, count, size, flags) calloc(count, size)
#define heap_caps_calloc(count, size, flags) calloc(count, size)
#define heap_caps_free(ptr) free(ptr)
