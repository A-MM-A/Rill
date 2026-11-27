/*
 * Lexer: turns Rill source text into a TokenList.
 * Contract: lexer/lexer.h. Rules: language.md sections 3, 4, 6, 10, 12.
 *
 * TODO(lexer): replace this stub.
 */
#include "lexer/lexer.h"
#include "utils/errors.h"

bool lex_source(const char *source, TokenList *out)
{
    (void)source;
    out->items = NULL;
    out->count = 0;
    out->capacity = 0;
    error_general("the lexer is not implemented yet");
    return false;
}
