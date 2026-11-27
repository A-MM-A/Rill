#ifndef RILL_MEMORY_H
#define RILL_MEMORY_H

#include <stddef.h>

/*
 * Allocation helpers that never return NULL. If memory runs out they print a
 * message and exit, so callers do not have to check every allocation.
 */
void *xmalloc(size_t size);
void *xcalloc(size_t count, size_t size);
void *xrealloc(void *pointer, size_t size);
char *xstrdup(const char *text);
char *xstrndup(const char *text, size_t length);

#endif
