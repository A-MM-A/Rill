#include "cli/cli.h"
#include "driver/driver.h"
#include "utils/errors.h"
#include "utils/files.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const char *name;
    int (*run)(const char *path);
    int (*run_stages)(const char *path, unsigned stages);  /* with --show-..., or NULL if the command has no such option */
    const char *summary;
} Command;

#define SHOW_PREFIX "--show-"

/* To add a command: add a driver function and one line here. */
static const Command commands[] = {
    { "compile", driver_compile, driver_show_stages, "Check the program, translate it to C, build it and run it" },
    { "tokens",  driver_tokens,  NULL,               "Show the tokens the lexer produces" },
    { "ast",     driver_ast,     NULL,               "Show the syntax tree the parser builds" },
};
static const int command_count = sizeof commands / sizeof commands[0];

static void print_usage(FILE *out)
{
    fprintf(out, "Rill compiler\n\nUsage: rill <command> <file.rill>\n\nCommands:\n");
    for (int i = 0; i < command_count; i++) {
        fprintf(out, "  %-8s <file>  %s\n", commands[i].name, commands[i].summary);
    }
    fprintf(out, "  %-16s %s\n", "help", "Show this message");
    fprintf(out, "\nOptions for compile:\n");
    fprintf(out, "  %-16s %s\n", "--show-all", "Print what every compiler stage produces, then run the program");
    fprintf(out, "  %-16s %s\n", "--show-N", "Print only stage N, or several: --show-2,4 or --show-24");
    fprintf(out, "  %-16s %s\n", "", "1 tokens, 2 AST, 3 type-checked AST and symbol table,");
    fprintf(out, "  %-16s %s\n", "", "4 intermediate code, 5 optimised code, 6 C code");
    fprintf(out, "\nExamples:\n  ./rill compile programs/hello.rill\n");
    fprintf(out, "  ./rill compile programs/hello.rill --show-all\n");
    fprintf(out, "  ./rill compile programs/hello.rill --show-4,5\n");
}

/*
 * Read the stages named by a --show-... option and add them to `stages`:
 * "--show-all" is every stage, "--show-3" stage 3, and "--show-1,4,6" or
 * "--show-146" stages 1, 4 and 6.
 * Returns false if the option is not written that way.
 */
static bool parse_show_option(const char *option, unsigned *stages)
{
    const char *list = option + strlen(SHOW_PREFIX);
    if (strcmp(list, "all") == 0) {
        *stages |= DRIVER_ALL_STAGES;
        return true;
    }
    /* Digits 1 to 6, each at most once, optionally separated by commas. */
    unsigned chosen = 0;
    for (const char *c = list;; c++) {
        if (*c < '1' || *c > '6' || (chosen & DRIVER_STAGE(*c - '0'))) return false;
        chosen |= DRIVER_STAGE(*c - '0');
        if (c[1] == '\0') break;
        if (c[1] == ',') c++;
    }
    *stages |= chosen;
    return true;
}

/*
 * Run one command. `args` are the words after the command name: the source
 * file, and any --show-... options (before or after the file).
 */
static int run_command(const Command *command, int arg_count, char **args)
{
    const char *file = NULL;
    int file_count = 0;
    unsigned stages = 0;    /* stages chosen with --show-...; none means a plain run */
    for (int i = 0; i < arg_count; i++) {
        if (strncmp(args[i], SHOW_PREFIX, strlen(SHOW_PREFIX)) == 0) {
            if (!parse_show_option(args[i], &stages)) {
                error_general("'%s' is not a valid option: use --show-all, or stage numbers 1 to 6 "
                              "such as --show-2, --show-1,4,6 or --show-146", args[i]);
                return RILL_EXIT_USAGE;
            }
        } else if (args[i][0] == '-') {
            error_general("unknown option '%s'. Run 'rill help' to see the options.", args[i]);
            return RILL_EXIT_USAGE;
        } else {
            file = args[i];
            file_count++;
        }
    }

    if (file_count != 1) {
        error_general("'%s' needs one source file, for example: rill %s programs/hello.rill",
                      command->name, command->name);
        return RILL_EXIT_USAGE;
    }
    if (stages != 0 && !command->run_stages) {
        error_general("the --show-... options only work with 'compile', for example: "
                      "rill compile programs/hello.rill --show-all");
        return RILL_EXIT_USAGE;
    }
    if (!path_has_extension(file, ".rill")) {
        error_general("'%s' is not a Rill source file (expected a .rill file)", file);
        return RILL_EXIT_USAGE;
    }
    return stages != 0 ? command->run_stages(file, stages) : command->run(file);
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
        if (strcmp(name, commands[i].name) == 0) return run_command(&commands[i], argc - 2, argv + 2);
    }

    error_general("unknown command '%s'. Run 'rill help' to see the commands.", name);
    return RILL_EXIT_USAGE;
}
