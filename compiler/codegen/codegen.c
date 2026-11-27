/*
 * C code generation: checked AST -> C source.
 * Contract: codegen/codegen.h. Rill-to-C mapping: compiler/instructions.md.
 * Runtime helpers available to generated code: runtime/rill_runtime.h.
 *
 * The generator walks the tree once and prints C as it goes. Students read
 * the output (programs/builds/NAME.c), so it is indented with 4 spaces and
 * has one statement per line.
 *
 * Parentheses: every operator expression is wrapped in parentheses when it is
 * the operand of another C operator, so the C precedence rules never matter.
 * The outermost parentheses are left out where nothing can bind to them
 * (a whole statement value, a condition, a function argument), which avoids
 * noise like `if ((v_age >= 18LL))`.
 */
#include "codegen/codegen.h"

#include <math.h>
#include <string.h>

/* State shared by all the generator functions. */
typedef struct {
    FILE *out;
    int depth;          /* current indentation level (4 spaces each) */
    int loop_count;     /* fixed-count loops so far; numbers rill_count_N */
} Generator;

static void gen_block(Generator *gen, const Block *block);

/* ---------- Small output helpers ---------- */

static void indent(Generator *gen)
{
    for (int i = 0; i < gen->depth; i++) fputs("    ", gen->out);
}

/* The C type that holds a Rill type. */
static const char *c_type(RillType type)
{
    switch (type) {
    case TYPE_NUMBER:  return "rill_number";
    case TYPE_DECIMAL: return "rill_decimal";
    case TYPE_TEXT:    return "rill_text";
    case TYPE_FLAG:    return "rill_flag";
    case TYPE_UNKNOWN: break;
    }
    return "rill_number";   /* unreachable after semantic analysis */
}

/* The value a `make` without an initial value starts with. */
static const char *default_value(RillType type)
{
    switch (type) {
    case TYPE_DECIMAL: return "0.0";
    case TYPE_TEXT:    return "\"\"";
    case TYPE_FLAG:    return "false";
    case TYPE_NUMBER:
    case TYPE_UNKNOWN: break;
    }
    return "0LL";
}

/* Rill variable `age` becomes C variable `v_age`, so it can never clash with C names. */
static void gen_variable_name(Generator *gen, const char *name)
{
    fprintf(gen->out, "v_%s", name);
}

/* ---------- Literals ---------- */

/*
 * A decimal as a C double literal. %.17g keeps every bit of the value, and
 * ".0" makes sure C reads a whole value like 10 as a double, not an integer.
 * The lexer rejects decimals too large for a double, so infinity should
 * never get here; if it ever does, C has no literal for it, so we write a
 * constant expression that produces it instead of the invalid word "inf".
 */
static void gen_decimal_literal(Generator *gen, double value)
{
    if (isinf(value)) {
        fputs("(1.0 / 0.0)", gen->out);
        return;
    }
    char buffer[64];
    snprintf(buffer, sizeof buffer, "%.17g", value);
    fputs(buffer, gen->out);
    if (!strpbrk(buffer, ".e")) fputs(".0", gen->out);
}

/*
 * A text value as a C string literal.
 * - `"` and `\` need a backslash; newline and tab get their usual escapes.
 * - Other control characters are written in octal with exactly 3 digits, so
 *   a digit that follows can never be read as part of the escape.
 * - A `?` after a `?` is written as `\?`, because C11 would otherwise turn
 *   sequences like `??(` into other characters (trigraphs).
 */
static void gen_text_literal(Generator *gen, const char *text)
{
    fputc('"', gen->out);
    for (const char *p = text; *p != '\0'; p++) {
        unsigned char c = (unsigned char)*p;
        if (c == '"')                     fputs("\\\"", gen->out);
        else if (c == '\\')               fputs("\\\\", gen->out);
        else if (c == '\n')               fputs("\\n", gen->out);
        else if (c == '\t')               fputs("\\t", gen->out);
        else if (c < 0x20 || c == 0x7f)   fprintf(gen->out, "\\%03o", c);
        else if (c == '?' && p > text && p[-1] == '?') fputs("\\?", gen->out);
        else                              fputc(c, gen->out);
    }
    fputc('"', gen->out);
}

/* ---------- Expressions ---------- */

/*
 * Write an expression. `wrap` says whether an operator expression must be
 * put in parentheses (true when it is the operand of another C operator).
 */
static void gen_expr(Generator *gen, const Expr *expr, bool wrap);

