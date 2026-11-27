/*
 * Semantic analysis: scopes, types, initialisation, loop rules.
 * Contract: semantic/semantic.h. Rules: language.md.
 *
 * The checker walks the tree once, from top to bottom, the same way the
 * program runs. While walking it keeps:
 *   - a stack of scopes with every visible variable (semantic/scope.h),
 *     including whether each variable definitely has a value yet;
 *   - how many loops it is inside, for break and skip.
 *
 * Every error is reported, not just the first. An expression whose type
 * could not be worked out gets TYPE_UNKNOWN, and nothing complains about an
 * unknown operand, so one mistake produces one message.
 */
#include "semantic/semantic.h"

#include <stdbool.h>

#include "semantic/scope.h"
#include "utils/errors.h"

typedef struct {
    ScopeStack scopes;
    int loop_depth;     /* number of loops around the current statement */
} Checker;

static void check_block(Checker *checker, const Block *block);
static RillType check_expr(Checker *checker, Expr *expr);

/* ---------- Small helpers ---------- */

static bool is_numeric(RillType type)
{
    return type == TYPE_NUMBER || type == TYPE_DECIMAL;
}

/* "a number", "a decimal", "text", "a flag": for messages like "this is a number". */
static const char *describe_type(RillType type)
{
    switch (type) {
    case TYPE_NUMBER:  return "a number";
    case TYPE_DECIMAL: return "a decimal";
    case TYPE_TEXT:    return "text";
    case TYPE_FLAG:    return "a flag";
    case TYPE_UNKNOWN: break;
    }
    return "unknown";
}

/*
 * Look up a name. If it was never declared, report that once and declare a
 * placeholder of unknown type in the current scope, so later uses of the
 * same name in this block do not repeat the message.
 * Returns NULL if the name was undeclared (or is a placeholder).
 */
static Symbol *find_variable(Checker *checker, const char *name, SourceLoc loc)
{
    Symbol *symbol = scope_lookup(&checker->scopes, name);
    if (symbol) {
        return symbol->placeholder ? NULL : symbol;
    }
    error_at(ERROR_SEMANTIC, loc, "'%s' has not been declared", name);
    Symbol *placeholder = scope_declare(&checker->scopes, name, TYPE_UNKNOWN, loc.line);
    placeholder->placeholder = true;
    placeholder->initialized = true;
    return NULL;
}

/*
 * A new variable may not use a name that is still visible, not even one
 * from an enclosing block (no shadowing, language.md 3.4). Placeholders for
 * undeclared names do not count: declaring the name later is fine.
 */
static bool name_is_free(Checker *checker, const char *name, SourceLoc loc)
{
    Symbol *existing = scope_lookup(&checker->scopes, name);
    if (existing && !existing->placeholder) {
        error_at(ERROR_SEMANTIC, loc, "'%s' is already declared on line %d",
                 name, existing->line);
        return false;
    }
    return true;
}

/*
 * Can a value of type `value` be stored in variable `name` of type `target`?
 * Same type is fine, and a number may go into a decimal (language.md 2.1).
 */
static void check_assignable(RillType target, const char *name, const Expr *value)
{
    RillType source = value->type;
    if (target == TYPE_UNKNOWN || source == TYPE_UNKNOWN) return;
    if (source == target) return;
    if (target == TYPE_DECIMAL && source == TYPE_NUMBER) return;

    if (target == TYPE_NUMBER && source == TYPE_DECIMAL) {
        error_at(ERROR_SEMANTIC, value->loc,
                 "cannot store a decimal in the number '%s': the fractional part would be lost",
                 name);
    } else {
        error_at(ERROR_SEMANTIC, value->loc, "cannot store %s in the %s '%s'",
                 describe_type(source), type_name(target), name);
    }
}

/* Conditions of `when` and `repeat (when ...)` must be flags (language.md 8.1). */
static void check_condition(Checker *checker, Expr *condition)
{
    RillType type = check_expr(checker, condition);
    if (type != TYPE_UNKNOWN && type != TYPE_FLAG) {
        error_at(ERROR_SEMANTIC, condition->loc,
                 "condition must be a flag (true or false), but this is %s",
                 describe_type(type));
    }
}

/* ---------- Expressions ---------- */

