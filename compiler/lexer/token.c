/*
 * Token helpers: kind names, freeing, and printing for `rill tokens`.
 * Contract: lexer/lexer.h. Output format: compiler/instructions.md.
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

/* The enum name without "TOK_". Written as an explicit switch (no macro
 * tricks) so each name is easy to find, and so the compiler warns if a new
 * kind is added to token.h but forgotten here. */
const char *token_kind_name(TokenKind kind)
{
    switch (kind) {
    case TOK_EOF:               return "EOF";

    case TOK_IDENTIFIER:        return "IDENTIFIER";
    case TOK_NUMBER_LITERAL:    return "NUMBER_LITERAL";
    case TOK_DECIMAL_LITERAL:   return "DECIMAL_LITERAL";
    case TOK_TEXT_LITERAL:      return "TEXT_LITERAL";

    case TOK_MAKE:              return "MAKE";
    case TOK_SET:               return "SET";
    case TOK_SHOW:              return "SHOW";
    case TOK_READ:              return "READ";
    case TOK_WHEN:              return "WHEN";
    case TOK_OTHERWISE:         return "OTHERWISE";
    case TOK_REPEAT:            return "REPEAT";
    case TOK_AS:                return "AS";
    case TOK_BREAK:             return "BREAK";
    case TOK_SKIP:              return "SKIP";
    case TOK_AND:               return "AND";
    case TOK_OR:                return "OR";
    case TOK_NOT:               return "NOT";
    case TOK_TRUE:              return "TRUE";
    case TOK_FALSE:             return "FALSE";
    case TOK_NUMBER:            return "NUMBER";
    case TOK_DECIMAL:           return "DECIMAL";
    case TOK_TEXT:              return "TEXT";
    case TOK_FLAG:              return "FLAG";

    case TOK_PLUS:              return "PLUS";
    case TOK_MINUS:             return "MINUS";
    case TOK_STAR:              return "STAR";
    case TOK_SLASH:             return "SLASH";
    case TOK_PERCENT:           return "PERCENT";
    case TOK_ASSIGN:            return "ASSIGN";
    case TOK_EQUAL:             return "EQUAL";
    case TOK_NOT_EQUAL:         return "NOT_EQUAL";
    case TOK_LESS:              return "LESS";
    case TOK_GREATER:           return "GREATER";
    case TOK_LESS_EQUAL:        return "LESS_EQUAL";
    case TOK_GREATER_EQUAL:     return "GREATER_EQUAL";

    case TOK_LPAREN:            return "LPAREN";
    case TOK_RPAREN:            return "RPAREN";
    case TOK_LBRACE:            return "LBRACE";
    case TOK_RBRACE:            return "RBRACE";
    case TOK_COLON:             return "COLON";
    }
    return "UNKNOWN";
}

/* One header line, then "line:col  KIND  lexeme" for every token, EOF included. */
void tokens_print(const TokenList *list, FILE *out)
{
    fprintf(out, "%-9s %-17s %s\n", "POSITION", "KIND", "LEXEME");

    for (int i = 0; i < list->count; i++) {
        const Token *token = &list->items[i];
        char position[32];
        snprintf(position, sizeof position, "%d:%d", token->loc.line, token->loc.column);
        if (token->kind == TOK_EOF) {
            /* EOF has no lexeme: print without the padding so the line has no trailing spaces. */
            fprintf(out, "%-9s %s\n", position, token_kind_name(token->kind));
        } else {
            fprintf(out, "%-9s %-17s %s\n", position, token_kind_name(token->kind), token->lexeme);
        }
    }
}
