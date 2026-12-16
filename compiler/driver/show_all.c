/*
 * `rill compile FILE --show-all` (or --show-2, --show-1,4,6, ...): compile and
 * run a program like `compile`, but print what the chosen stages produce:
 *
 *   1. Lexical analysis          the tokens
 *   2. Syntax analysis           the AST
 *   3. Semantic analysis         the type-checked tree and the symbol table
 *   4. Intermediate code         three-address code and quadruples
 *   5. Code optimisation         the optimised three-address code
 *   6. Target code               the generated C, then build and run it
 *
 * Every stage still runs, because each one needs the result of the one before;
 * only the chosen stages are printed. If any stage finds errors they are shown
 * (on stderr, as usual) and the later stages are not run.
 */
#include "driver/driver.h"
#include "driver/driver_internal.h"
#include "ir/ir.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/semantic.h"
#include "toolchain/toolchain.h"
#include "utils/errors.h"
#include "utils/files.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RULE "------------------------------------------------------------"

/* ---------- Layout ---------- */

static const char *const stage_titles[] = {
    "", "LEXICAL ANALYSIS", "SYNTAX ANALYSIS", "SEMANTIC ANALYSIS",
    "INTERMEDIATE CODE GENERATION", "CODE OPTIMISATION", "TARGET CODE (C)",
};

static bool wanted(unsigned stages, int number)
{
    return (stages & DRIVER_STAGE(number)) != 0;
}

static void print_stage(int number, const char *what)
{
    const char *title = stage_titles[number];
    printf("\n%d. %s\n%s\n", number, title, RULE);
    printf("(%s)\n\n", what);
}

static void print_result(const char *result)
{
    printf("\nResult: %s\n", result);
}

/*
 * A stage found errors. The error messages themselves were already printed
 * by error_at() on stderr; say where the compiler stopped.
 */
static int stop_at_stage(int stage, const char *kind)
{
    fflush(stderr);
    int count = errors_count();
    printf("\nResult: %d %s error%s (shown above)\n", count, kind, count == 1 ? "" : "s");
    printf("\n%s\nCompilation failed at stage %d (%s). ", RULE, stage, stage_titles[stage]);
    if (stage < 6) printf("Stages %d to 6 were not run.", stage + 1);
    printf("\nExit code = %d\n", RILL_EXIT_ERROR);
    return RILL_EXIT_ERROR;
}

/* Paths inside the project are shown from the project root: programs/builds/x.c */
static const char *short_path(const char *path)
{
    const char *home = driver_home();
    size_t length = strlen(home);
    if (strncmp(path, home, length) == 0 && path[length] == '/') return path + length + 1;
    return path;
}

/* ---------- Stage 3: symbol table ---------- */

static void print_symbol(const char *name, RillType type, const char *kind, int depth, SourceLoc loc)
{
    char scope[32];
    if (depth == 0) {
        snprintf(scope, sizeof scope, "global");
    } else {
        snprintf(scope, sizeof scope, "block (level %d)", depth);
    }
    char declared[32];
    snprintf(declared, sizeof declared, "%d:%d", loc.line, loc.column);
    printf("%-16s %-9s %-14s %-18s %s\n", name, type_name(type), kind, scope, declared);
}

static void symbols_in_block(const Block *block, int depth);

/* Every variable a statement declares, including those in its nested blocks. */
static void symbols_in_stmt(const Stmt *stmt, int depth)
{
    switch (stmt->kind) {
    case STMT_MAKE:
        print_symbol(stmt->as.make.name, stmt->as.make.type, "variable", depth, stmt->loc);
        break;
    case STMT_WHEN:
        for (int i = 0; i < stmt->as.when.branch_count; i++) {
            symbols_in_block(&stmt->as.when.branches[i].body, depth + 1);
        }
        if (stmt->as.when.has_otherwise) symbols_in_block(&stmt->as.when.otherwise_body, depth + 1);
        break;
    case STMT_REPEAT_WHILE:
        symbols_in_block(&stmt->as.repeat_while.body, depth + 1);
        break;
    case STMT_REPEAT_COUNT:
        /* The counter lives in the loop's own scope (language.md section 9.2). */
        print_symbol(stmt->as.repeat_count.counter, TYPE_NUMBER, "loop counter", depth + 1, stmt->loc);
        symbols_in_block(&stmt->as.repeat_count.body, depth + 1);
        break;
    default:
        break;
    }
}

