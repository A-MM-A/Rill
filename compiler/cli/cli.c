#include "cli/cli.h"
#include "driver/driver.h"
#include "utils/errors.h"
#include "utils/files.h"

#include <stdio.h>
#include <string.h>

typedef struct {
    const char *name;
    int (*run)(const char *path);
    const char *summary;
} Command;

/* To add a command: add a driver function and one line here. */
static const Command commands[] = {
    { "compile", driver_compile, "Check the program, translate it to C, build it and run it" },
    { "tokens",  driver_tokens,  "Show the tokens the lexer produces" },
    { "ast",     driver_ast,     "Show the syntax tree the parser builds" },
};
static const int command_count = sizeof commands / sizeof commands[0];

static void print_usage(FILE *out)
{
    fprintf(out, "Rill compiler\n\nUsage: rill <command> <file.rill>\n\nCommands:\n");
    for (int i = 0; i < command_count; i++) {
        fprintf(out, "  %-8s <file>  %s\n", commands[i].name, commands[i].summary);
    }
    fprintf(out, "  %-16s %s\n", "help", "Show this message");
    fprintf(out, "\nExample:\n  ./rill compile programs/hello.rill\n");
}

int cli_run(int argc, char **argv)
{
    if (argc < 2) {
        print_usage(stderr);
        return RILL_EXIT_USAGE;
    }

    const char *name = argv[1];
    if (strcmp(name, "help") == 0 || strcmp(name, "--help") == 0 || strcmp(name, "-h") == 0) {
        print_usage(stdout);
        return RILL_EXIT_OK;
    }

    for (int i = 0; i < command_count; i++) {
        if (strcmp(name, commands[i].name) != 0) continue;

        if (argc != 3) {
            error_general("'%s' needs one source file, for example: rill %s programs/hello.rill", name, name);
            return RILL_EXIT_USAGE;
        }
        if (!path_has_extension(argv[2], ".rill")) {
            error_general("'%s' is not a Rill source file (expected a .rill file)", argv[2]);
            return RILL_EXIT_USAGE;
        }
        return commands[i].run(argv[2]);
    }

    error_general("unknown command '%s'. Run 'rill help' to see the commands.", name);
    return RILL_EXIT_USAGE;
}
