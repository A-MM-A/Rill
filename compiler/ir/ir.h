#ifndef RILL_IR_H
#define RILL_IR_H

#include <stdbool.h>
#include <stdio.h>

#include "ast/ast.h"

/*
 * Intermediate code: three-address code (TAC), as in the course notes.
 *
 * Each instruction does at most one operation, for example
 *     t1 = b * c
 *     t2 = a + t1
 *     answer = t2
 * Temporaries are named t1, t2, ... and jump targets L1, L2, ...
 *
 * This is used by `rill compile --show-all` to show the intermediate code
 * and code optimisation stages. The C code generator still works from the
 * checked AST, so nothing here changes what a program does.
 *
 * Ownership: variable names and text values point into the AST, so the
 * Program must stay alive until ir_free() has been called.
 */

typedef enum {
    OPERAND_NONE,
    OPERAND_TEMP,       /* t3 */
    OPERAND_VARIABLE,   /* age */
    OPERAND_NUMBER,     /* 42 */
    OPERAND_DECIMAL,    /* 3.14 */
    OPERAND_TEXT,       /* "hello" */
    OPERAND_FLAG,       /* true */
} OperandKind;

typedef struct {
    OperandKind kind;
    int temp;           /* OPERAND_TEMP: the 3 in t3 */
    const char *name;   /* OPERAND_VARIABLE: variable name; OPERAND_TEXT: the text */
    long long number;
    double decimal;
    bool flag;
} Operand;

typedef enum {
    IR_COPY,        /* result = arg1 */
    IR_BINARY,      /* result = arg1 op arg2 */
    IR_UNARY,       /* result = op arg1 */
    IR_TO_DECIMAL,  /* result = int_to_float arg1   (a number used as a decimal) */
    IR_LABEL,       /* L1: */
    IR_GOTO,        /* goto L1 */
    IR_IF_FALSE,    /* ifFalse arg1 goto L1 */
    IR_IF_TRUE,     /* if arg1 goto L1 */
    IR_PRINT,       /* print arg1 */
    IR_READ,        /* read result */
} IrKind;

typedef struct {
    IrKind kind;
    Operator op;        /* IR_BINARY and IR_UNARY */
    RillType type;      /* type of the result, used by the optimiser */
    Operand result;
    Operand arg1;
    Operand arg2;
    int label;          /* IR_LABEL, IR_GOTO, IR_IF_FALSE, IR_IF_TRUE */
} IrInstr;

typedef struct {
    IrInstr *items;
    int count;
    int capacity;
    int temp_count;     /* temporaries created: t1 .. t<temp_count> */
    int label_count;    /* labels created: L1 .. L<label_count> */
} IrProgram;

/* Translate a program that passed semantic_check() into three-address code. */
void ir_generate(const Program *program, IrProgram *out);

/* The optimisation techniques, from the notes (week 8). */
typedef enum {
    OPT_CONSTANT_FOLDING,       /* t1 = 2 * 3          -> t1 = 6 */
    OPT_CONSTANT_PROPAGATION,   /* t1 = 6; x = t1      -> x = 6 */
    OPT_ALGEBRAIC,              /* x + 0, x * 1        -> x */
    OPT_STRENGTH_REDUCTION,     /* x * 2               -> x + x */
    OPT_COPY_REMOVAL,           /* t1 = a + b; x = t1  -> x = a + b */
    OPT_JUMP,                   /* ifFalse true goto L1, or a goto to the next line: removed */
    OPT_UNUSED_LABEL,           /* a label that no jump goes to */
    OPT_UNREACHABLE,            /* code after a goto that nothing jumps to */
    OPT_TECHNIQUE_COUNT
} IrTechnique;

/* "constant folding", "strength reduction", ... */
const char *ir_technique_name(IrTechnique technique);

/* One change the optimiser made, in words, for showing to people. */
typedef struct {
    IrTechnique technique;
    char *before;   /* the instruction(s) before the change; several are separated by '\n' */
    char *after;    /* the instruction after the change, or "(removed)" */
    char *why;      /* why the change is allowed, in plain words */
} IrChange;

typedef struct {
    IrChange *items;
    int count;
    int capacity;
} IrChangeLog;

/*
 * Peephole optimisations from the notes. Never changes what the program does.
 * Every change made is added to `log`, in the order it was made.
 */
void ir_optimize(IrProgram *ir, IrChangeLog *log);

/* How many changes in `log` used `technique`. */
int ir_change_count(const IrChangeLog *log, IrTechnique technique);

void ir_change_log_free(IrChangeLog *log);

/* Write one instruction as three-address code, e.g. "t1 = a + b" or "L2:". */
void ir_format_instr(const IrInstr *instr, char *buffer, size_t size);

/* Number the instructions and print them as three-address code. */
void ir_print(const IrProgram *ir, FILE *out);

/* Print the same instructions as a quadruple table: op, arg1, arg2, result. */
void ir_print_quadruples(const IrProgram *ir, FILE *out);

void ir_free(IrProgram *ir);

#endif
