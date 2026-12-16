/*
 * Prints the AST for `rill ast`, and the type-checked tree for `--show-3`.
 * Output format: compiler/instructions.md.
 *
 * One node per line, indented two spaces per level of depth. Each print
 * function receives the depth of the node it prints; its children are
 * printed at depth + 1.
 *
 * Both trees come from the same walk; the only difference is that the
 * type-checked one adds the type of every expression in a column on the right.
 */
#include "ast/ast.h"
#include "utils/memory.h"

#include <stdlib.h>
#include <string.h>

#define TYPE_GAP 3          /* spaces between the longest line and its type */
#define MAX_ALIGNED 48      /* longer lines don't push the type column to the right */

typedef struct {
    FILE *out;
    bool show_types;
    bool measuring;         /* only find `longest`, print nothing */
    int longest;            /* width of the longest line that has a type */
} Printer;

static void print_block_items(Printer *printer, const Block *block, int depth);

/* ---------- Lines ---------- */

/* Characters on screen: UTF-8 continuation bytes (10xxxxxx) take no space of their own. */
static int display_width(const char *line)
{
    int width = 0;
    for (const char *c = line; *c; c++) {
        if (((unsigned char)*c & 0xC0) != 0x80) width++;
    }
    return width;
}

/* "Number", "Decimal", "Text", "Flag": written like the node names. */
static const char *type_label(RillType type)
{
    switch (type) {
    case TYPE_NUMBER:  return "Number";
    case TYPE_DECIMAL: return "Decimal";
    case TYPE_TEXT:    return "Text";
    case TYPE_FLAG:    return "Flag";
    case TYPE_UNKNOWN: break;
    }
    return "Unknown";
}

/* A line for a node that has no type: a statement, Body, Branch, ... */
static void print_line(Printer *printer, int depth, const char *label, const char *detail)
{
    if (printer->measuring) return;
    fprintf(printer->out, "%*s%s%s\n", depth * 2, "", label, detail);
}

/* A line for an expression, followed by its type if types are shown. */
static void print_expr_line(Printer *printer, int depth, RillType type,
                            const char *label, const char *detail)
{
    if (!printer->show_types) {
        print_line(printer, depth, label, detail);
        return;
    }

    int width = depth * 2 + display_width(label) + display_width(detail);
    if (printer->measuring) {
        if (width > printer->longest && width <= MAX_ALIGNED) printer->longest = width;
        return;
    }
    int padding = printer->longest - width;
    if (padding < 0) padding = 0;
    fprintf(printer->out, "%*s%s%s%*s:%s\n", depth * 2, "", label, detail,
            padding + TYPE_GAP, "", type_label(type));
}

/* ---------- Expressions ---------- */

/*
 * Same format as the runtime's rill_decimal_to_text, so `rill ast` shows a
 * decimal the way `show` would: 15 significant digits, and a ".0" on whole
 * values so that 10.0 is not mistaken for the number 10.
 */
static void format_decimal(double value, char *buffer, size_t size)
{
    snprintf(buffer, size, "%.15g", value);
    if (strspn(buffer, "-0123456789") == strlen(buffer)) strcat(buffer, ".0");
}

/*
 * The text in double quotes, with special characters turned back into
 * escapes. The caller frees the result.
 */
static char *quote_text(const char *text)
{
    /* Worst case: every character needs a backslash; plus two quotes and the end. */
    char *quoted = xmalloc(strlen(text) * 2 + 3);
    char *end = quoted;
    *end++ = '"';
    for (const char *c = text; *c; c++) {
        switch (*c) {
        case '"':  *end++ = '\\'; *end++ = '"'; break;
        case '\\': *end++ = '\\'; *end++ = '\\'; break;
        case '\n': *end++ = '\\'; *end++ = 'n'; break;
        case '\t': *end++ = '\\'; *end++ = 't'; break;
        default:   *end++ = *c; break;
        }
    }
    *end++ = '"';
    *end = '\0';
    return quoted;
}