/* Write an expression converted to text: used by show and by text `+`. */
static void gen_as_text(Generator *gen, const Expr *expr)
{
    const char *convert = NULL;
    switch (expr->type) {
    case TYPE_NUMBER:  convert = "rill_number_to_text"; break;
    case TYPE_DECIMAL: convert = "rill_decimal_to_text"; break;
    case TYPE_FLAG:    convert = "rill_flag_to_text"; break;
    case TYPE_TEXT:
    case TYPE_UNKNOWN: break;
    }
    if (convert == NULL) {          /* already text */
        gen_expr(gen, expr, false);
        return;
    }
    fprintf(gen->out, "%s(", convert);
    gen_expr(gen, expr, false);
    fputc(')', gen->out);
}

/* `/` always produces a decimal and must report division by zero at runtime. */
static void gen_divide(Generator *gen, const Expr *expr)
{
    fputs("rill_divide((rill_decimal)(", gen->out);
    gen_expr(gen, expr->as.binary.left, false);
    fputs("), (rill_decimal)(", gen->out);
    gen_expr(gen, expr->as.binary.right, false);
    fprintf(gen->out, "), %d)", expr->loc.line);
}

/* `%` must report a zero right side at runtime. */
static void gen_remainder(Generator *gen, const Expr *expr)
{
    fputs("rill_remainder(", gen->out);
    gen_expr(gen, expr->as.binary.left, false);
    fputs(", ", gen->out);
    gen_expr(gen, expr->as.binary.right, false);
    fprintf(gen->out, ", %d)", expr->loc.line);
}

/* `+` with a text side joins the two sides as text. */
static void gen_concat(Generator *gen, const Expr *expr)
{
    fputs("rill_concat(", gen->out);
    gen_as_text(gen, expr->as.binary.left);
    fputs(", ", gen->out);
    gen_as_text(gen, expr->as.binary.right);
    fputc(')', gen->out);
}

/* Text equality compares the characters, not the pointers. */
static void gen_text_equality(Generator *gen, const Expr *expr, bool wrap)
{
    bool negate = expr->as.binary.op == OP_NOT_EQUAL;
    if (negate) fputs(wrap ? "(!" : "!", gen->out);
    fputs("rill_text_equal(", gen->out);
    gen_expr(gen, expr->as.binary.left, false);
    fputs(", ", gen->out);
    gen_expr(gen, expr->as.binary.right, false);
    fputc(')', gen->out);
    if (negate && wrap) fputc(')', gen->out);
}

/* The C spelling of an operator that maps directly onto a C operator. */
static const char *c_operator(Operator op)
{
    switch (op) {
    case OP_AND: return "&&";   /* C's && and || skip the right side, as Rill requires */
    case OP_OR:  return "||";
    case OP_NOT: return "!";
    default:     return operator_symbol(op);  /* + - * == != < > <= >= and unary - */
    }
}

static void gen_binary(Generator *gen, const Expr *expr, bool wrap)
{
    Operator op = expr->as.binary.op;
    RillType left_type = expr->as.binary.left->type;

    if (op == OP_DIVIDE) {
        gen_divide(gen, expr);
    } else if (op == OP_REMAINDER) {
        gen_remainder(gen, expr);
    } else if (op == OP_ADD && expr->type == TYPE_TEXT) {
        gen_concat(gen, expr);
    } else if ((op == OP_EQUAL || op == OP_NOT_EQUAL) && left_type == TYPE_TEXT) {
        gen_text_equality(gen, expr, wrap);
    } else {
        /* Numbers mixed with decimals need no cast: C converts the number. */
        if (wrap) fputc('(', gen->out);
        gen_expr(gen, expr->as.binary.left, true);
        fprintf(gen->out, " %s ", c_operator(op));
        gen_expr(gen, expr->as.binary.right, true);
        if (wrap) fputc(')', gen->out);
    }
}

static void gen_unary(Generator *gen, const Expr *expr, bool wrap)
{
    if (wrap) fputc('(', gen->out);
    fputs(c_operator(expr->as.unary.op), gen->out);
    gen_expr(gen, expr->as.unary.operand, true);
    if (wrap) fputc(')', gen->out);
}

static void gen_expr(Generator *gen, const Expr *expr, bool wrap)
{
    switch (expr->kind) {
    case EXPR_NUMBER:   fprintf(gen->out, "%lldLL", expr->as.number); break;
    case EXPR_DECIMAL:  gen_decimal_literal(gen, expr->as.decimal); break;
    case EXPR_TEXT:     gen_text_literal(gen, expr->as.text); break;
    case EXPR_FLAG:     fputs(expr->as.flag ? "true" : "false", gen->out); break;
    case EXPR_VARIABLE: gen_variable_name(gen, expr->as.variable); break;
    case EXPR_UNARY:    gen_unary(gen, expr, wrap); break;
    case EXPR_BINARY:   gen_binary(gen, expr, wrap); break;
    }
}

