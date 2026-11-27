/*
 * Semantic analysis: scopes, types, initialisation, loop rules.
 * Contract: semantic/semantic.h. Rules: language.md.
 * Put the symbol table in semantic/scope.c + scope.h.
 *
 * TODO(semantic): replace this stub.
 */
#include "semantic/semantic.h"
#include "utils/errors.h"

bool semantic_check(Program *program)
{
    (void)program;
    error_general("semantic analysis is not implemented yet");
    return false;
}