static void print_expr(Printer *printer, const Expr *expr, int depth)
{
    char value[64];

    switch (expr->kind) {
    case EXPR_NUMBER:
        snprintf(value, sizeof value, "%lld", expr->as.number);
        print_expr_line(printer, depth, expr->type, "Number ", value);
        break;
    case EXPR_DECIMAL:
        format_decimal(expr->as.decimal, value, sizeof value);
        print_expr_line(printer, depth, expr->type, "Decimal ", value);
        break;
    case EXPR_TEXT: {
        char *quoted = quote_text(expr->as.text);
        print_expr_line(printer, depth, expr->type, "Text ", quoted);
        free(quoted);
        break;
    }
    case EXPR_FLAG:
        print_expr_line(printer, depth, expr->type, "Flag ", expr->as.flag ? "true" : "false");
        break;
    case EXPR_VARIABLE:
        print_expr_line(printer, depth, expr->type, "Variable ", expr->as.variable);
        break;
    case EXPR_UNARY:
        print_expr_line(printer, depth, expr->type, "Unary ", operator_symbol(expr->as.unary.op));
        print_expr(printer, expr->as.unary.operand, depth + 1);
        break;
    case EXPR_BINARY:
        print_expr_line(printer, depth, expr->type, "Binary ", operator_symbol(expr->as.binary.op));
        print_expr(printer, expr->as.binary.left, depth + 1);
        print_expr(printer, expr->as.binary.right, depth + 1);
        break;
    }
}

/* ---------- Statements ---------- */

/* A "Body" line followed by the block's statements (printed even when empty). */
static void print_body(Printer *printer, const Block *body, int depth)
{
    print_line(printer, depth, "Body", "");
    print_block_items(printer, body, depth + 1);
}

static void print_when(Printer *printer, const Stmt *stmt, int depth)
{
    print_line(printer, depth, "When", "");

    for (int i = 0; i < stmt->as.when.branch_count; i++) {
        const WhenBranch *branch = &stmt->as.when.branches[i];
        print_line(printer, depth + 1, "Branch", "");
        print_expr(printer, branch->condition, depth + 2);
        print_body(printer, &branch->body, depth + 2);
    }

    /* The final otherwise holds its statements directly, without a Body line. */
    if (stmt->as.when.has_otherwise) {
        print_line(printer, depth + 1, "Otherwise", "");
        print_block_items(printer, &stmt->as.when.otherwise_body, depth + 2);
    }
}

static void print_make(Printer *printer, const Stmt *stmt, int depth)
{
    char label[32];
    snprintf(label, sizeof label, "Make %s ", type_name(stmt->as.make.type));
    print_line(printer, depth, label, stmt->as.make.name);
    if (stmt->as.make.value) print_expr(printer, stmt->as.make.value, depth + 1);
}

static void print_stmt(Printer *printer, const Stmt *stmt, int depth)
{
    switch (stmt->kind) {
    case STMT_MAKE:
        print_make(printer, stmt, depth);
        break;
    case STMT_SET:
        print_line(printer, depth, "Set ", stmt->as.set.name);
        print_expr(printer, stmt->as.set.value, depth + 1);
        break;
    case STMT_SHOW:
        print_line(printer, depth, "Show", "");
        print_expr(printer, stmt->as.show.value, depth + 1);
        break;
    case STMT_READ:
        print_line(printer, depth, "Read ", stmt->as.read.name);
        break;
    case STMT_WHEN:
        print_when(printer, stmt, depth);
        break;
    case STMT_REPEAT_WHILE:
        print_line(printer, depth, "RepeatWhile", "");
        print_expr(printer, stmt->as.repeat_while.condition, depth + 1);
        print_body(printer, &stmt->as.repeat_while.body, depth + 1);
        break;
    case STMT_REPEAT_COUNT:
        print_line(printer, depth, "RepeatCount ", stmt->as.repeat_count.counter);
        print_expr(printer, stmt->as.repeat_count.count, depth + 1);
        print_body(printer, &stmt->as.repeat_count.body, depth + 1);
        break;
    case STMT_BREAK:
        print_line(printer, depth, "Break", "");
        break;
    case STMT_SKIP:
        print_line(printer, depth, "Skip", "");
        break;
    }
}

static void print_block_items(Printer *printer, const Block *block, int depth)
{
    for (int i = 0; i < block->count; i++) print_stmt(printer, block->items[i], depth);
}

/* ---------- Program ---------- */

static void print_program(Printer *printer, const Program *program)
{
    print_line(printer, 0, "Program", "");
    print_block_items(printer, &program->statements, 1);
}

void ast_print(const Program *program, FILE *out)
{
    Printer printer = { .out = out };
    print_program(&printer, program);
}

void ast_print_typed(const Program *program, FILE *out)
{
    Printer printer = { .out = out, .show_types = true };

    /* Walk the tree twice: the types can only line up once the longest line is known. */
    printer.measuring = true;
    print_program(&printer, program);
    printer.measuring = false;
    print_program(&printer, program);
}
