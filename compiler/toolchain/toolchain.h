#ifndef RILL_TOOLCHAIN_H
#define RILL_TOOLCHAIN_H

#include <stdbool.h>

/*
 * Talks to the system's C compiler and runs the programs it builds.
 * The C compiler is $CC if set, otherwise the first of cc, gcc, clang that works.
 */

/* Compile a generated C file into an executable. Reports an error and returns false on failure. */
bool toolchain_compile(const char *c_path, const char *exe_path, const char *runtime_dir);

/* Run an executable in this terminal (sharing stdin/stdout). Returns its exit status. */
int toolchain_run(const char *exe_path);

/* "" on Linux and macOS, ".exe" on Windows. */
const char *toolchain_exe_suffix(void);

#endif
