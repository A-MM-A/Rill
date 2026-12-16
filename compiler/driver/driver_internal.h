#ifndef RILL_DRIVER_INTERNAL_H
#define RILL_DRIVER_INTERNAL_H

/*
 * Shared between the files of the driver module only (driver.c, show_all.c).
 * Other modules use driver/driver.h.
 */

#include <stdbool.h>

#include "ast/ast.h"

#define PATH_BUFFER 4096

/* Where the generated files for one program go. */
typedef struct {
    char c_path[PATH_BUFFER];       /* programs/builds/hello.c */
    char exe_path[PATH_BUFFER];     /* programs/builds/hello */
    char runtime_dir[PATH_BUFFER];  /* compiler/runtime, for the C compiler's -I */
} BuildPaths;

/*
 * Generate the C file for a checked program, and copy rill_runtime.h next to it.
 * Fills in `paths`. Reports an error and returns false on failure.
 */
bool driver_write_c(const Program *program, const char *source_path, BuildPaths *paths);

/* The project root (RILL_HOME). */
const char *driver_home(void);

#endif
