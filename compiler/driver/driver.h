#ifndef RILL_DRIVER_H
#define RILL_DRIVER_H

/*
 * The driver runs the compiler stages in order for each CLI command.
 * Each function returns the process exit status.
 */

enum {
    RILL_EXIT_OK = 0,
    RILL_EXIT_ERROR = 1,    /* the Rill program has errors, or a build step failed */
    RILL_EXIT_USAGE = 2,    /* the command line was wrong */
};

int driver_tokens(const char *path);    /* lex, print tokens */
int driver_ast(const char *path);       /* lex + parse, print AST */
int driver_compile(const char *path);   /* full pipeline, then run the program */

/* Compiler stages for driver_show_stages: DRIVER_STAGE(1) is the lexer ... DRIVER_STAGE(6) the C code. */
#define DRIVER_STAGE(number) (1u << (number))
#define DRIVER_ALL_STAGES (DRIVER_STAGE(1) | DRIVER_STAGE(2) | DRIVER_STAGE(3) | \
                           DRIVER_STAGE(4) | DRIVER_STAGE(5) | DRIVER_STAGE(6))

/* Like compile, but print what the chosen stages produce (--show-all, --show-2,4, ...). */
int driver_show_stages(const char *path, unsigned stages);

#endif
