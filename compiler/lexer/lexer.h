#ifndef RILL_LEXER_H
#define RILL_LEXER_H

#include <stdbool.h>
#include <stdio.h>

#include "lexer/token.h"

/*
 * Turn Rill source text into tokens. Comments and whitespace are skipped.
 * On success `out` holds every token, ending with TOK_EOF, and true is returned.
 * On the first lexical error, reports it with error_at() and returns false.
 * Always call token_list_free(out) afterwards, whatever the result.
 */
bool lex_source(const char *source, TokenList *out);

/* Free every token and its strings, and empty the list. */
void token_list_free(TokenList *list);

/* "NUMBER_LITERAL", "MAKE", "PLUS", ... */
const char *token_kind_name(TokenKind kind);

/* Print one token per line for `rill tokens` (format in compiler/instructions.md). */
void tokens_print(const TokenList *list, FILE *out);

#endif
