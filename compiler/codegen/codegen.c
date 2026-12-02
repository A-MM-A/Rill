/*
 * C code generation: checked AST -> C source.
 * Contract: codegen/codegen.h. Rill-to-C mapping: compiler/instructions.md.
 * Runtime helpers available to generated code: runtime/rill_runtime.h.
 *
 * Students read the output (programs/builds/NAME.c), often while still
 * learning C, so the goal is C that looks hand-written by a beginner:
 *
 *   - plain C types (long long, double, char *, bool) and the Rill names;
 *   - `show` becomes a single printf, e.g. printf("Age: %lld\n", age);
 *   - runtime helpers (all named rill_...) only where plain C would behave
 *     differently from Rill: reading input, `/` and `%` by zero, printing
 *     decimals, and joining text outside `show`.
 *
 * Parentheses are written where a person would write them: where C's
 * precedence needs them, as in (a + b) * c, but not in a + b + c. A few more
 * are kept for clarity (and to avoid C compiler warnings): around && inside
 * ||, around a comparison inside a comparison, and around the operand of a
 * unary operator unless it is a plain name or number.
 */
#include "codegen/codegen.h"
#include "utils/memory.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* State shared by all the generator functions. */
typedef struct {
    FILE *out;
    int depth;          /* current indentation level (4 spaces each) */
    int loop_count;     /* fixed-count loops that needed a helper; numbers rill_count_N */
    bool wide_literals; /* write number literals as 5LL (see gen_number_literal) */
} Generator;

/*
 * C precedence levels, as in the usual C table: a lower level binds tighter.
 * gen_expr(gen, expr, limit) puts parentheses around `expr` if its level is
 * above `limit`. NO_PARENS is the limit where nothing can bind to the value.
 */
enum {
    LEVEL_SIMPLE = 1,       /* names, literals, function calls */
    LEVEL_UNARY = 2,        /* -x  !x */
    LEVEL_MULTIPLY = 3,     /* * */
    LEVEL_ADD = 4,          /* + - */
    LEVEL_COMPARE = 6,      /* < > <= >= */
    LEVEL_EQUAL = 7,        /* == != */
    LEVEL_AND = 11,         /* && */
    LEVEL_OR = 12,          /* || */
    NO_PARENS = 100
};

static void gen_block(Generator *gen, const Block *block);
static void gen_expr(Generator *gen, const Expr *expr, int limit);

/* ---------- Small output helpers ---------- */

static void indent(Generator *gen)
{
    for (int i = 0; i < gen->depth; i++) fputs("    ", gen->out);
}

/* The C type that holds a Rill type. */
static const char *c_type(RillType type)
{
    switch (type) {
    case TYPE_NUMBER:  return "long long";
    case TYPE_DECIMAL: return "double";
    case TYPE_TEXT:    return "char *";
    case TYPE_FLAG:    return "bool";
    case TYPE_UNKNOWN: break;
    }
    return "long long";   /* unreachable after semantic analysis */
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
    return "0";
}

/* ---------- Variable names ---------- */

/*
 * Names a Rill variable cannot keep in C: C keywords, plus names that the
 * generated main() uses or that the included headers define as macros.
 */
static const char *const c_reserved_names[] = {
    "auto", "break", "case", "char", "const", "continue", "default", "do",
    "double", "else", "enum", "extern", "float", "for", "goto", "if", "inline",
    "int", "long", "register", "restrict", "return", "short", "signed",
    "sizeof", "static", "struct", "switch", "typedef", "union", "unsigned",
    "void", "volatile", "while",
    "main", "printf", "strcmp", "bool", "true", "false", "NULL", "EOF",
    "errno", "stdin", "stdout", "stderr", "FILE", "size_t", "BUFSIZ",
    "FILENAME_MAX", "FOPEN_MAX", "L_tmpnam", "TMP_MAX", "SEEK_SET", "SEEK_CUR",
    "SEEK_END", "EXIT_SUCCESS", "EXIT_FAILURE", "RAND_MAX", "MB_CUR_MAX",
    "getc", "putc", "getchar", "putchar", "assert", "offsetof",
};

