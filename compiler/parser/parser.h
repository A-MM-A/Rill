#ifndef RILL_PARSER_H
#define RILL_PARSER_H

#include "ast/ast.h"
#include "lexer/token.h"

/*
 * Build an AST from a token list (which must end with TOK_EOF).
 * Returns the program, or NULL after reporting the first syntax error
 * with error_at(ERROR_SYNTAX, ...). The tree does not reference `tokens`.
 */
Program *parse_program(const TokenList *tokens);

#endif