static void symbols_in_block(const Block *block, int depth)
{
    for (int i = 0; i < block->count; i++) symbols_in_stmt(block->items[i], depth);
}

static void print_symbol_table(const Program *program)
{
    printf("Symbol table:\n");
    printf("%-16s %-9s %-14s %-18s %s\n", "NAME", "TYPE", "KIND", "SCOPE", "DECLARED");
    symbols_in_block(&program->statements, 0);
}

/* ---------- Stage 5: what the optimiser did ---------- */

/* Print `text` (one or more lines) after `label`, lining up the later lines under the first. */
static void print_labelled_lines(const char *label, const char *text)
{
    printf("       %-8s", label);
    for (const char *c = text; *c; c++) {
        putchar(*c);
        if (*c == '\n') printf("       %-8s", "");
    }
    putchar('\n');
}

static void print_changes(const IrChangeLog *log)
{
    printf("\nHow it was optimised, step by step:\n");
    if (log->count == 0) {
        printf("  nothing to change: the code was already as simple as these optimisations can make it\n");
        return;
    }
    for (int i = 0; i < log->count; i++) {
        const IrChange *change = &log->items[i];
        printf("\n  %2d. %s\n", i + 1, ir_technique_name(change->technique));
        print_labelled_lines("before:", change->before);
        print_labelled_lines("after:", change->after);
        print_labelled_lines("why:", change->why);
    }
}

static void print_change_summary(const IrChangeLog *log)
{
    if (log->count == 0) return;
    printf("\nSummary of optimisations:\n");
    for (int technique = 0; technique < OPT_TECHNIQUE_COUNT; technique++) {
        int count = ir_change_count(log, (IrTechnique)technique);
        if (count > 0) printf("  %-30s %d\n", ir_technique_name((IrTechnique)technique), count);
    }
}

/* ---------- Stages 4 to 6 ---------- */

static void show_intermediate_code(const Program *program, unsigned stages)
{
    IrProgram ir;
    ir_generate(program, &ir);
    char result[128];

    if (wanted(stages, 4)) {
        print_stage(4, "checked AST -> three-address code: one operation per line, temporaries t1, t2, ..., labels L1, L2, ...");
        printf("Three-address code:\n");
        ir_print(&ir, stdout);
        printf("\nQuadruples:\n");
        ir_print_quadruples(&ir, stdout);
        snprintf(result, sizeof result, "%d instructions, %d temporaries, %d labels",
                 ir.count, ir.temp_count, ir.label_count);
        print_result(result);
    }

    if (wanted(stages, 5)) {
        print_stage(5, "peephole optimisation of the three-address code; the program still does exactly the same");
        if (wanted(stages, 4)) {
            printf("Before: the three-address code from stage 4 above (%d instructions).\n", ir.count);
        } else {
            printf("Before optimisation (three-address code from stage 4):\n");
            ir_print(&ir, stdout);
        }
    }

    int before = ir.count;
    IrChangeLog log = {0};
    ir_optimize(&ir, &log);

    if (wanted(stages, 5)) {
        print_changes(&log);
        printf("\nAfter optimisation:\n");
        ir_print(&ir, stdout);
        print_change_summary(&log);
        snprintf(result, sizeof result, "%d instructions -> %d instructions", before, ir.count);
        print_result(result);
    }

    ir_change_log_free(&log);
    ir_free(&ir);
}