/*
 * True if a Rill name must be renamed in C. Besides the list above:
 * - names starting with `_` are partly reserved for the C library;
 * - names like EDOM or E2 are reserved for errno.h macros;
 * - names starting with `rill_` belong to the runtime and the generator.
 */
static bool needs_rename(const char *name)
{
    if (name[0] == '_') return true;
    if (name[0] == 'E' && (name[1] >= 'A' && name[1] <= 'Z')) return true;
    if (name[0] == 'E' && (name[1] >= '0' && name[1] <= '9')) return true;
    if (strncmp(name, "rill_", 5) == 0) return true;
    for (size_t i = 0; i < sizeof c_reserved_names / sizeof c_reserved_names[0]; i++) {
        if (strcmp(name, c_reserved_names[i]) == 0) return true;
    }
    return false;
}

/*
 * Rill variable `age` stays `age` in C. A name C cannot use becomes
 * `rill_var_NAME`. Every renamed name starts with `rill_` and no kept name
 * does, so two different Rill names never end up with the same C name.
 */
static void gen_variable_name(Generator *gen, const char *name)
{
    if (needs_rename(name)) fputs("rill_var_", gen->out);
    fputs(name, gen->out);
}

/* ---------- Literals ---------- */

/*
 * A number literal. C reads a small literal like 5 as an `int`, which is
 * fine almost everywhere because C widens it to long long when it meets a
 * long long. Two places need the LL suffix, and set wide_literals:
 * arithmetic with only literals (2000000000 * 3 would overflow an int), and
 * a printf %lld argument, which C does not widen.
 */
static void gen_number_literal(Generator *gen, long long value)
{
    if (value == LLONG_MIN) {   /* C has no literal for the smallest long long */
        fputs("(-9223372036854775807LL - 1)", gen->out);
        return;
    }
    fprintf(gen->out, gen->wide_literals ? "%lldLL" : "%lld", value);
}

/*
 * A decimal as a C double literal: the shortest form that gives back exactly
 * the same double (28.35, not 28.350000000000001), and ".0" so that C reads
 * a whole value like 10 as a double. The lexer rejects decimals too large
 * for a double, so infinity should never get here; if it ever does, C has no
 * literal for it, so we write an expression that produces it.
 */
static void gen_decimal_literal(Generator *gen, double value)
{
    if (isinf(value)) {
        fputs("(1.0 / 0.0)", gen->out);
        return;
    }
    char buffer[64];
    for (int digits = 15; digits <= 17; digits++) {
        snprintf(buffer, sizeof buffer, "%.*g", digits, value);
        if (strtod(buffer, NULL) == value) break;
    }
    fputs(buffer, gen->out);
    if (!strpbrk(buffer, ".e")) fputs(".0", gen->out);
}

/*
 * Text as a C string literal.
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

static bool contains_variable(const Expr *expr)
{
    switch (expr->kind) {
    case EXPR_VARIABLE: return true;
    case EXPR_UNARY:    return contains_variable(expr->as.unary.operand);
    case EXPR_BINARY:   return contains_variable(expr->as.binary.left) ||
                               contains_variable(expr->as.binary.right);
    default:            return false;
    }
}

/* The precedence level of the C code gen_expr writes for an expression. */
static int expr_level(const Expr *expr)
{
    if (expr->kind == EXPR_UNARY) return LEVEL_UNARY;
    if (expr->kind == EXPR_NUMBER && expr->as.number < 0) return LEVEL_UNARY;   /* -5 */
    if (expr->kind != EXPR_BINARY) return LEVEL_SIMPLE;

    switch (expr->as.binary.op) {
    case OP_DIVIDE:
    case OP_REMAINDER:      return LEVEL_SIMPLE;   /* rill_divide(...), rill_remainder(...) */
    case OP_ADD:            return expr->type == TYPE_TEXT ? LEVEL_SIMPLE : LEVEL_ADD;
    case OP_SUBTRACT:       return LEVEL_ADD;
    case OP_MULTIPLY:       return LEVEL_MULTIPLY;
    case OP_LESS:
    case OP_GREATER:
    case OP_LESS_EQUAL:
    case OP_GREATER_EQUAL:  return LEVEL_COMPARE;
    case OP_EQUAL:
    case OP_NOT_EQUAL:      return LEVEL_EQUAL;    /* also strcmp(a, b) == 0 */
    case OP_AND:            return LEVEL_AND;
    case OP_OR:             return LEVEL_OR;
    default:                return LEVEL_SIMPLE;
    }
}

