#define _POSIX_C_SOURCE 200809L

#include "toolchain/toolchain.h"
#include "utils/errors.h"
#include "utils/memory.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define NULL_DEVICE "NUL"
/* cmd.exe removes the outer pair of quotes, so the path needs a second pair:
 * without quotes it cannot run a path that contains '/' or a space. */
#define RUN_FORMAT "\"\"%s\"\""
#else
#include <sys/wait.h>
#define NULL_DEVICE "/dev/null"
#define RUN_FORMAT "\"%s\""
#endif

static bool compiler_works(const char *cc)
{
    char command[512];
    snprintf(command, sizeof command, "%s --version > " NULL_DEVICE " 2>&1", cc);
    return system(command) == 0;
}

/* $CC if set, otherwise the first working one of cc, gcc, clang. NULL if none. */
static const char *find_c_compiler(void)
{
    static const char *found = NULL;
    if (found) return found;

    const char *from_env = getenv("CC");
    if (from_env && *from_env && compiler_works(from_env)) return found = from_env;

    static const char *candidates[] = { "cc", "gcc", "clang" };
    for (size_t i = 0; i < sizeof candidates / sizeof candidates[0]; i++) {
        if (compiler_works(candidates[i])) return found = candidates[i];
    }
    return NULL;
}

bool toolchain_compile(const char *c_path, const char *exe_path, const char *runtime_dir)
{
    const char *cc = find_c_compiler();
    if (!cc) {
        error_general("no C compiler found. Install gcc or clang, or set the CC environment variable.");
        return false;
    }

    size_t size = strlen(cc) + strlen(c_path) + strlen(exe_path) + strlen(runtime_dir) + 64;
    char *command = xmalloc(size);
    /* -w: warnings in generated code are the compiler's problem, not the Rill programmer's.
     * -fwrapv: number overflow wraps around instead of being undefined behaviour. */
    snprintf(command, size, "%s -std=c11 -w -fwrapv -I\"%s\" -o \"%s\" \"%s\" -lm",
             cc, runtime_dir, exe_path, c_path);
    int status = system(command);
    free(command);

    if (status != 0) {
        error_general("the generated C code in '%s' did not compile. "
                      "This is a bug in the Rill compiler, not in your program.", c_path);
        return false;
    }
    return true;
}

int toolchain_run(const char *exe_path)
{
    size_t size = strlen(exe_path) + sizeof RUN_FORMAT;
    char *command = xmalloc(size);
    snprintf(command, size, RUN_FORMAT, exe_path);

    fflush(stdout);
    fflush(stderr);
    int status = system(command);
    free(command);

#ifdef _WIN32
    return status;
#else
    if (status == -1) {
        error_general("could not run '%s'", exe_path);
        return 1;
    }
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    return 1;   /* stopped by a signal, e.g. a crash */
#endif
}

const char *toolchain_exe_suffix(void)
{
#ifdef _WIN32
    return ".exe";
#else
    return "";
#endif
}
