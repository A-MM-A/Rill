#ifndef RILL_TOKEN_H
#define RILL_TOKEN_H

#include "utils/errors.h"

/*
 * Tokens: the output of the lexer and the input of the parser.
 * The printed name of each kind (token_kind_name) is the enum name without
 * the TOK_ prefix, e.g. TOK_NUMBER_LITERAL -> "NUMBER_LITERAL".
 */
typedef enum {
    TOK_EOF,                /* always the last token in a TokenList */

    /* Names and literal values */
    TOK_IDENTIFIER,         /* age, studentName, _isReady */
    TOK_NUMBER_LITERAL,     /* 42        (value.number) */
    TOK_DECIMAL_LITERAL,    /* 3.14      (value.decimal) */
    TOK_TEXT_LITERAL,       /* "Hello"   (value.text, escapes decoded) */

    /* Keywords */
    TOK_MAKE, TOK_SET, TOK_SHOW, TOK_READ,
    TOK_WHEN, TOK_OTHERWISE, TOK_REPEAT, TOK_AS,
    TOK_BREAK, TOK_SKIP,
    TOK_AND, TOK_OR, TOK_NOT,
    TOK_TRUE, TOK_FALSE,
    TOK_NUMBER, TOK_DECIMAL, TOK_TEXT, TOK_FLAG,   /* type names */

    /* Operators */
    TOK_PLUS, TOK_MINUS, TOK_STAR, TOK_SLASH, TOK_PERCENT,     /* + - * / % */
    TOK_ASSIGN,                                                 /* =  */
    TOK_EQUAL, TOK_NOT_EQUAL,                                   /* == != */
    TOK_LESS, TOK_GREATER, TOK_LESS_EQUAL, TOK_GREATER_EQUAL,   /* < > <= >= */

    /* Punctuation */
    TOK_LPAREN, TOK_RPAREN,     /* ( ) */
    TOK_LBRACE, TOK_RBRACE,     /* { } */
    TOK_COLON,                  /* :   */
} TokenKind;

typedef struct {
    TokenKind kind;
    char *lexeme;           /* exact source text, owned by the token ("" for EOF) */
    SourceLoc loc;          /* position of the token's first character */
    union {
        long long number;   /* TOK_NUMBER_LITERAL */
        double decimal;     /* TOK_DECIMAL_LITERAL */
        char *text;         /* TOK_TEXT_LITERAL: decoded value, owned by the token */
    } value;
} Token;

typedef struct {
    Token *items;
    int count;
    int capacity;
} TokenList;

#endif