/* ---------- Finding variables that are never read ---------- */

/*
 * Rill allows a variable that is never read, but C compilers warn about one
 * ("unused variable"). To keep the generated C free of warnings, `make`
 * checks whether the rest of its block reads the variable. Because Rill has
 * no shadowing, every use of the name in the rest of the block is this
 * variable.
 */
static bool block_reads_from(const Block *block, int start, const char *name);

static bool expr_reads(const Expr *expr, const char *name)
{
    if (expr == NULL) return false;
    switch (expr->kind) {
    case EXPR_VARIABLE: return strcmp(expr->as.variable, name) == 0;
    case EXPR_UNARY:    return expr_reads(expr->as.unary.operand, name);
    case EXPR_BINARY:   return expr_reads(expr->as.binary.left, name) ||
                               expr_reads(expr->as.binary.right, name);
    default:            return false;
    }
}

static bool stmt_reads(const Stmt *stmt, const char *name)
{
    switch (stmt->kind) {
    case STMT_MAKE: return expr_reads(stmt->as.make.value, name);
    case STMT_SET:  return expr_reads(stmt->as.set.value, name);
    case STMT_SHOW: return expr_reads(stmt->as.show.value, name);
    case STMT_WHEN:
        for (int i = 0; i < stmt->as.when.branch_count; i++) {
            const WhenBranch *branch = &stmt->as.when.branches[i];
            if (expr_reads(branch->condition, name) || block_reads_from(&branch->body, 0, name)) return true;
        }
        return stmt->as.when.has_otherwise && block_reads_from(&stmt->as.when.otherwise_body, 0, name);
    case STMT_REPEAT_WHILE:
        return expr_reads(stmt->as.repeat_while.condition, name) ||
               block_reads_from(&stmt->as.repeat_while.body, 0, name);
    case STMT_REPEAT_COUNT:
        return expr_reads(stmt->as.repeat_count.count, name) ||
               block_reads_from(&stmt->as.repeat_count.body, 0, name);
    case STMT_READ:     /* read stores into a variable; it does not read its value */
    case STMT_BREAK:
    case STMT_SKIP:
        return false;
    }
    return false;
}

static bool block_reads_from(const Block *block, int start, const char *name)
{
    for (int i = start; i < block->count; i++) {
        if (stmt_reads(block->items[i], name)) return true;
    }
    return false;
}

/* ---------- Statements ---------- */

/* `make` needs to know the rest of its block, so it gets the block and its index. */
static void gen_make(Generator *gen, const Block *block, int index)
{
    const Stmt *stmt = block->items[index];
    indent(gen);
    fprintf(gen->out, "%s ", c_type(stmt->as.make.type));
    gen_variable_name(gen, stmt->as.make.name);
    fputs(" = ", gen->out);
    if (stmt->as.make.value) {
        gen_expr(gen, stmt->as.make.value, false);   /* a number into a decimal: C converts it */
    } else {
        fputs(default_value(stmt->as.make.type), gen->out);
    }
    fputs(";\n", gen->out);

    if (!block_reads_from(block, index + 1, stmt->as.make.name)) {
        indent(gen);
        fputs("(void)", gen->out);
        gen_variable_name(gen, stmt->as.make.name);
        fputs(";  /* never read: this avoids an \"unused variable\" warning */\n", gen->out);
    }
}

static void gen_set(Generator *gen, const Stmt *stmt)
{
    indent(gen);
    gen_variable_name(gen, stmt->as.set.name);
    fputs(" = ", gen->out);
    gen_expr(gen, stmt->as.set.value, false);
    fputs(";\n", gen->out);
}

static void gen_show(Generator *gen, const Stmt *stmt)
{
    indent(gen);
    fputs("rill_show(", gen->out);
    gen_as_text(gen, stmt->as.show.value);
    fputs(");\n", gen->out);
}

static void gen_read(Generator *gen, const Stmt *stmt)
{
    const char *reader = "rill_read_number";
    switch (stmt->as.read.var_type) {
    case TYPE_DECIMAL: reader = "rill_read_decimal"; break;
    case TYPE_TEXT:    reader = "rill_read_text"; break;
    case TYPE_FLAG:    reader = "rill_read_flag"; break;
    case TYPE_NUMBER:
    case TYPE_UNKNOWN: break;
    }
    indent(gen);
    gen_variable_name(gen, stmt->as.read.name);
    fprintf(gen->out, " = %s(%d);\n", reader, stmt->loc.line);
}

