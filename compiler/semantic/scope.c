/*
 * The symbol table: a stack of scopes. Contract: semantic/scope.h.
 */
#include "semantic/scope.h"

#include <stdlib.h>
#include <string.h>

#include "utils/memory.h"

void scope_stack_init(ScopeStack *stack)
{
    stack->symbols = NULL;
    stack->symbol_count = 0;
    stack->symbol_capacity = 0;
    stack->scope_starts = NULL;
    stack->scope_count = 0;
    stack->scope_capacity = 0;
}

void scope_stack_free(ScopeStack *stack)
{
    while (stack->scope_count > 0) {
        scope_close(stack);
    }
    free(stack->symbols);
    free(stack->scope_starts);
    scope_stack_init(stack);
}

void scope_open(ScopeStack *stack)
{
    if (stack->scope_count == stack->scope_capacity) {
        stack->scope_capacity = stack->scope_capacity ? stack->scope_capacity * 2 : 8;
        stack->scope_starts = xrealloc(stack->scope_starts,
                                       sizeof *stack->scope_starts * (size_t)stack->scope_capacity);
    }
    stack->scope_starts[stack->scope_count++] = stack->symbol_count;
}

static void symbol_free(Symbol *symbol)
{
    free(symbol->name);
    free(symbol);
}

void scope_close(ScopeStack *stack)
{
    if (stack->scope_count == 0) return;
    int start = stack->scope_starts[--stack->scope_count];
    /* The block has ended, so its variables disappear (language.md 3.4). */
    while (stack->symbol_count > start) {
        symbol_free(stack->symbols[--stack->symbol_count]);
    }
}

Symbol *scope_lookup(const ScopeStack *stack, const char *name)
{
    /* Search from the newest symbol so that a real declaration made after a
       placeholder for the same name is the one that is found. */
    for (int i = stack->symbol_count - 1; i >= 0; i--) {
        if (strcmp(stack->symbols[i]->name, name) == 0) {
            return stack->symbols[i];
        }
    }
    return NULL;
}

Symbol *scope_declare(ScopeStack *stack, const char *name, RillType type, int line)
{
    if (stack->symbol_count == stack->symbol_capacity) {
        stack->symbol_capacity = stack->symbol_capacity ? stack->symbol_capacity * 2 : 16;
        stack->symbols = xrealloc(stack->symbols,
                                  sizeof *stack->symbols * (size_t)stack->symbol_capacity);
    }
    /* Each symbol is its own allocation, so a Symbol pointer stays valid even
       when the array above grows. */
    Symbol *symbol = xmalloc(sizeof *symbol);
    symbol->name = xstrdup(name);
    symbol->type = type;
    symbol->line = line;
    symbol->initialized = false;
    symbol->read_only = false;
    symbol->placeholder = false;
    stack->symbols[stack->symbol_count++] = symbol;
    return symbol;
}

InitState init_state_save(const ScopeStack *stack)
{
    InitState state;
    state.count = stack->symbol_count;
    state.initialized = xmalloc(sizeof *state.initialized * (size_t)state.count);
    for (int i = 0; i < state.count; i++) {
        state.initialized[i] = stack->symbols[i]->initialized;
    }
    return state;
}

void init_state_restore(ScopeStack *stack, const InitState *state)
{
    /* Symbols added after the snapshot are left alone. That only happens
       for placeholders of undeclared names, whose value never matters. */
    int count = state->count < stack->symbol_count ? state->count : stack->symbol_count;
    for (int i = 0; i < count; i++) {
        stack->symbols[i]->initialized = state->initialized[i];
    }
}

void init_state_intersect(InitState *into, const InitState *other)
{
    int count = into->count < other->count ? into->count : other->count;
    for (int i = 0; i < count; i++) {
        into->initialized[i] = into->initialized[i] && other->initialized[i];
    }
}

void init_state_free(InitState *state)
{
    free(state->initialized);
    state->initialized = NULL;
    state->count = 0;
}
