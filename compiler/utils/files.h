#ifndef RILL_FILES_H
#define RILL_FILES_H

#include <stdbool.h>

/* Read a whole file into a new NUL-terminated string. Reports an error and returns NULL on failure. */
char *file_read_all(const char *path);

/* "programs/hello.rill" -> "hello". Returns a new string. */
char *path_stem(const char *path);

/* True if the path ends with the given extension, e.g. ".rill". */
bool path_has_extension(const char *path, const char *extension);

/* Create a directory if it does not exist yet. Reports an error and returns false on failure. */
bool dir_ensure(const char *path);

/* Copy a text file. Reports an error and returns false on failure. */
bool file_copy(const char *from, const char *to);

#endif
