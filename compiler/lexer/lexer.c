/*
 * Lexer: turns Rill source text into a TokenList.
 * Contract: lexer/lexer.h. Rules: language.md sections 3, 4, 6, 10, 12.
 *
 * The lexer walks over the source one character at a time. At each step it
 * skips whitespace and comments, looks at the next character to decide what
 * kind of token starts there, and reads the whole token. It stops at the
 * first error, because one bad character usually makes everything after it
 * meaningless.
 */
#include "lexer/lexer.h"
#include "utils/errors.h"
#include "utils/memory.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Everything the lexer needs to know about where it is. */
typedef struct {
    const char *source;     /* the whole program text */
    size_t pos;             /* index of the next character to read */
    int line;               /* line and column of source[pos] */
    int column;
    TokenList *out;         /* tokens found so far */
} Lexer;

/* ------------------------------------------------------------------------ */
/* Reading characters                                                       */
/* ------------------------------------------------------------------------ */

/* The next character, or '\0' at the end of the source. */
static char peek(const Lexer *lx)
{
    return lx->source[lx->pos];
}

/* The character after the next one. Safe at the end: '\0' is never skipped. */
static char peek_next(const Lexer *lx)
{
    if (peek(lx) == '\0') return '\0';
    return lx->source[lx->pos + 1];
}

static bool at_end(const Lexer *lx)
{
    return peek(lx) == '\0';
}

static SourceLoc current_loc(const Lexer *lx)
{
    SourceLoc loc = { lx->line, lx->column };
    return loc;
}

/*
 * Consume one character and keep line and column up to date.
 * A tab counts as one column. A UTF-8 character (allowed in text and
 * comments) is several bytes, but only its first byte moves the column, so
 * columns count characters rather than bytes. Continuation bytes always
 * look like 10xxxxxx.
 */
static char advance(Lexer *lx)
{
    char c = lx->source[lx->pos];
    lx->pos++;
    if (c == '\n') {
        lx->line++;
        lx->column = 1;
    } else if (((unsigned char)c & 0xC0) != 0x80) {
        lx->column++;
    }
    return c;
}

/* Small character classes, written out so the rules are easy to see. */
static bool is_digit(char c)
{
    return c >= '0' && c <= '9';
}

static bool is_letter(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static bool is_identifier_start(char c)
{
    return is_letter(c) || c == '_';
}

static bool is_identifier_part(char c)
{
    return is_identifier_start(c) || is_digit(c);
}

/* ------------------------------------------------------------------------ */
/* Building tokens                                                          */
/* ------------------------------------------------------------------------ */

/* Append a token whose text is source[start .. pos). Returns it so the caller
 * can fill in a literal value. */
static Token *add_token(Lexer *lx, TokenKind kind, size_t start, SourceLoc loc)
{
    TokenList *list = lx->out;
    if (list->count == list->capacity) {
        list->capacity = list->capacity == 0 ? 64 : list->capacity * 2;
        list->items = xrealloc(list->items, (size_t)list->capacity * sizeof(Token));
    }

    Token *token = &list->items[list->count++];
    token->kind = kind;
    token->lexeme = xstrndup(lx->source + start, lx->pos - start);
    token->loc = loc;
    token->value.number = 0;
    return token;
}

/* ------------------------------------------------------------------------ */
/* Whitespace and comments                                                  */
/* ------------------------------------------------------------------------ */

/* Skip from "//" to the end of the line. The '\n' itself is left for the
 * whitespace loop. */
static void skip_line_comment(Lexer *lx)
{
    while (!at_end(lx) && peek(lx) != '\n') advance(lx);
}

/* Skip from "/" "*" to the matching "*" "/". Comments do not nest, so the
 * first closing marker ends the comment. Returns false if the file ends
 * first; the error points at the opening marker, which is where the
 * programmer has to look. */
static bool skip_block_comment(Lexer *lx)
{
    SourceLoc start = current_loc(lx);
    advance(lx);    /* '/' */
    advance(lx);    /* '*' */

    while (!at_end(lx)) {
        if (peek(lx) == '*' && peek_next(lx) == '/') {
            advance(lx);
            advance(lx);
            return true;
        }
        advance(lx);
    }

    error_at(ERROR_LEXICAL, start, "this comment is never closed: add '*/' to end it");
    return false;
}

/* Skip spaces, tabs, line breaks (both "\n" and Windows "\r\n") and
 * comments, until the start of the next token or the end of the file. */
static bool skip_whitespace_and_comments(Lexer *lx)
{
    for (;;) {
        char c = peek(lx);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            advance(lx);
        } else if (c == '/' && peek_next(lx) == '/') {
            skip_line_comment(lx);
        } else if (c == '/' && peek_next(lx) == '*') {
            if (!skip_block_comment(lx)) return false;
        } else {
            return true;
        }
    }
}