/* Write an expression with wide_literals switched on (see gen_number_literal). */
static void gen_expr_wide(Generator *gen, const Expr *expr, int limit)
{
    bool saved = gen->wide_literals;
    gen->wide_literals = true;
    gen_expr(gen, expr, limit);
    gen->wide_literals = saved;
}

/* A flag as the text "true" or "false": (age > 18) ? "true" : "false" */
static void gen_flag_as_text(Generator *gen, const Expr *expr)
{
    gen_expr(gen, expr, LEVEL_SIMPLE);
    fputs(" ? \"true\" : \"false\"", gen->out);
}

/* Write an expression converted to text: used when joining text outside `show`. */
static void gen_as_text(Generator *gen, const Expr *expr)
{
    switch (expr->type) {
    case TYPE_NUMBER:  fputs("rill_number_to_text(", gen->out); break;
    case TYPE_DECIMAL: fputs("rill_decimal_to_text(", gen->out); break;
    case TYPE_FLAG:    fputc('(', gen->out); gen_flag_as_text(gen, expr); fputc(')', gen->out); return;
    case TYPE_TEXT:
    case TYPE_UNKNOWN: gen_expr(gen, expr, NO_PARENS); return;   /* already text */
    }
    gen_expr(gen, expr, NO_PARENS);
    fputc(')', gen->out);
}

/* `/` always produces a decimal and must report division by zero at runtime. */
static void gen_divide(Generator *gen, const Expr *expr)
{
    fputs("rill_divide(", gen->out);
    gen_expr(gen, expr->as.binary.left, NO_PARENS);
    fputs(", ", gen->out);
    gen_expr(gen, expr->as.binary.right, NO_PARENS);
    fprintf(gen->out, ", %d)", expr->loc.line);
}

/* `%` must report a zero right side at runtime. */
static void gen_remainder(Generator *gen, const Expr *expr)
{
    fputs("rill_remainder(", gen->out);
    gen_expr(gen, expr->as.binary.left, NO_PARENS);
    fputs(", ", gen->out);
    gen_expr(gen, expr->as.binary.right, NO_PARENS);
    fprintf(gen->out, ", %d)", expr->loc.line);
}

/* `+` with a text side joins the two sides as text (outside `show`). */
static void gen_concat(Generator *gen, const Expr *expr)
{
    fputs("rill_concat(", gen->out);
    gen_as_text(gen, expr->as.binary.left);
    fputs(", ", gen->out);
    gen_as_text(gen, expr->as.binary.right);
    fputc(')', gen->out);
}

