#ifndef RILL_SEMANTIC_H
#define RILL_SEMANTIC_H

#include <stdbool.h>

#include "ast/ast.h"

/*
 * Check a parsed program against the rules in language.md: declarations,
 * scopes, types, initialisation, read-only loop counters, and break/skip
 * placement.
 *
 * Fills in Expr.type, Stmt.as.set.var_type and Stmt.as.read.var_type.
 * Reports every error it finds with error_at(ERROR_SEMANTIC, ...) and
 * returns true only if there were none.
 */
bool semantic_check(Program *program);

#endif