/* ------------------------------------------------------------------------ */
/* Identifiers and keywords                                                 */
/* ------------------------------------------------------------------------ */

/* The reserved words of language.md section 12. */
static const struct {
    const char *word;
    TokenKind kind;
} KEYWORDS[] = {
    { "make", TOK_MAKE },       { "set", TOK_SET },
    { "show", TOK_SHOW },       { "read", TOK_READ },
    { "when", TOK_WHEN },       { "otherwise", TOK_OTHERWISE },
    { "repeat", TOK_REPEAT },   { "as", TOK_AS },
    { "break", TOK_BREAK },     { "skip", TOK_SKIP },
    { "and", TOK_AND },         { "or", TOK_OR },
    { "not", TOK_NOT },
    { "true", TOK_TRUE },       { "false", TOK_FALSE },
    { "number", TOK_NUMBER },   { "decimal", TOK_DECIMAL },
    { "text", TOK_TEXT },       { "flag", TOK_FLAG },
};

/* The keyword kind for a word, or TOK_IDENTIFIER if it is not reserved.
 * Rill is case-sensitive, so "Make" is an ordinary identifier. */
static TokenKind keyword_or_identifier(const char *word, size_t length)
{
    size_t count = sizeof KEYWORDS / sizeof KEYWORDS[0];
    for (size_t i = 0; i < count; i++) {
        if (strlen(KEYWORDS[i].word) == length && strncmp(KEYWORDS[i].word, word, length) == 0) {
            return KEYWORDS[i].kind;
        }
    }
    return TOK_IDENTIFIER;
}

static void lex_identifier(Lexer *lx)
{
    size_t start = lx->pos;
    SourceLoc loc = current_loc(lx);

    while (is_identifier_part(peek(lx))) advance(lx);

    TokenKind kind = keyword_or_identifier(lx->source + start, lx->pos - start);
    add_token(lx, kind, start, loc);
}

/* ------------------------------------------------------------------------ */
/* Number and decimal literals                                              */
/* ------------------------------------------------------------------------ */

/* "12abc" is not a number followed by a name: it is a mistake (probably a
 * name that starts with a digit). Report the whole word so it is easy to
 * find. */
static bool report_letter_after_number(Lexer *lx, size_t start, SourceLoc loc)
{
    while (is_identifier_part(peek(lx))) advance(lx);
    int length = (int)(lx->pos - start);
    error_at(ERROR_LEXICAL, loc,
             "'%.*s' is not a valid number: a number cannot be followed directly by a letter or '_' "
             "(names must start with a letter or '_')",
             length, lx->source + start);
    return false;
}

/* Convert the digits in source[start .. pos) to a 64-bit number. strtoll
 * sets errno to ERANGE when the value does not fit. */
static bool finish_number(Lexer *lx, size_t start, SourceLoc loc)
{
    Token *token = add_token(lx, TOK_NUMBER_LITERAL, start, loc);

    errno = 0;
    long long value = strtoll(token->lexeme, NULL, 10);
    if (errno == ERANGE) {
        error_at(ERROR_LEXICAL, loc,
                 "the number %s is too large (the largest number is 9223372036854775807)",
                 token->lexeme);
        return false;
    }
    token->value.number = value;
    return true;
}

/* Convert "digits.digits" in source[start .. pos) to a double. With no
 * exponent allowed, the only way to fail is a value too large for a double
 * (hundreds of digits), which strtod reports as HUGE_VAL. Very small values
 * simply round towards zero, like any other decimal. */
