#include "driver/driver.h"
#include "driver/driver_internal.h"
#include "ast/ast.h"
#include "codegen/codegen.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/semantic.h"
#include "toolchain/toolchain.h"
#include "utils/errors.h"
#include "utils/files.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

/*
 * The project root. The ./rill launcher sets RILL_HOME; the Makefile also
 * builds the root in as a fallback for running bin/rillc directly.
 */
static const char *rill_home(void)
{
    const char *home = getenv("RILL_HOME");
    if (home && *home) return home;
#ifdef RILL_DEFAULT_HOME
    return RILL_DEFAULT_HOME;
#else
    return ".";
#endif
}

/* Where generated C files and executables go: $RILL_BUILD_DIR or programs/builds. */
static void build_directory(char *out, size_t size)
{
    const char *custom = getenv("RILL_BUILD_DIR");
    if (custom && *custom) {
        snprintf(out, size, "%s", custom);
    } else {
        snprintf(out, size, "%s/programs/builds", rill_home());
    }
}

/* out = directory/name + extension. Reports an error if it does not fit. */
static bool make_path(char *out, size_t size, const char *directory, const char *name, const char *extension)
{
    int length = snprintf(out, size, "%s/%s%s", directory, name, extension);
    if (length < 0 || (size_t)length >= size) {
        error_general("path is too long: '%s/%s%s'", directory, name, extension);
        return false;
    }
    return true;
}

/*
 * The front end: lexer -> parser -> (optionally) semantic analysis.
 * Returns the program, or NULL if any stage reported an error.
 */
static Program *front_end(const char *path, bool run_semantic)
{
    errors_reset(path);
    char *source = file_read_all(path);
    if (!source) return NULL;

    TokenList tokens = {0};
    Program *program = NULL;
    if (lex_source(source, &tokens)) {
        program = parse_program(&tokens);
        if (program && run_semantic && !semantic_check(program)) {
            program_free(program);
            program = NULL;
        }
    }
    token_list_free(&tokens);
    free(source);
    return program;
}

int driver_tokens(const char *path)
{
    errors_reset(path);
    char *source = file_read_all(path);
    if (!source) return RILL_EXIT_ERROR;

    TokenList tokens = {0};
    bool ok = lex_source(source, &tokens);
    if (ok) tokens_print(&tokens, stdout);

    token_list_free(&tokens);
    free(source);
    return ok ? RILL_EXIT_OK : RILL_EXIT_ERROR;
}

int driver_ast(const char *path)
{
    Program *program = front_end(path, false);
    if (!program) return RILL_EXIT_ERROR;

    ast_print(program, stdout);
    program_free(program);
    return RILL_EXIT_OK;
}

static bool write_c_file(const Program *program, const char *c_path)
{
    FILE *out = fopen(c_path, "w");
    if (!out) {
        error_general("cannot write '%s'", c_path);
        return false;
    }
    bool ok = codegen_program(program, out);
    if (fclose(out) != 0) ok = false;
    if (!ok) error_general("failed to generate '%s'", c_path);
    return ok;
}

bool driver_write_c(const Program *program, const char *source_path, BuildPaths *paths)
{
    char build_dir[PATH_BUFFER];
    char runtime_source[PATH_BUFFER];
    char runtime_copy[PATH_BUFFER];
    char *stem = path_stem(source_path);

    build_directory(build_dir, sizeof build_dir);
    bool paths_ok = make_path(paths->c_path, sizeof paths->c_path, build_dir, stem, ".c") &&
                    make_path(paths->exe_path, sizeof paths->exe_path, build_dir, stem, toolchain_exe_suffix()) &&
                    make_path(paths->runtime_dir, sizeof paths->runtime_dir, rill_home(), "compiler/runtime", "") &&
                    make_path(runtime_source, sizeof runtime_source, paths->runtime_dir, "rill_runtime", ".h") &&
                    make_path(runtime_copy, sizeof runtime_copy, build_dir, "rill_runtime", ".h");
    free(stem);

    /* The runtime header goes next to the generated C file, so that file can be
     * compiled on its own (e.g. `cc hello.c`) and behaves like the Rill program. */
    return paths_ok && dir_ensure(build_dir) && write_c_file(program, paths->c_path) &&
           file_copy(runtime_source, runtime_copy);
}

const char *driver_home(void)
{
    return rill_home();
}

int driver_compile(const char *path)
{
    Program *program = front_end(path, true);
    if (!program) return RILL_EXIT_ERROR;

    BuildPaths paths;
    bool generated = driver_write_c(program, path, &paths);
    program_free(program);
    if (!generated) return RILL_EXIT_ERROR;

    if (!toolchain_compile(paths.c_path, paths.exe_path, paths.runtime_dir)) return RILL_EXIT_ERROR;
    return toolchain_run(paths.exe_path);
}