/* Stage 6. Returns false if the C file could not be written or compiled. */
static bool show_target_code(const Program *program, const char *path, BuildPaths *paths, bool show)
{
    if (show) print_stage(6, "checked AST -> C source code, then the system C compiler builds it");
    if (!driver_write_c(program, path, paths)) return false;

    if (show) {
        char *c_source = file_read_all(paths->c_path);
        if (!c_source) return false;
        printf("The code has been converted to C in %s:\n\n%s", short_path(paths->c_path), c_source);
        free(c_source);
        printf("\nBuilding with the C compiler...\n");
    }
    fflush(stdout);
    if (!toolchain_compile(paths->c_path, paths->exe_path, paths->runtime_dir)) return false;
    if (show) print_result("compiled successfully with no errors");
    return true;
}

/* "all stages" or "stages 1, 3" */
static void print_banner(const char *path, unsigned stages)
{
    printf("%s\nRill compiler: ", RULE);
    if (stages == DRIVER_ALL_STAGES) {
        printf("all stages");
    } else {
        int count = 0;
        for (int i = 1; i <= 6; i++) count += wanted(stages, i);
        printf("%s", count == 1 ? "stage" : "stages");
        const char *separator = " ";
        for (int i = 1; i <= 6; i++) {
            if (!wanted(stages, i)) continue;
            printf("%s%d", separator, i);
            separator = ", ";
        }
    }
    printf(" for %s\n%s\n", path, RULE);
}

/* ---------- The whole pipeline ---------- */

int driver_show_stages(const char *path, unsigned stages)
{
    print_banner(path, stages);

    errors_reset(path);
    char *source = file_read_all(path);
    if (!source) return RILL_EXIT_ERROR;

    /* 1. Lexer */
    if (wanted(stages, 1)) print_stage(1, "lexer: source text -> tokens");
    fflush(stdout);
    TokenList tokens = {0};
    if (!lex_source(source, &tokens)) {
        token_list_free(&tokens);
        free(source);
        return stop_at_stage(1, "lexical");
    }
    if (wanted(stages, 1)) {
        tokens_print(&tokens, stdout);
        char result[128];
        snprintf(result, sizeof result, "%d tokens, no lexical errors", tokens.count);
        print_result(result);
    }

    /* 2. Parser */
    if (wanted(stages, 2)) print_stage(2, "parser: tokens -> abstract syntax tree (AST)");
    fflush(stdout);
    Program *program = parse_program(&tokens);
    token_list_free(&tokens);
    free(source);
    if (!program) return stop_at_stage(2, "syntax");
    if (wanted(stages, 2)) {
        ast_print(program, stdout);
        print_result("no syntax errors");
    }

    /* 3. Semantic analysis */
    if (wanted(stages, 3)) print_stage(3, "checks the meaning of the AST: scopes, declarations, types");
    fflush(stdout);
    if (!semantic_check(program)) {
        program_free(program);
        return stop_at_stage(3, "semantic");
    }
    if (wanted(stages, 3)) {
        printf("Type-checked syntax tree:\n");
        ast_print_typed(program, stdout);
        printf("\n");
        print_symbol_table(program);
        print_result("no semantic errors");
    }

    /* 4 and 5. Intermediate code and optimisation (only used for showing) */
    if (wanted(stages, 4) || wanted(stages, 5)) show_intermediate_code(program, stages);

    /* 6. Target code, then build */
    BuildPaths paths;
    bool built = show_target_code(program, path, &paths, wanted(stages, 6));
    program_free(program);
    if (!built) {
        printf("\n%s\nCompilation failed at stage 6 (%s).\nExit code = %d\n",
               RULE, stage_titles[6], RILL_EXIT_ERROR);
        return RILL_EXIT_ERROR;
    }

    /* Run it */
    printf("\nPROGRAM OUTPUT\n%s\n", RULE);
    int status = toolchain_run(paths.exe_path);
    printf("%s\nExit code = %d\n", RULE, status);
    return status;
}