static bool finish_decimal(Lexer *lx, size_t start, SourceLoc loc)
{
    Token *token = add_token(lx, TOK_DECIMAL_LITERAL, start, loc);

    double value = strtod(token->lexeme, NULL);
    if (isinf(value)) {
        error_at(ERROR_LEXICAL, loc, "the decimal %s is too large", token->lexeme);
        return false;
    }
    token->value.decimal = value;
    return true;
}

/* digits            -> TOK_NUMBER_LITERAL
 * digits . digits   -> TOK_DECIMAL_LITERAL
 * A leading '-' is never part of the literal: it is the TOK_MINUS operator. */
static bool lex_number(Lexer *lx)
{
    size_t start = lx->pos;
    SourceLoc loc = current_loc(lx);

    while (is_digit(peek(lx))) advance(lx);

    if (peek(lx) != '.') {
        if (is_identifier_start(peek(lx))) return report_letter_after_number(lx, start, loc);
        return finish_number(lx, start, loc);
    }

    advance(lx);    /* '.' */
    if (!is_digit(peek(lx))) {
        error_at(ERROR_LEXICAL, loc,
                 "'%.*s' is not a valid decimal: write at least one digit after the point (e.g. %.*s0)",
                 (int)(lx->pos - start), lx->source + start,
                 (int)(lx->pos - start), lx->source + start);
        return false;
    }
    while (is_digit(peek(lx))) advance(lx);

    if (is_identifier_start(peek(lx))) return report_letter_after_number(lx, start, loc);
    return finish_decimal(lx, start, loc);
}

/* ------------------------------------------------------------------------ */
/* Text literals                                                            */
/* ------------------------------------------------------------------------ */

/* The character an escape stands for, e.g. 'n' -> newline. Returns '\0' for
 * an escape Rill does not have. */
static char decode_escape(char c)
{
    switch (c) {
    case '"':  return '"';
    case '\\': return '\\';
    case 'n':  return '\n';
    case 't':  return '\t';
    default:   return '\0';
    }
}

/* A text literal ends at the line break, but on Windows files the line
 * break starts with '\r'. */
static bool is_line_end(char c)
{
    return c == '\n' || c == '\r' || c == '\0';
}

/*
 * "..." on a single line. The token's lexeme keeps the raw source (with the
 * quotes and backslashes); value.text holds the decoded text.
 */
static bool lex_text(Lexer *lx)
{
    size_t start = lx->pos;
    SourceLoc loc = current_loc(lx);

    /* The decoded text is never longer than the rest of the line, so one
     * allocation of that size is always enough. */
    size_t line_length = strcspn(lx->source + start, "\r\n");
    char *decoded = xmalloc(line_length + 1);
    size_t length = 0;

    advance(lx);    /* opening '"' */
    while (peek(lx) != '"') {
        if (is_line_end(peek(lx))) {
            free(decoded);
            error_at(ERROR_LEXICAL, loc,
                     "this text is missing its closing '\"' (text must end on the same line)");
            return false;
        }

        if (peek(lx) != '\\') {
            decoded[length++] = advance(lx);
            continue;
        }

        SourceLoc escape_loc = current_loc(lx);
        advance(lx);    /* '\' */
        char meaning = decode_escape(peek(lx));
        if (meaning == '\0') {
            free(decoded);
            if (is_line_end(peek(lx))) {
                error_at(ERROR_LEXICAL, loc,
                         "this text is missing its closing '\"' (text must end on the same line)");
            } else {
                error_at(ERROR_LEXICAL, escape_loc,
                         "unknown escape '\\%c' in text (use \\\" \\\\ \\n or \\t)", peek(lx));
            }
            return false;
        }
        advance(lx);
        decoded[length++] = meaning;
    }
    advance(lx);    /* closing '"' */

    decoded[length] = '\0';
    Token *token = add_token(lx, TOK_TEXT_LITERAL, start, loc);
    token->value.text = decoded;
    return true;
}

/* ------------------------------------------------------------------------ */
/* Operators and punctuation                                                */
/* ------------------------------------------------------------------------ */

/* Consume `length` characters (1 or 2) and add them as one token. */
static void add_symbol(Lexer *lx, TokenKind kind, int length)
{
    size_t start = lx->pos;
    SourceLoc loc = current_loc(lx);
    for (int i = 0; i < length; i++) advance(lx);
    add_token(lx, kind, start, loc);
}