static RillType check_variable(Checker *checker, Expr *expr)
{
    Symbol *symbol = find_variable(checker, expr->as.variable, expr->loc);
    if (!symbol) return TYPE_UNKNOWN;

    if (!symbol->initialized) {
        error_at(ERROR_SEMANTIC, expr->loc, "'%s' is used before it has a value",
                 symbol->name);
        /* Pretend it has a value now, so the same mistake is reported once. */
        symbol->initialized = true;
    }
    return symbol->type;
}

static RillType check_unary(Checker *checker, Expr *expr)
{
    RillType operand = check_expr(checker, expr->as.unary.operand);
    if (operand == TYPE_UNKNOWN) return TYPE_UNKNOWN;

    if (expr->as.unary.op == OP_NOT) {
        if (operand == TYPE_FLAG) return TYPE_FLAG;
        error_at(ERROR_SEMANTIC, expr->loc,
                 "'not' needs a flag (true or false), but this is %s", describe_type(operand));
        return TYPE_UNKNOWN;
    }

    /* OP_NEGATE */
    if (is_numeric(operand)) return operand;
    error_at(ERROR_SEMANTIC, expr->loc,
             "'-' needs a number or a decimal, but this is %s", describe_type(operand));
    return TYPE_UNKNOWN;
}

/* number op number -> number; anything with a decimal -> decimal. */
static RillType arithmetic_result(RillType left, RillType right)
{
    return (left == TYPE_NUMBER && right == TYPE_NUMBER) ? TYPE_NUMBER : TYPE_DECIMAL;
}

static void report_operands(const Expr *expr, RillType left, RillType right, const char *hint)
{
    error_at(ERROR_SEMANTIC, expr->loc, "'%s' cannot be used with %s and %s%s",
             operator_symbol(expr->as.binary.op), type_name(left), type_name(right), hint);
}

/*
 * Work out the type of `left op right` (language.md 6), or report why the
 * operands do not fit the operator. Both sides are already known.
 */
static RillType binary_result(const Expr *expr, RillType left, RillType right)
{
    bool both_numeric = is_numeric(left) && is_numeric(right);

    switch (expr->as.binary.op) {
    case OP_ADD:
        /* If either side is text, + joins text (language.md 6.5). */
        if (left == TYPE_TEXT || right == TYPE_TEXT) return TYPE_TEXT;
        if (both_numeric) return arithmetic_result(left, right);
        report_operands(expr, left, right, ": '+' adds numbers or joins text");
        return TYPE_UNKNOWN;

    case OP_SUBTRACT:
    case OP_MULTIPLY:
        if (both_numeric) return arithmetic_result(left, right);
        report_operands(expr, left, right, ": both sides must be numbers");
        return TYPE_UNKNOWN;

    case OP_DIVIDE:
        /* Division always gives a decimal, even for two numbers. */
        if (both_numeric) return TYPE_DECIMAL;
        report_operands(expr, left, right, ": both sides must be numbers");
        return TYPE_UNKNOWN;

    case OP_REMAINDER:
        if (left == TYPE_NUMBER && right == TYPE_NUMBER) return TYPE_NUMBER;
        report_operands(expr, left, right, ": '%' only works with two whole numbers");
        return TYPE_UNKNOWN;

    case OP_EQUAL:
    case OP_NOT_EQUAL:
        if (both_numeric || left == right) return TYPE_FLAG;
        error_at(ERROR_SEMANTIC, expr->loc, "cannot compare %s with %s using '%s'",
                 type_name(left), type_name(right), operator_symbol(expr->as.binary.op));
        return TYPE_UNKNOWN;

    case OP_LESS:
    case OP_GREATER:
    case OP_LESS_EQUAL:
    case OP_GREATER_EQUAL:
        if (both_numeric) return TYPE_FLAG;
        report_operands(expr, left, right, ": only numbers can be compared this way");
        return TYPE_UNKNOWN;

    case OP_AND:
    case OP_OR:
        if (left == TYPE_FLAG && right == TYPE_FLAG) return TYPE_FLAG;
        report_operands(expr, left, right, ": both sides must be flags (true or false)");
        return TYPE_UNKNOWN;

    case OP_NEGATE:
    case OP_NOT:
        break;  /* unary operators never appear in a binary node */
    }
    return TYPE_UNKNOWN;
}

