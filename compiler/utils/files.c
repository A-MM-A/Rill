#define _POSIX_C_SOURCE 200809L

#include "utils/files.h"
#include "utils/errors.h"
#include "utils/memory.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#define make_directory(path) _mkdir(path)
#else
#define make_directory(path) mkdir((path), 0755)
#endif

char *file_read_all(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (!file) {
        error_general("cannot open '%s': %s", path, strerror(errno));
        return NULL;
    }

    size_t capacity = 4096;
    size_t length = 0;
    char *buffer = xmalloc(capacity);
    size_t read;
    while ((read = fread(buffer + length, 1, capacity - length - 1, file)) > 0) {
        length += read;
        if (length + 1 == capacity) {
            capacity *= 2;
            buffer = xrealloc(buffer, capacity);
        }
    }

    bool failed = ferror(file);
    fclose(file);
    if (failed) {
        error_general("cannot read '%s'", path);
        free(buffer);
        return NULL;
    }
    buffer[length] = '\0';
    return buffer;
}

char *path_stem(const char *path)
{
    const char *start = path;
    for (const char *p = path; *p; p++) {
        if (*p == '/' || *p == '\\') start = p + 1;
    }
    const char *dot = strrchr(start, '.');
    size_t length = (dot && dot != start) ? (size_t)(dot - start) : strlen(start);
    return xstrndup(start, length);
}

bool path_has_extension(const char *path, const char *extension)
{
    size_t path_length = strlen(path);
    size_t extension_length = strlen(extension);
    return path_length > extension_length &&
           strcmp(path + path_length - extension_length, extension) == 0;
}

bool dir_ensure(const char *path)
{
    if (make_directory(path) == 0 || errno == EEXIST) return true;
    error_general("cannot create directory '%s': %s", path, strerror(errno));
    return false;
}

bool file_copy(const char *from, const char *to)
{
    char *contents = file_read_all(from);
    if (!contents) return false;

    FILE *out = fopen(to, "wb");
    if (!out) {
        error_general("cannot write '%s': %s", to, strerror(errno));
        free(contents);
        return false;
    }
    size_t length = strlen(contents);
    bool ok = fwrite(contents, 1, length, out) == length;
    if (fclose(out) != 0) ok = false;
    if (!ok) error_general("cannot write '%s'", to);
    free(contents);
    return ok;
}
