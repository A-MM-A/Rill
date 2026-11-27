/*
 * Token helpers: kind names, freeing, and printing for `rill tokens`.
 * Contract: lexer/lexer.h. Output format: compiler/instructions.md.
 *
 * TODO(lexer): implement token_kind_name and tokens_print.
 */
#include "lexer/lexer.h"

#include <stdlib.h>

void token_list_free(TokenList *list)
{
    for (int i = 0; i < list->count; i++) {
        free(list->items[i].lexeme);
        if (list->items[i].kind == TOK_TEXT_LITERAL) free(list->items[i].value.text);
    }
    free(list->items);
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

const char *token_kind_name(TokenKind kind)
{
    (void)kind;
    return "UNKNOWN";
}

void tokens_print(const TokenList *list, FILE *out)
{
    (void)list;
    (void)out;
}