/* For '=', '<' and '>': the two-character form if the next character is
 * '=', otherwise the one-character form. "<=" must win over "<". */
static void add_with_optional_equals(Lexer *lx, TokenKind single, TokenKind with_equals)
{
    if (peek_next(lx) == '=') add_symbol(lx, with_equals, 2);
    else add_symbol(lx, single, 1);
}

static void report_unexpected_character(const Lexer *lx)
{
    unsigned char c = (unsigned char)peek(lx);
    SourceLoc loc = current_loc(lx);

    /* ".5" deserves a hint, but in "1.2.3" the second '.' is just stray, so
     * only give the hint when no digit comes right before the point. */
    bool digit_before = lx->pos > 0 && is_digit(lx->source[lx->pos - 1]);

    if (c == '.' && is_digit(peek_next(lx)) && !digit_before) {
        error_at(ERROR_LEXICAL, loc, "a decimal needs a digit before the point (write 0.5, not .5)");
    } else if (isprint(c)) {
        error_at(ERROR_LEXICAL, loc, "unexpected character '%c'", c);
    } else if (c >= 0x80) {
        error_at(ERROR_LEXICAL, loc,
                 "unexpected non-ASCII character (byte 0x%02X): such characters are only allowed in text and comments",
                 c);
    } else {
        error_at(ERROR_LEXICAL, loc, "unexpected control character (code %d)", c);
    }
}

/* Every token that is not a name, literal or keyword. */
static bool lex_symbol(Lexer *lx)
{
    switch (peek(lx)) {
    case '+': add_symbol(lx, TOK_PLUS, 1); return true;
    case '-': add_symbol(lx, TOK_MINUS, 1); return true;
    case '*': add_symbol(lx, TOK_STAR, 1); return true;
    case '/': add_symbol(lx, TOK_SLASH, 1); return true;
    case '%': add_symbol(lx, TOK_PERCENT, 1); return true;
    case '(': add_symbol(lx, TOK_LPAREN, 1); return true;
    case ')': add_symbol(lx, TOK_RPAREN, 1); return true;
    case '{': add_symbol(lx, TOK_LBRACE, 1); return true;
    case '}': add_symbol(lx, TOK_RBRACE, 1); return true;
    case ':': add_symbol(lx, TOK_COLON, 1); return true;
    case '=': add_with_optional_equals(lx, TOK_ASSIGN, TOK_EQUAL); return true;
    case '<': add_with_optional_equals(lx, TOK_LESS, TOK_LESS_EQUAL); return true;
    case '>': add_with_optional_equals(lx, TOK_GREATER, TOK_GREATER_EQUAL); return true;
    case '!':
        /* Rill has "!=" but no "!" on its own: reversing a flag is "not". */
        if (peek_next(lx) == '=') {
            add_symbol(lx, TOK_NOT_EQUAL, 2);
            return true;
        }
        error_at(ERROR_LEXICAL, current_loc(lx),
                 "unexpected character '!': use '!=' for 'not equal', or 'not' to reverse a flag");
        return false;
    default:
        report_unexpected_character(lx);
        return false;
    }
}

/* ------------------------------------------------------------------------ */
/* Main loop                                                                */
/* ------------------------------------------------------------------------ */

/* Read one token starting at the current character. */
static bool lex_token(Lexer *lx)
{
    char c = peek(lx);
    if (is_identifier_start(c)) {
        lex_identifier(lx);
        return true;
    }
    if (is_digit(c)) return lex_number(lx);
    if (c == '"') return lex_text(lx);
    return lex_symbol(lx);
}

bool lex_source(const char *source, TokenList *out)
{
    Lexer lx = { source, 0, 1, 1, out };
    out->items = NULL;
    out->count = 0;
    out->capacity = 0;

    for (;;) {
        if (!skip_whitespace_and_comments(&lx)) return false;
        if (at_end(&lx)) break;
        if (!lex_token(&lx)) return false;
    }

    /* EOF sits just after the last character and has an empty lexeme
     * (still heap-allocated, so token_list_free can free every lexeme). */
    add_token(&lx, TOK_EOF, lx.pos, current_loc(&lx));
    return true;
}
