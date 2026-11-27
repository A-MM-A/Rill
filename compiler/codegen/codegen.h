#ifndef RILL_CODEGEN_H
#define RILL_CODEGEN_H

#include <stdbool.h>
#include <stdio.h>

#include "ast/ast.h"

/*
 * Write a complete C program equivalent to `program` to `out`.
 * The program must already have passed semantic_check().
 * The generated C includes "rill_runtime.h" (compiler/runtime/).
 * Returns false only if the C file could not be written.
 */
bool codegen_program(const Program *program, FILE *out);

#endif
