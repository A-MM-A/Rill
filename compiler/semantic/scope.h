#ifndef RILL_SCOPE_H
#define RILL_SCOPE_H

#include <stdbool.h>

#include "ast/ast.h"

/*
 * The symbol table used by semantic analysis: a stack of scopes.
 *
 * Every variable that is currently visible is one Symbol on a single stack.
 * Opening a scope remembers how tall the stack was; closing it removes every
 * symbol declared since then. Because Rill forbids shadowing, a name appears
 * at most once among the visible symbols (placeholders aside, see below), so
 * a lookup simply searches the whole stack.
 */

typedef struct {
    char *name;
    RillType type;
    int line;           /* line of the declaration, for "already declared on line N" */
    bool initialized;   /* does it definitely have a value at this point? */
    bool read_only;     /* loop counters cannot be changed */
    bool placeholder;   /* stands in for an undeclared name that was already reported */
} Symbol;

typedef struct {
    Symbol **symbols;   /* every visible symbol, oldest first */
    int symbol_count;
    int symbol_capacity;
    int *scope_starts;  /* for each open scope: symbol_count when it was opened */
    int scope_count;
    int scope_capacity;
} ScopeStack;

void scope_stack_init(ScopeStack *stack);
void scope_stack_free(ScopeStack *stack);   /* also closes any scopes still open */

void scope_open(ScopeStack *stack);
void scope_close(ScopeStack *stack);        /* forgets the variables of the innermost scope */

/* The visible symbol with this name, or NULL. The newest one wins. */
Symbol *scope_lookup(const ScopeStack *stack, const char *name);

/* Add a symbol to the innermost scope. It starts uninitialised and writable. */
Symbol *scope_declare(ScopeStack *stack, const char *name, RillType type, int line);

/*
 * A snapshot of which visible variables have a value. Used for the
 * initialisation rule (language.md 3.5) at `when` and `repeat` statements.
 */
typedef struct {
    bool *initialized;  /* one entry per symbol on the stack when it was saved */
    int count;
} InitState;

InitState init_state_save(const ScopeStack *stack);
void init_state_restore(ScopeStack *stack, const InitState *state);
/* Keep a variable marked as initialised only if it is initialised in both. */
void init_state_intersect(InitState *into, const InitState *other);
void init_state_free(InitState *state);

#endif
