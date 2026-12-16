#ifndef RILL_AST_H
#define RILL_AST_H

#include <stdbool.h>
#include <stdio.h>

#include "utils/errors.h"

/*
 * The Abstract Syntax Tree.
 *
 * The parser builds it, semantic analysis checks it and fills in the fields
 * marked "set by semantic analysis", and code generation reads it.
 *
 * Ownership: every node owns its children and its strings (heap copies).
 * Nothing in the tree points into the source text or the token list, so
 * those can be freed as soon as parsing finishes.
 */

typedef enum {
    TYPE_UNKNOWN,   /* not checked yet, or the expression had an error */
    TYPE_NUMBER,
    TYPE_DECIMAL,
    TYPE_TEXT,
    TYPE_FLAG,
} RillType;

/* "number", "decimal", "text", "flag" ("unknown" for TYPE_UNKNOWN) */
const char *type_name(RillType type);

/* ---------- Expressions ---------- */

typedef enum {
    EXPR_NUMBER,    /* 42 */
    EXPR_DECIMAL,   /* 3.14 */
    EXPR_TEXT,      /* "Hello" */
    EXPR_FLAG,      /* true / false */
    EXPR_VARIABLE,  /* age */
    EXPR_UNARY,     /* -value, not value */
    EXPR_BINARY,    /* left op right */
} ExprKind;

typedef enum {
    OP_ADD, OP_SUBTRACT, OP_MULTIPLY, OP_DIVIDE, OP_REMAINDER,
    OP_EQUAL, OP_NOT_EQUAL, OP_LESS, OP_GREATER, OP_LESS_EQUAL, OP_GREATER_EQUAL,
    OP_AND, OP_OR,
    OP_NEGATE,      /* unary minus */
    OP_NOT,         /* unary not */
} Operator;

/* "+", "-", "==", "and", "not", ... */
const char *operator_symbol(Operator op);

typedef struct Expr Expr;
struct Expr {
    ExprKind kind;
    SourceLoc loc;
    RillType type;          /* set by semantic analysis */
    union {
        long long number;
        double decimal;
        char *text;         /* escapes already decoded */
        bool flag;
        char *variable;     /* variable name */
        struct { Operator op; Expr *operand; } unary;
        struct { Operator op; Expr *left; Expr *right; } binary;
    } as;
};

Expr *expr_number(SourceLoc loc, long long value);
Expr *expr_decimal(SourceLoc loc, double value);
Expr *expr_text(SourceLoc loc, const char *value);      /* copies value */
Expr *expr_flag(SourceLoc loc, bool value);
Expr *expr_variable(SourceLoc loc, const char *name);   /* copies name */
Expr *expr_unary(SourceLoc loc, Operator op, Expr *operand);
Expr *expr_binary(SourceLoc loc, Operator op, Expr *left, Expr *right);
void expr_free(Expr *expr);

/* ---------- Statements ---------- */

typedef struct Stmt Stmt;

/* A list of statements between { and }, or the whole program. */
typedef struct {
    Stmt **items;
    int count;
    int capacity;
} Block;

void block_push(Block *block, Stmt *stmt);
void block_free(Block *block);   /* frees the statements, keeps the Block itself */

/* One `when (condition) { body }` or `otherwise when (condition) { body }` part. */
typedef struct {
    Expr *condition;
    Block body;
} WhenBranch;

typedef enum {
    STMT_MAKE,          /* make number age = 20: */
    STMT_SET,           /* set age = 21: */
    STMT_SHOW,          /* show (age): */
    STMT_READ,          /* read age: */
    STMT_WHEN,          /* when (...) { } otherwise when (...) { } otherwise { }: */
    STMT_REPEAT_WHILE,  /* repeat (when count < 5) { }: */
    STMT_REPEAT_COUNT,  /* repeat (5 as turns) { }: */
    STMT_BREAK,         /* break: */
    STMT_SKIP,          /* skip: */
} StmtKind;

struct Stmt {
    StmtKind kind;
    SourceLoc loc;      /* position of the statement's first keyword */
    union {
        struct { RillType type; char *name; Expr *value; /* NULL if no initial value */ } make;
        struct { char *name; Expr *value; RillType var_type; /* set by semantic analysis */ } set;
        struct { Expr *value; } show;
        struct { char *name; RillType var_type; /* set by semantic analysis */ } read;
        struct {
            WhenBranch *branches;   /* the `when` branch, then each `otherwise when` */
            int branch_count;
            bool has_otherwise;
            Block otherwise_body;   /* used only when has_otherwise */
        } when;
        struct { Expr *condition; Block body; } repeat_while;
        struct { Expr *count; char *counter; Block body; } repeat_count;
    } as;
};

/* A zero-initialised statement; the caller fills in `as`. */
Stmt *stmt_new(StmtKind kind, SourceLoc loc);
void when_add_branch(Stmt *when, Expr *condition, Block body);
void stmt_free(Stmt *stmt);

/* ---------- Program ---------- */

typedef struct {
    Block statements;
} Program;

Program *program_new(void);
void program_free(Program *program);

/* Print the tree for `rill ast` (format in compiler/instructions.md). */
void ast_print(const Program *program, FILE *out);

/*
 * The same tree with the type of every expression beside it, for `--show-3`.
 * Call it only after semantic_check succeeded: that is what fills in the types.
 */
void ast_print_typed(const Program *program, FILE *out);

#endif
