/*
 * AST constructors and destructors.
 * Contract: ast/ast.h.
 *
 * Every node owns its children and its strings, so freeing a node frees the
 * whole subtree below it. The free functions accept NULL and partly built
 * nodes, which lets the parser clean up after a syntax error without
 * tracking exactly how far it got.
 */
#include "ast/ast.h"
#include "utils/memory.h"

#include <stdlib.h>

/* ---------- Names ---------- */

const char *type_name(RillType type)
{
    switch (type) {
    case TYPE_NUMBER:  return "number";
    case TYPE_DECIMAL: return "decimal";
    case TYPE_TEXT:    return "text";
    case TYPE_FLAG:    return "flag";
    case TYPE_UNKNOWN: break;
    }
    return "unknown";
}

const char *operator_symbol(Operator op)
{
    switch (op) {
    case OP_ADD:           return "+";
    case OP_SUBTRACT:      return "-";
    case OP_MULTIPLY:      return "*";
    case OP_DIVIDE:        return "/";
    case OP_REMAINDER:     return "%";
    case OP_EQUAL:         return "==";
    case OP_NOT_EQUAL:     return "!=";
    case OP_LESS:          return "<";
    case OP_GREATER:       return ">";
    case OP_LESS_EQUAL:    return "<=";
    case OP_GREATER_EQUAL: return ">=";
    case OP_AND:           return "and";
    case OP_OR:            return "or";
    case OP_NEGATE:        return "-";
    case OP_NOT:           return "not";
    }
    return "?";
}

/* ---------- Expressions ---------- */

/* Every constructor starts here: the type is filled in later by semantic analysis. */
static Expr *expr_new(ExprKind kind, SourceLoc loc)
{
    Expr *expr = xcalloc(1, sizeof *expr);
    expr->kind = kind;
    expr->loc = loc;
    expr->type = TYPE_UNKNOWN;
    return expr;
}

Expr *expr_number(SourceLoc loc, long long value)
{
    Expr *expr = expr_new(EXPR_NUMBER, loc);
    expr->as.number = value;
    return expr;
}

Expr *expr_decimal(SourceLoc loc, double value)
{
    Expr *expr = expr_new(EXPR_DECIMAL, loc);
    expr->as.decimal = value;
    return expr;
}

Expr *expr_text(SourceLoc loc, const char *value)
{
    Expr *expr = expr_new(EXPR_TEXT, loc);
    expr->as.text = xstrdup(value);   /* a copy, so the tree never points into the tokens */
    return expr;
}

Expr *expr_flag(SourceLoc loc, bool value)
{
    Expr *expr = expr_new(EXPR_FLAG, loc);
    expr->as.flag = value;
    return expr;
}

Expr *expr_variable(SourceLoc loc, const char *name)
{
    Expr *expr = expr_new(EXPR_VARIABLE, loc);
    expr->as.variable = xstrdup(name);
    return expr;
}

Expr *expr_unary(SourceLoc loc, Operator op, Expr *operand)
{
    Expr *expr = expr_new(EXPR_UNARY, loc);
    expr->as.unary.op = op;
    expr->as.unary.operand = operand;
    return expr;
}

Expr *expr_binary(SourceLoc loc, Operator op, Expr *left, Expr *right)
{
    Expr *expr = expr_new(EXPR_BINARY, loc);
    expr->as.binary.op = op;
    expr->as.binary.left = left;
    expr->as.binary.right = right;
    return expr;
}

void expr_free(Expr *expr)
{
    if (!expr) return;

    switch (expr->kind) {
    case EXPR_TEXT:
        free(expr->as.text);
        break;
    case EXPR_VARIABLE:
        free(expr->as.variable);
        break;
    case EXPR_UNARY:
        expr_free(expr->as.unary.operand);
        break;
    case EXPR_BINARY:
        expr_free(expr->as.binary.left);
        expr_free(expr->as.binary.right);
        break;
    case EXPR_NUMBER:
    case EXPR_DECIMAL:
    case EXPR_FLAG:
        break;   /* nothing on the heap */
    }
    free(expr);
}

/* ---------- Blocks ---------- */

void block_push(Block *block, Stmt *stmt)
{
    /* Grow by doubling so that adding many statements stays cheap. */
    if (block->count == block->capacity) {
        block->capacity = block->capacity == 0 ? 8 : block->capacity * 2;
        block->items = xrealloc(block->items, (size_t)block->capacity * sizeof *block->items);
    }
    block->items[block->count++] = stmt;
}

void block_free(Block *block)
{
    for (int i = 0; i < block->count; i++) stmt_free(block->items[i]);
    free(block->items);
    block->items = NULL;
    block->count = 0;
    block->capacity = 0;
}

/* ---------- Statements ---------- */

Stmt *stmt_new(StmtKind kind, SourceLoc loc)
{
    Stmt *stmt = xcalloc(1, sizeof *stmt);
    stmt->kind = kind;
    stmt->loc = loc;
    return stmt;
}

void when_add_branch(Stmt *when, Expr *condition, Block body)
{
    /* Branches are few, so growing the array one at a time is fine. */
    int count = when->as.when.branch_count;
    when->as.when.branches = xrealloc(when->as.when.branches,
                                      (size_t)(count + 1) * sizeof *when->as.when.branches);
    when->as.when.branches[count].condition = condition;
    when->as.when.branches[count].body = body;
    when->as.when.branch_count = count + 1;
}

static void when_free(Stmt *stmt)
{
    for (int i = 0; i < stmt->as.when.branch_count; i++) {
        expr_free(stmt->as.when.branches[i].condition);
        block_free(&stmt->as.when.branches[i].body);
    }
    free(stmt->as.when.branches);
    /* otherwise_body is empty unless has_otherwise, so freeing it is always safe. */
    block_free(&stmt->as.when.otherwise_body);
}

void stmt_free(Stmt *stmt)
{
    if (!stmt) return;

    switch (stmt->kind) {
    case STMT_MAKE:
        free(stmt->as.make.name);
        expr_free(stmt->as.make.value);
        break;
    case STMT_SET:
        free(stmt->as.set.name);
        expr_free(stmt->as.set.value);
        break;
    case STMT_SHOW:
        expr_free(stmt->as.show.value);
        break;
    case STMT_READ:
        free(stmt->as.read.name);
        break;
    case STMT_WHEN:
        when_free(stmt);
        break;
    case STMT_REPEAT_WHILE:
        expr_free(stmt->as.repeat_while.condition);
        block_free(&stmt->as.repeat_while.body);
        break;
    case STMT_REPEAT_COUNT:
        expr_free(stmt->as.repeat_count.count);
        free(stmt->as.repeat_count.counter);
        block_free(&stmt->as.repeat_count.body);
        break;
    case STMT_BREAK:
    case STMT_SKIP:
        break;   /* nothing on the heap */
    }
    free(stmt);
}

/* ---------- Program ---------- */

Program *program_new(void)
{
    return xcalloc(1, sizeof(Program));
}

void program_free(Program *program)
{
    if (!program) return;
    block_free(&program->statements);
    free(program);
}