static RillType check_binary(Checker *checker, Expr *expr)
{
    /* Check both sides first, so errors inside each side are all reported. */
    RillType left = check_expr(checker, expr->as.binary.left);
    RillType right = check_expr(checker, expr->as.binary.right);
    if (left == TYPE_UNKNOWN || right == TYPE_UNKNOWN) return TYPE_UNKNOWN;
    return binary_result(expr, left, right);
}

/* Check an expression, store its type in expr->type, and return it. */
static RillType check_expr(Checker *checker, Expr *expr)
{
    RillType type = TYPE_UNKNOWN;
    switch (expr->kind) {
    case EXPR_NUMBER:   type = TYPE_NUMBER; break;
    case EXPR_DECIMAL:  type = TYPE_DECIMAL; break;
    case EXPR_TEXT:     type = TYPE_TEXT; break;
    case EXPR_FLAG:     type = TYPE_FLAG; break;
    case EXPR_VARIABLE: type = check_variable(checker, expr); break;
    case EXPR_UNARY:    type = check_unary(checker, expr); break;
    case EXPR_BINARY:   type = check_binary(checker, expr); break;
    }
    expr->type = type;
    return type;
}

/* ---------- Statements ---------- */

static void check_make(Checker *checker, Stmt *stmt)
{
    /* Check the value before declaring, so `make number x = x:` is an error. */
    if (stmt->as.make.value) {
        check_expr(checker, stmt->as.make.value);
        check_assignable(stmt->as.make.type, stmt->as.make.name, stmt->as.make.value);
    }
    if (!name_is_free(checker, stmt->as.make.name, stmt->loc)) return;

    Symbol *symbol = scope_declare(&checker->scopes, stmt->as.make.name,
                                   stmt->as.make.type, stmt->loc.line);
    symbol->initialized = stmt->as.make.value != NULL;
}

static void check_set(Checker *checker, Stmt *stmt)
{
    /* The value is read before the variable changes, so check it first. */
    check_expr(checker, stmt->as.set.value);

    Symbol *symbol = find_variable(checker, stmt->as.set.name, stmt->loc);
    if (!symbol) {
        stmt->as.set.var_type = TYPE_UNKNOWN;
        return;
    }
    stmt->as.set.var_type = symbol->type;

    if (symbol->read_only) {
        error_at(ERROR_SEMANTIC, stmt->loc,
                 "cannot change '%s': a loop counter is read-only", symbol->name);
        return;
    }
    check_assignable(symbol->type, symbol->name, stmt->as.set.value);
    symbol->initialized = true;
}

static void check_read(Checker *checker, Stmt *stmt)
{
    Symbol *symbol = find_variable(checker, stmt->as.read.name, stmt->loc);
    if (!symbol) {
        stmt->as.read.var_type = TYPE_UNKNOWN;
        return;
    }
    stmt->as.read.var_type = symbol->type;

    if (symbol->read_only) {
        error_at(ERROR_SEMANTIC, stmt->loc,
                 "cannot read into '%s': a loop counter is read-only", symbol->name);
        return;
    }
    symbol->initialized = true;
}

/* A block gets its own scope: its variables disappear when it ends. */
static void check_scoped_block(Checker *checker, const Block *block)
{
    scope_open(&checker->scopes);
    check_block(checker, block);
    scope_close(&checker->scopes);
}

/*
 * After checking one branch of a `when`, combine its end state into `after`:
 * the first branch's state is taken as it is, later ones are intersected,
 * so `after` ends up holding what every branch has given a value.
 */
static void record_branch_end(Checker *checker, InitState *after, bool first_branch)
{
    InitState branch_end = init_state_save(&checker->scopes);
    if (first_branch) {
        *after = branch_end;
        return;
    }
    init_state_intersect(after, &branch_end);
    init_state_free(&branch_end);
}

/*
 * when / otherwise when / otherwise.
 *
 * Initialisation (language.md 3.5): each branch starts from the state before
 * the `when`. Afterwards a variable has a value only if it had one before, or
 * if there is an `otherwise` and every branch gave it one.
 */