/* Text equality compares the characters with strcmp, not the pointers. */
static void gen_text_equality(Generator *gen, const Expr *expr)
{
    fputs("strcmp(", gen->out);
    gen_expr(gen, expr->as.binary.left, NO_PARENS);
    fputs(", ", gen->out);
    gen_expr(gen, expr->as.binary.right, NO_PARENS);
    fputs(expr->as.binary.op == OP_EQUAL ? ") == 0" : ") != 0", gen->out);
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

/*
 * The limit for an operand of a binary operator at `level`. The left side
 * may be at the same level (a - b - c is (a - b) - c); the right side must
 * bind tighter (a - (b - c) needs its parentheses). The extra clarity rules
 * from the top of the file lower the limit further.
 */
static int operand_limit(int level, const Expr *operand, bool right_side)
{
    int operand_level = expr_level(operand);
    bool is_logic = level == LEVEL_AND || level == LEVEL_OR;
    bool is_compare = level == LEVEL_COMPARE || level == LEVEL_EQUAL;
    bool operand_logic = operand_level == LEVEL_AND || operand_level == LEVEL_OR;
    bool operand_compare = operand_level == LEVEL_COMPARE || operand_level == LEVEL_EQUAL;

    if (is_logic && operand_logic && operand_level != level) return LEVEL_SIMPLE;
    if (is_compare && operand_compare) return LEVEL_SIMPLE;
    return right_side ? level - 1 : level;
}

static void gen_plain_binary(Generator *gen, const Expr *expr)
{
    /* Numbers mixed with decimals need no cast: C converts the number. */
    int level = expr_level(expr);
    gen_expr(gen, expr->as.binary.left, operand_limit(level, expr->as.binary.left, false));
    fprintf(gen->out, " %s ", c_operator(expr->as.binary.op));
    gen_expr(gen, expr->as.binary.right, operand_limit(level, expr->as.binary.right, true));
}

static void gen_binary(Generator *gen, const Expr *expr)
{
    Operator op = expr->as.binary.op;

    if (op == OP_DIVIDE) {
        gen_divide(gen, expr);
    } else if (op == OP_REMAINDER) {
        gen_remainder(gen, expr);
    } else if (op == OP_ADD && expr->type == TYPE_TEXT) {
        gen_concat(gen, expr);
    } else if ((op == OP_EQUAL || op == OP_NOT_EQUAL) && expr->as.binary.left->type == TYPE_TEXT) {
        gen_text_equality(gen, expr);
    } else if (expr->type == TYPE_NUMBER && !contains_variable(expr) && !gen->wide_literals) {
        /* Only literals: C would compute this with int, which can overflow. */
        gen->wide_literals = true;
        gen_plain_binary(gen, expr);
        gen->wide_literals = false;
    } else {
        gen_plain_binary(gen, expr);
    }
}

/* -x or !x. The operand gets parentheses unless it is a plain name or a
 * non-negative literal: this also keeps - -3 from becoming --3 in C. */
static void gen_unary(Generator *gen, const Expr *expr)
{
    fputs(c_operator(expr->as.unary.op), gen->out);
    gen_expr(gen, expr->as.unary.operand, LEVEL_SIMPLE);
}

static void gen_expr(Generator *gen, const Expr *expr, int limit)
{
    bool parens = expr_level(expr) > limit;
    if (parens) fputc('(', gen->out);
    switch (expr->kind) {
    case EXPR_NUMBER:   gen_number_literal(gen, expr->as.number); break;
    case EXPR_DECIMAL:  gen_decimal_literal(gen, expr->as.decimal); break;
    case EXPR_TEXT:     gen_text_literal(gen, expr->as.text); break;
    case EXPR_FLAG:     fputs(expr->as.flag ? "true" : "false", gen->out); break;
    case EXPR_VARIABLE: gen_variable_name(gen, expr->as.variable); break;
    case EXPR_UNARY:    gen_unary(gen, expr); break;
    case EXPR_BINARY:   gen_binary(gen, expr); break;
    }
    if (parens) fputc(')', gen->out);
}

/* ---------- show: one printf ---------- */

/*
 * `show ("Age: " + age + "!")` becomes  printf("Age: %lld!\n", age);
 *
 * The value of a show is split into the pieces that a chain of text `+`
 * joins. Pieces whose text is known now (literals) go straight into the
 * format string; every other piece becomes a %lld or %s with an argument.
 */

/* A growing string: the printf format being built. */
typedef struct {
    char *text;
    size_t length;
    size_t capacity;
} Format;

static void format_add(Format *format, const char *text)
{
    size_t extra = strlen(text);
    if (format->length + extra + 1 > format->capacity) {
        format->capacity = (format->length + extra + 1) * 2;
        format->text = xrealloc(format->text, format->capacity);
    }
    memcpy(format->text + format->length, text, extra + 1);
    format->length += extra;
}

/* Literal text in a format string: every `%` must be written `%%`. */
static void format_add_literal(Format *format, const char *text)
{
    for (const char *p = text; *p != '\0'; p++) {
        char piece[2] = { *p, '\0' };
        format_add(format, *p == '%' ? "%%" : piece);
    }
}

/* The pieces of a show value, left to right. */
typedef struct {
    const Expr **items;
    int count;
    int capacity;
} Pieces;

static void collect_pieces(const Expr *expr, Pieces *pieces)
{
    bool is_text_join = expr->kind == EXPR_BINARY && expr->as.binary.op == OP_ADD &&
                        expr->type == TYPE_TEXT;
    if (is_text_join) {
        collect_pieces(expr->as.binary.left, pieces);
        collect_pieces(expr->as.binary.right, pieces);
        return;
    }
    if (pieces->count == pieces->capacity) {
        pieces->capacity = pieces->capacity ? pieces->capacity * 2 : 8;
        pieces->items = xrealloc(pieces->items, (size_t)pieces->capacity * sizeof *pieces->items);
    }
    pieces->items[pieces->count++] = expr;
}

/*
 * If a piece is a literal, add the text Rill shows for it to the format and
 * return true. Decimals use the same rule as rill_decimal_to_text.
 */
static bool add_known_text(Format *format, const Expr *piece)
{
    char buffer[64];
    switch (piece->kind) {
    case EXPR_TEXT:
        format_add_literal(format, piece->as.text);
        return true;
    case EXPR_NUMBER:
        snprintf(buffer, sizeof buffer, "%lld", piece->as.number);
        format_add(format, buffer);
        return true;
    case EXPR_DECIMAL:
        if (isinf(piece->as.decimal)) return false;
        snprintf(buffer, sizeof buffer, "%.15g", piece->as.decimal);
        if (strspn(buffer, "-0123456789") == strlen(buffer)) strcat(buffer, ".0");
        format_add(format, buffer);
        return true;
    case EXPR_FLAG:
        format_add(format, piece->as.flag ? "true" : "false");
        return true;
    case EXPR_UNARY: {
        /* -5 or -2.5: the text of the literal with a minus in front. */
        const Expr *operand = piece->as.unary.operand;
        bool literal = operand->kind == EXPR_NUMBER || operand->kind == EXPR_DECIMAL;
        if (piece->as.unary.op != OP_NEGATE || !literal) return false;
        if (operand->kind == EXPR_NUMBER && operand->as.number < 0) return false;
        if (operand->kind == EXPR_DECIMAL && operand->as.decimal <= 0) return false;
        format_add(format, "-");
        return add_known_text(format, operand);
    }
    default:
        return false;
    }
}

/* The printf argument for a piece that is only known when the program runs. */
static void gen_printf_argument(Generator *gen, const Expr *piece)
{
    switch (piece->type) {
    case TYPE_NUMBER:
        gen_expr_wide(gen, piece, NO_PARENS);   /* %lld needs a long long, not an int */
        break;
    case TYPE_DECIMAL:
        fputs("rill_decimal_to_text(", gen->out);
        gen_expr(gen, piece, NO_PARENS);
        fputc(')', gen->out);
        break;
    case TYPE_FLAG:
        gen_flag_as_text(gen, piece);
        break;
    case TYPE_TEXT:
    case TYPE_UNKNOWN:
        gen_expr(gen, piece, NO_PARENS);
        break;
    }
}

static void gen_show(Generator *gen, const Stmt *stmt)
{
    Pieces pieces = {0};
    collect_pieces(stmt->as.show.value, &pieces);

    Format format = {0};
    format_add(&format, "");
    bool *known = xcalloc((size_t)pieces.count, sizeof *known);
    for (int i = 0; i < pieces.count; i++) {
        known[i] = add_known_text(&format, pieces.items[i]);
        if (!known[i]) format_add(&format, pieces.items[i]->type == TYPE_NUMBER ? "%lld" : "%s");
    }
    format_add(&format, "\n");

    indent(gen);
    fputs("printf(", gen->out);
    gen_text_literal(gen, format.text);
    for (int i = 0; i < pieces.count; i++) {
        if (known[i]) continue;
        fputs(", ", gen->out);
        gen_printf_argument(gen, pieces.items[i]);
    }
    fputs(");\n", gen->out);

    free(known);
    free(format.text);
    free(pieces.items);
}

/* ---------- Other statements ---------- */

static void gen_make(Generator *gen, const Stmt *stmt)
{
    indent(gen);
    const char *type = c_type(stmt->as.make.type);
    /* "char *" already ends with the space before the name. */
    fprintf(gen->out, type[strlen(type) - 1] == '*' ? "%s" : "%s ", type);
    gen_variable_name(gen, stmt->as.make.name);
    fputs(" = ", gen->out);
    if (stmt->as.make.value) {
        gen_expr(gen, stmt->as.make.value, NO_PARENS);   /* a number into a decimal: C converts it */
    } else {
        fputs(default_value(stmt->as.make.type), gen->out);
    }
    fputs(";\n", gen->out);
}

static void gen_set(Generator *gen, const Stmt *stmt)
{
    indent(gen);
    gen_variable_name(gen, stmt->as.set.name);
    fputs(" = ", gen->out);
    gen_expr(gen, stmt->as.set.value, NO_PARENS);
    fputs(";\n", gen->out);
}

/* `read` uses a runtime helper: it checks the input and reports the line on an error. */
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
        gen_expr(gen, branch->condition, NO_PARENS);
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
    gen_expr(gen, stmt->as.repeat_while.condition, NO_PARENS);
    fputs(") ", gen->out);
    gen_braced_body(gen, &stmt->as.repeat_while.body);
    fputc('\n', gen->out);
}

