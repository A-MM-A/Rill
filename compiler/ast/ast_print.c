/*
 * Prints the AST for `rill ast`.
 * Output format: compiler/instructions.md.
 *
 * One node per line, indented two spaces per level of depth. Each print
 * function receives the depth of the node it prints; its children are
 * printed at depth + 1.
 */
#include "ast/ast.h"

#include <string.h>

static void print_block_items(const Block *block, int depth, FILE *out);

static void print_indent(int depth, FILE *out)
{
    for (int i = 0; i < depth; i++) fputs("  ", out);
}

/* ---------- Expressions ---------- */

/*
 * Same format as the runtime's rill_decimal_to_text, so `rill ast` shows a
 * decimal the way `show` would: 15 significant digits, and a ".0" on whole
 * values so that 10.0 is not mistaken for the number 10.
 */
static void print_decimal(double value, FILE *out)
{
    char buffer[64];
    snprintf(buffer, sizeof buffer, "%.15g", value);
    if (strspn(buffer, "-0123456789") == strlen(buffer)) strcat(buffer, ".0");
    fputs(buffer, out);
}

/* Write text in double quotes, turning special characters back into escapes. */
static void print_quoted_text(const char *text, FILE *out)
{
    fputc('"', out);
    for (const char *c = text; *c; c++) {
        switch (*c) {
        case '"':  fputs("\\\"", out); break;
        case '\\': fputs("\\\\", out); break;
        case '\n': fputs("\\n", out); break;
        case '\t': fputs("\\t", out); break;
        default:   fputc(*c, out); break;
        }
    }
    fputc('"', out);
}

static void print_expr(const Expr *expr, int depth, FILE *out)
{
    print_indent(depth, out);

    switch (expr->kind) {
    case EXPR_NUMBER:
        fprintf(out, "Number %lld\n", expr->as.number);
        break;
    case EXPR_DECIMAL:
        fputs("Decimal ", out);
        print_decimal(expr->as.decimal, out);
        fputc('\n', out);
        break;
    case EXPR_TEXT:
        fputs("Text ", out);
        print_quoted_text(expr->as.text, out);
        fputc('\n', out);
        break;
    case EXPR_FLAG:
        fprintf(out, "Flag %s\n", expr->as.flag ? "true" : "false");
        break;
    case EXPR_VARIABLE:
        fprintf(out, "Variable %s\n", expr->as.variable);
        break;
    case EXPR_UNARY:
        fprintf(out, "Unary %s\n", operator_symbol(expr->as.unary.op));
        print_expr(expr->as.unary.operand, depth + 1, out);
        break;
    case EXPR_BINARY:
        fprintf(out, "Binary %s\n", operator_symbol(expr->as.binary.op));
        print_expr(expr->as.binary.left, depth + 1, out);
        print_expr(expr->as.binary.right, depth + 1, out);
        break;
    }
}

/* ---------- Statements ---------- */

/* A "Body" line followed by the block's statements (printed even when empty). */
static void print_body(const Block *body, int depth, FILE *out)
{
    print_indent(depth, out);
    fputs("Body\n", out);
    print_block_items(body, depth + 1, out);
}

static void print_when(const Stmt *stmt, int depth, FILE *out)
{
    print_indent(depth, out);
    fputs("When\n", out);

    for (int i = 0; i < stmt->as.when.branch_count; i++) {
        const WhenBranch *branch = &stmt->as.when.branches[i];
        print_indent(depth + 1, out);
        fputs("Branch\n", out);
        print_expr(branch->condition, depth + 2, out);
        print_body(&branch->body, depth + 2, out);
    }

    /* The final otherwise holds its statements directly, without a Body line. */
    if (stmt->as.when.has_otherwise) {
        print_indent(depth + 1, out);
        fputs("Otherwise\n", out);
        print_block_items(&stmt->as.when.otherwise_body, depth + 2, out);
    }
}

static void print_stmt(const Stmt *stmt, int depth, FILE *out)
{
    if (stmt->kind == STMT_WHEN) {
        print_when(stmt, depth, out);
        return;
    }

    print_indent(depth, out);
    switch (stmt->kind) {
    case STMT_MAKE:
        fprintf(out, "Make %s %s\n", type_name(stmt->as.make.type), stmt->as.make.name);
        if (stmt->as.make.value) print_expr(stmt->as.make.value, depth + 1, out);
        break;
    case STMT_SET:
        fprintf(out, "Set %s\n", stmt->as.set.name);
        print_expr(stmt->as.set.value, depth + 1, out);
        break;
    case STMT_SHOW:
        fputs("Show\n", out);
        print_expr(stmt->as.show.value, depth + 1, out);
        break;
    case STMT_READ:
        fprintf(out, "Read %s\n", stmt->as.read.name);
        break;
    case STMT_REPEAT_WHILE:
        fputs("RepeatWhile\n", out);
        print_expr(stmt->as.repeat_while.condition, depth + 1, out);
        print_body(&stmt->as.repeat_while.body, depth + 1, out);
        break;
    case STMT_REPEAT_COUNT:
        fprintf(out, "RepeatCount %s\n", stmt->as.repeat_count.counter);
        print_expr(stmt->as.repeat_count.count, depth + 1, out);
        print_body(&stmt->as.repeat_count.body, depth + 1, out);
        break;
    case STMT_BREAK:
        fputs("Break\n", out);
        break;
    case STMT_SKIP:
        fputs("Skip\n", out);
        break;
    case STMT_WHEN:
        break;   /* handled above */
    }
}

static void print_block_items(const Block *block, int depth, FILE *out)
{
    for (int i = 0; i < block->count; i++) print_stmt(block->items[i], depth, out);
}

void ast_print(const Program *program, FILE *out)
{
    fputs("Program\n", out);
    print_block_items(&program->statements, 1, out);
}