static void check_when(Checker *checker, Stmt *stmt)
{
    InitState before = init_state_save(&checker->scopes);
    InitState after = {NULL, 0};    /* what every branch so far agrees on */

    for (int i = 0; i < stmt->as.when.branch_count; i++) {
        WhenBranch *branch = &stmt->as.when.branches[i];
        init_state_restore(&checker->scopes, &before);
        check_condition(checker, branch->condition);
        check_scoped_block(checker, &branch->body);
        record_branch_end(checker, &after, i == 0);
    }

    if (stmt->as.when.has_otherwise) {
        init_state_restore(&checker->scopes, &before);
        check_scoped_block(checker, &stmt->as.when.otherwise_body);
        record_branch_end(checker, &after, false);
        init_state_restore(&checker->scopes, &after);
    } else {
        /* No otherwise: every branch might be skipped. */
        init_state_restore(&checker->scopes, &before);
    }

    init_state_free(&before);
    init_state_free(&after);
}

/*
 * repeat (when condition) { body }:
 * Inside the body, statements are followed in order. After the loop, the
 * state from before the loop comes back, because the body might run zero
 * times (language.md 3.5).
 */
static void check_repeat_while(Checker *checker, Stmt *stmt)
{
    check_condition(checker, stmt->as.repeat_while.condition);

    InitState before = init_state_save(&checker->scopes);
    checker->loop_depth++;
    check_scoped_block(checker, &stmt->as.repeat_while.body);
    checker->loop_depth--;
    init_state_restore(&checker->scopes, &before);
    init_state_free(&before);
}

/*
 * repeat (count as counter) { body }:
 * The count must be a number. The counter is a read-only number that always
 * has a value and lives in the loop's own scope, together with the body.
 */
static void check_repeat_count(Checker *checker, Stmt *stmt)
{
    Expr *count = stmt->as.repeat_count.count;
    RillType count_type = check_expr(checker, count);
    if (count_type != TYPE_UNKNOWN && count_type != TYPE_NUMBER) {
        error_at(ERROR_SEMANTIC, count->loc,
                 "the repeat count must be a number, but this is %s", describe_type(count_type));
    }

    InitState before = init_state_save(&checker->scopes);
    scope_open(&checker->scopes);

    const char *counter = stmt->as.repeat_count.counter;
    if (name_is_free(checker, counter, stmt->loc)) {
        Symbol *symbol = scope_declare(&checker->scopes, counter, TYPE_NUMBER, stmt->loc.line);
        symbol->initialized = true;
        symbol->read_only = true;
    }

    checker->loop_depth++;
    check_block(checker, &stmt->as.repeat_count.body);
    checker->loop_depth--;

    scope_close(&checker->scopes);
    init_state_restore(&checker->scopes, &before);
    init_state_free(&before);
}

/* break and skip only make sense inside a loop (language.md 9.3). */
static void check_loop_control(Checker *checker, const Stmt *stmt)
{
    if (checker->loop_depth > 0) return;
    const char *word = stmt->kind == STMT_BREAK ? "break" : "skip";
    error_at(ERROR_SEMANTIC, stmt->loc, "%s can only be used inside a loop", word);
}

static void check_stmt(Checker *checker, Stmt *stmt)
{
    switch (stmt->kind) {
    case STMT_MAKE:         check_make(checker, stmt); break;
    case STMT_SET:          check_set(checker, stmt); break;
    case STMT_SHOW:         check_expr(checker, stmt->as.show.value); break;
    case STMT_READ:         check_read(checker, stmt); break;
    case STMT_WHEN:         check_when(checker, stmt); break;
    case STMT_REPEAT_WHILE: check_repeat_while(checker, stmt); break;
    case STMT_REPEAT_COUNT: check_repeat_count(checker, stmt); break;
    case STMT_BREAK:
    case STMT_SKIP:         check_loop_control(checker, stmt); break;
    }
}

static void check_block(Checker *checker, const Block *block)
{
    for (int i = 0; i < block->count; i++) {
        check_stmt(checker, block->items[i]);
    }
}

bool semantic_check(Program *program)
{
    int errors_before = errors_count();

    Checker checker;
    scope_stack_init(&checker.scopes);
    checker.loop_depth = 0;

    check_scoped_block(&checker, &program->statements);

    scope_stack_free(&checker.scopes);
    return errors_count() == errors_before;
}