/*
 * repeat (n as i) { ... }:
 *
 * With a count that is a plain number, such as 5:
 *
 *     for (long long i = 1; i <= 5; i++) { ... }
 *
 * Otherwise the count is worked out (and checked for being negative) once,
 * before the first turn, as Rill requires, even if the loop body changes
 * the variables it was made from:
 *
 *     long long rill_count_1 = rill_repeat_count(n, LINE);
 *     for (long long i = 1; i <= rill_count_1; i++) { ... }
 *
 * Each such loop gets its own numbered count variable. Using `for` means
 * `skip` (C `continue`) still runs i++.
 */
static void gen_repeat_count(Generator *gen, const Stmt *stmt)
{
    const Expr *count = stmt->as.repeat_count.count;
    const char *counter = stmt->as.repeat_count.counter;
    bool plain_count = count->kind == EXPR_NUMBER && count->as.number >= 0;
    int number = 0;

    if (!plain_count) {
        number = ++gen->loop_count;
        indent(gen);
        fprintf(gen->out, "long long rill_count_%d = rill_repeat_count(", number);
        gen_expr(gen, count, NO_PARENS);
        fprintf(gen->out, ", %d);\n", stmt->loc.line);
    }

    indent(gen);
    fputs("for (long long ", gen->out);
    gen_variable_name(gen, counter);
    fputs(" = 1; ", gen->out);
    gen_variable_name(gen, counter);
    if (plain_count) {
        fprintf(gen->out, " <= %lld; ", count->as.number);
    } else {
        fprintf(gen->out, " <= rill_count_%d; ", number);
    }
    gen_variable_name(gen, counter);
    fputs("++) ", gen->out);
    gen_braced_body(gen, &stmt->as.repeat_count.body);
    fputc('\n', gen->out);
}

static void gen_simple_line(Generator *gen, const char *line)
{
    indent(gen);
    fprintf(gen->out, "%s\n", line);
}

static void gen_stmt(Generator *gen, const Stmt *stmt)
{
    switch (stmt->kind) {
    case STMT_MAKE:         gen_make(gen, stmt); break;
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
    for (int i = 0; i < block->count; i++) gen_stmt(gen, block->items[i]);
}

/* ---------- Program ---------- */

bool codegen_program(const Program *program, FILE *out)
{
    Generator gen = { .out = out, .depth = 0, .loop_count = 0, .wide_literals = false };

    fputs("/* Generated by the Rill compiler. Do not edit: change the .rill file instead. */\n", out);
    fputs("#include \"rill_runtime.h\"  /* also includes stdio.h, stdbool.h and string.h */\n", out);
    fputs("\n", out);
    fputs("int main(void)\n", out);
    fputs("{\n", out);
    gen.depth = 1;
    gen_block(&gen, &program->statements);
    fputs("    return 0;\n", out);
    fputs("}\n", out);

    return !ferror(out);
}