/* Write `{`, the block's statements one level deeper, then the indented `}` (no newline). */
static void gen_braced_body(Generator *gen, const Block *body)
{
    fputs("{\n", gen->out);
    gen->depth++;
    gen_block(gen, body);
    gen->depth--;
    indent(gen);
    fputc('}', gen->out);
}

/* when / otherwise when / otherwise  ->  if / else if / else */
static void gen_when(Generator *gen, const Stmt *stmt)
{
    indent(gen);
    for (int i = 0; i < stmt->as.when.branch_count; i++) {
        const WhenBranch *branch = &stmt->as.when.branches[i];
        fputs(i == 0 ? "if (" : " else if (", gen->out);
        gen_expr(gen, branch->condition, false);
        fputs(") ", gen->out);
        gen_braced_body(gen, &branch->body);
    }
    if (stmt->as.when.has_otherwise) {
        fputs(" else ", gen->out);
        gen_braced_body(gen, &stmt->as.when.otherwise_body);
    }
    fputc('\n', gen->out);
}

static void gen_repeat_while(Generator *gen, const Stmt *stmt)
{
    indent(gen);
    fputs("while (", gen->out);
    gen_expr(gen, stmt->as.repeat_while.condition, false);
    fputs(") ", gen->out);
    gen_braced_body(gen, &stmt->as.repeat_while.body);
    fputc('\n', gen->out);
}

/*
 * repeat (n as i) { ... }:
 *
 *     {
 *         rill_number rill_count_1 = rill_repeat_count(N, LINE);
 *         for (rill_number v_i = 1; v_i <= rill_count_1; v_i++) {
 *             ...
 *         }
 *     }
 *
 * The count is evaluated (and checked for being negative) once, before the
 * first iteration. Using `for` means `skip` (C `continue`) still runs v_i++.
 * Each loop gets its own numbered count variable, and the outer braces keep
 * it local, so nested loops never mix up their counts.
 */
static void gen_repeat_count(Generator *gen, const Stmt *stmt)
{
    int number = ++gen->loop_count;
    const char *counter = stmt->as.repeat_count.counter;

    indent(gen);
    fputs("{\n", gen->out);
    gen->depth++;

    indent(gen);
    fprintf(gen->out, "rill_number rill_count_%d = rill_repeat_count(", number);
    gen_expr(gen, stmt->as.repeat_count.count, false);
    fprintf(gen->out, ", %d);\n", stmt->loc.line);

    indent(gen);
    fputs("for (rill_number ", gen->out);
    gen_variable_name(gen, counter);
    fputs(" = 1; ", gen->out);
    gen_variable_name(gen, counter);
    fprintf(gen->out, " <= rill_count_%d; ", number);
    gen_variable_name(gen, counter);
    fputs("++) ", gen->out);
    gen_braced_body(gen, &stmt->as.repeat_count.body);
    fputc('\n', gen->out);

    gen->depth--;
    indent(gen);
    fputs("}\n", gen->out);
}

static void gen_simple_line(Generator *gen, const char *line)
{
    indent(gen);
    fprintf(gen->out, "%s\n", line);
}

static void gen_stmt(Generator *gen, const Block *block, int index)
{
    const Stmt *stmt = block->items[index];
    switch (stmt->kind) {
    case STMT_MAKE:         gen_make(gen, block, index); break;
    case STMT_SET:          gen_set(gen, stmt); break;
    case STMT_SHOW:         gen_show(gen, stmt); break;
    case STMT_READ:         gen_read(gen, stmt); break;
    case STMT_WHEN:         gen_when(gen, stmt); break;
    case STMT_REPEAT_WHILE: gen_repeat_while(gen, stmt); break;
    case STMT_REPEAT_COUNT: gen_repeat_count(gen, stmt); break;
    case STMT_BREAK:        gen_simple_line(gen, "break;"); break;
    case STMT_SKIP:         gen_simple_line(gen, "continue;"); break;
    }
}

static void gen_block(Generator *gen, const Block *block)
{
    for (int i = 0; i < block->count; i++) gen_stmt(gen, block, i);
}

/* ---------- Program ---------- */

bool codegen_program(const Program *program, FILE *out)
{
    Generator gen = { .out = out, .depth = 0, .loop_count = 0 };

    fputs("/* Generated by the Rill compiler. Do not edit: change the .rill file instead. */\n", out);
    fputs("#include \"rill_runtime.h\"\n", out);
    fputs("\n", out);
    fputs("int main(void)\n", out);
    fputs("{\n", out);
    gen.depth = 1;
    gen_block(&gen, &program->statements);
    fputs("    return 0;\n", out);
    fputs("}\n", out);

    return !ferror(out);
}
