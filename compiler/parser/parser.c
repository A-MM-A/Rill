/*
 * Parser: recursive descent over the TokenList, building the AST.
 * Contract: parser/parser.h. Grammar: compiler/instructions.md.
 *
 * There is one static function per grammar rule, named after the rule
 * (parse_make, parse_when, parse_additive, ...). Each one starts at the
 * current token, consumes the tokens of its rule and returns the node it
 * built.
 *
 * Errors: the parser stops at the first syntax error. The function that
 * finds it reports it with error_at() and returns NULL (or false). Every
 * caller then frees whatever it had built so far and returns NULL too, so
 * the failure travels back up to parse_program without leaking memory.
 */
#include "parser/parser.h"
#include "utils/errors.h"
#include "utils/memory.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const TokenList *tokens;
    int position;           /* index of the current (next unread) token */
} Parser;

static Stmt *parse_statement(Parser *parser);
static Expr *parse_expression(Parser *parser);

/* ---------- Looking at tokens ---------- */

static const Token *current(const Parser *parser)
{
    return &parser->tokens->items[parser->position];
}

static bool check(const Parser *parser, TokenKind kind)
{
    return current(parser)->kind == kind;
}

/* Consume the current token and return it. Never moves past the final EOF. */
static const Token *advance(Parser *parser)
{
    const Token *token = current(parser);
    if (token->kind != TOK_EOF) parser->position++;
    return token;
}

/* The token before the current one, or NULL at the very start. */
static const Token *previous(const Parser *parser)
{
    if (parser->position == 0) return NULL;
    return &parser->tokens->items[parser->position - 1];
}

/* Keywords sit together in the TokenKind enum, from TOK_MAKE to TOK_FLAG. */
static bool is_keyword(TokenKind kind)
{
    return kind >= TOK_MAKE && kind <= TOK_FLAG;
}

/* ---------- Reporting errors ---------- */

/*
 * Describe a token for an error message, the way a beginner would read it:
 * 'show', the end of the file, the text "Hi". Uses a static buffer, which is
 * fine because the parser reports one error and then stops.
 */
static const char *describe(const Token *token)
{
    static char buffer[256];

    if (token->kind == TOK_EOF) return "the end of the file";
    if (token->kind == TOK_TEXT_LITERAL) {
        snprintf(buffer, sizeof buffer, "the text %s", token->lexeme);
    } else {
        snprintf(buffer, sizeof buffer, "'%s'", token->lexeme);
    }
    return buffer;
}

/*
 * The position just after the previous token. A missing ':' or ')' belongs
 * there, at the end of what the user wrote, rather than at the next token,
 * which is often already on the following line.
 */
static SourceLoc end_of_previous(const Parser *parser)
{
    const Token *before = previous(parser);
    if (!before) return current(parser)->loc;

    SourceLoc loc = before->loc;
    loc.column += (int)strlen(before->lexeme);
    return loc;
}

/* "expected <what>, found <current token>", reported at the current token. */
static void error_expected(const Parser *parser, const char *what)
{
    error_at(ERROR_SYNTAX, current(parser)->loc, "expected %s, found %s",
             what, describe(current(parser)));
}

/* Consume a token of the given kind, or report "expected <what>" and return NULL. */
static const Token *expect(Parser *parser, TokenKind kind, const char *what)
{
    if (check(parser, kind)) return advance(parser);
    error_expected(parser, what);
    return NULL;
}

/*
 * Like expect(), for closing punctuation (':' and ')'): the error points just
 * after the previous token, where the missing character should go.
 */
static const Token *expect_closing(Parser *parser, TokenKind kind, const char *what)
{
    if (check(parser, kind)) return advance(parser);
    error_at(ERROR_SYNTAX, end_of_previous(parser), "expected %s, found %s",
             what, describe(current(parser)));
    return NULL;
}

/*
 * Consume a variable name. A keyword gets its own message, because "expected
 * a name, found 'and'" would not tell a beginner what is wrong with 'and'.
 */
static const Token *expect_name(Parser *parser, const char *what)
{
    if (check(parser, TOK_IDENTIFIER)) return advance(parser);

    if (is_keyword(current(parser)->kind)) {
        error_at(ERROR_SYNTAX, current(parser)->loc,
                 "'%s' is a reserved word, so it cannot be used as a variable name",
                 current(parser)->lexeme);
    } else {
        error_expected(parser, what);
    }
    return NULL;
}

/* ---------- Expressions ---------- */

/*
 * Each precedence level below has its own function, from the lowest (or) to
 * the highest (primary). A level calls the next higher level for its
 * operands, so higher levels bind more tightly: 2 + 3 * 4 is 2 + (3 * 4).
 *
 * The binary levels use a loop rather than recursion on the left, which makes
 * them left-associative: a - b - c becomes (a - b) - c.
 */

/* primary = NUMBER_LITERAL | DECIMAL_LITERAL | TEXT_LITERAL | "true" | "false"
 *         | IDENTIFIER | "(" expression ")" */
static Expr *parse_primary(Parser *parser)
{
    const Token *token = current(parser);

    switch (token->kind) {
    case TOK_NUMBER_LITERAL:
        advance(parser);
        return expr_number(token->loc, token->value.number);
    case TOK_DECIMAL_LITERAL:
        advance(parser);
        return expr_decimal(token->loc, token->value.decimal);
    case TOK_TEXT_LITERAL:
        advance(parser);
        return expr_text(token->loc, token->value.text);
    case TOK_TRUE:
    case TOK_FALSE:
        advance(parser);
        return expr_flag(token->loc, token->kind == TOK_TRUE);
    case TOK_IDENTIFIER:
        advance(parser);
        return expr_variable(token->loc, token->lexeme);
    case TOK_LPAREN: {
        advance(parser);
        Expr *inner = parse_expression(parser);
        if (!inner) return NULL;

        char what[96];
        snprintf(what, sizeof what, "')' to close the '(' at line %d, column %d",
                 token->loc.line, token->loc.column);
        if (!expect_closing(parser, TOK_RPAREN, what)) {
            expr_free(inner);
            return NULL;
        }
        return inner;
    }
    default:
        error_expected(parser, "a value (a number, a text, true, false, a variable or '(')");
        return NULL;
    }
}

/* unary = "-" unary | primary */
static Expr *parse_unary(Parser *parser)
{
    if (!check(parser, TOK_MINUS)) return parse_primary(parser);

    const Token *minus = advance(parser);
    Expr *operand = parse_unary(parser);
    if (!operand) return NULL;
    return expr_unary(minus->loc, OP_NEGATE, operand);
}

static bool multiplicative_operator(TokenKind kind, Operator *op)
{
    switch (kind) {
    case TOK_STAR:    *op = OP_MULTIPLY;  return true;
    case TOK_SLASH:   *op = OP_DIVIDE;    return true;
    case TOK_PERCENT: *op = OP_REMAINDER; return true;
    default:          return false;
    }
}

static bool additive_operator(TokenKind kind, Operator *op)
{
    switch (kind) {
    case TOK_PLUS:  *op = OP_ADD;      return true;
    case TOK_MINUS: *op = OP_SUBTRACT; return true;
    default:        return false;
    }
}

static bool comparison_operator(TokenKind kind, Operator *op)
{
    switch (kind) {
    case TOK_EQUAL:         *op = OP_EQUAL;         return true;
    case TOK_NOT_EQUAL:     *op = OP_NOT_EQUAL;     return true;
    case TOK_LESS:          *op = OP_LESS;          return true;
    case TOK_GREATER:       *op = OP_GREATER;       return true;
    case TOK_LESS_EQUAL:    *op = OP_LESS_EQUAL;    return true;
    case TOK_GREATER_EQUAL: *op = OP_GREATER_EQUAL; return true;
    default:                return false;
    }
}

/* multiplicative = unary { ( "*" | "/" | "%" ) unary } */
static Expr *parse_multiplicative(Parser *parser)
{
    Expr *left = parse_unary(parser);
    Operator op;

    while (left && multiplicative_operator(current(parser)->kind, &op)) {
        const Token *op_token = advance(parser);
        Expr *right = parse_unary(parser);
        if (!right) {
            expr_free(left);
            return NULL;
        }
        left = expr_binary(op_token->loc, op, left, right);
    }
    return left;
}

/* additive = multiplicative { ( "+" | "-" ) multiplicative } */
static Expr *parse_additive(Parser *parser)
{
    Expr *left = parse_multiplicative(parser);
    Operator op;

    while (left && additive_operator(current(parser)->kind, &op)) {
        const Token *op_token = advance(parser);
        Expr *right = parse_multiplicative(parser);
        if (!right) {
            expr_free(left);
            return NULL;
        }
        left = expr_binary(op_token->loc, op, left, right);
    }
    return left;
}

/* comparison = additive { ( "==" | "!=" | "<" | ">" | "<=" | ">=" ) additive } */
static Expr *parse_comparison(Parser *parser)
{
    Expr *left = parse_additive(parser);
    Operator op;

    while (left && comparison_operator(current(parser)->kind, &op)) {
        const Token *op_token = advance(parser);
        Expr *right = parse_additive(parser);
        if (!right) {
            expr_free(left);
            return NULL;
        }
        left = expr_binary(op_token->loc, op, left, right);
    }
    return left;
}

/* not = "not" not | comparison
 * `not` sits below the comparisons, so `not a == b` means `not (a == b)`. */
static Expr *parse_not(Parser *parser)
{
    if (!check(parser, TOK_NOT)) return parse_comparison(parser);

    const Token *not_token = advance(parser);
    Expr *operand = parse_not(parser);
    if (!operand) return NULL;
    return expr_unary(not_token->loc, OP_NOT, operand);
}

/* and = not { "and" not } */
static Expr *parse_and(Parser *parser)
{
    Expr *left = parse_not(parser);

    while (left && check(parser, TOK_AND)) {
        const Token *op_token = advance(parser);
        Expr *right = parse_not(parser);
        if (!right) {
            expr_free(left);
            return NULL;
        }
        left = expr_binary(op_token->loc, OP_AND, left, right);
    }
    return left;
}

/* or = and { "or" and } */
static Expr *parse_or(Parser *parser)
{
    Expr *left = parse_and(parser);

    while (left && check(parser, TOK_OR)) {
        const Token *op_token = advance(parser);
        Expr *right = parse_and(parser);
        if (!right) {
            expr_free(left);
            return NULL;
        }
        left = expr_binary(op_token->loc, OP_OR, left, right);
    }
    return left;
}

/* expression = or */
static Expr *parse_expression(Parser *parser)
{
    return parse_or(parser);
}

/* ---------- Blocks ---------- */

/*
 * block = "{" { statement } "}"
 * `owner` names the statement the block belongs to, for the '{' message.
 * On failure the block is left empty and false is returned.
 */
static bool parse_block(Parser *parser, Block *block, const char *owner)
{
    *block = (Block){0};

    char what[64];
    snprintf(what, sizeof what, "'{' to start the block of the %s", owner);
    const Token *open = expect(parser, TOK_LBRACE, what);
    if (!open) return false;

    while (!check(parser, TOK_RBRACE)) {
        /*
         * The end of the file, or an `otherwise` (which can never start a
         * statement), almost always means the '}' was forgotten. Saying where
         * the block started helps find which one.
         */
        if (check(parser, TOK_EOF) || check(parser, TOK_OTHERWISE)) {
            char close_what[96];
            snprintf(close_what, sizeof close_what,
                     "'}' to close the block started on line %d", open->loc.line);
            error_expected(parser, close_what);
            block_free(block);
            return false;
        }

        Stmt *stmt = parse_statement(parser);
        if (!stmt) {
            block_free(block);
            return false;
        }
        block_push(block, stmt);
    }
    advance(parser);   /* the '}' */
    return true;
}

/* ---------- Statements ---------- */

/* The ':' that ends every simple statement. */
static bool expect_statement_end(Parser *parser)
{
    return expect_closing(parser, TOK_COLON, "':' at the end of the statement") != NULL;
}

/* The ':' after the '}' that ends a block statement (when, repeat). */
static bool expect_block_statement_end(Parser *parser, const char *owner)
{
    char what[80];
    snprintf(what, sizeof what, "':' after the '}' that ends the %s", owner);
    return expect_closing(parser, TOK_COLON, what) != NULL;
}

/* type = "number" | "decimal" | "text" | "flag" */
static bool parse_type(Parser *parser, RillType *type)
{
    switch (current(parser)->kind) {
    case TOK_NUMBER:  *type = TYPE_NUMBER;  break;
    case TOK_DECIMAL: *type = TYPE_DECIMAL; break;
    case TOK_TEXT:    *type = TYPE_TEXT;    break;
    case TOK_FLAG:    *type = TYPE_FLAG;    break;
    default:
        error_expected(parser, "a type (number, decimal, text or flag) after 'make'");
        return false;
    }
    advance(parser);
    return true;
}

/* make = "make" type IDENTIFIER [ "=" expression ] ":" */
static Stmt *parse_make(Parser *parser)
{
    const Token *keyword = advance(parser);
    Stmt *stmt = stmt_new(STMT_MAKE, keyword->loc);

    const Token *name = NULL;
    if (!parse_type(parser, &stmt->as.make.type)) goto fail;
    name = expect_name(parser, "a variable name after the type");
    if (!name) goto fail;
    stmt->as.make.name = xstrdup(name->lexeme);

    if (check(parser, TOK_ASSIGN)) {
        advance(parser);
        stmt->as.make.value = parse_expression(parser);
        if (!stmt->as.make.value) goto fail;
    } else if (!check(parser, TOK_COLON)) {
        /* Neither '=' nor ':' after the name: mention both possibilities. */
        char what[96];
        snprintf(what, sizeof what, "'=' or ':' after '%s'", name->lexeme);
        error_expected(parser, what);
        goto fail;
    }

    if (!expect_statement_end(parser)) goto fail;
    return stmt;

fail:
    stmt_free(stmt);
    return NULL;
}

/* set = "set" IDENTIFIER "=" expression ":" */
static Stmt *parse_set(Parser *parser)
{
    const Token *keyword = advance(parser);
    Stmt *stmt = stmt_new(STMT_SET, keyword->loc);

    const Token *name = expect_name(parser, "a variable name after 'set'");
    if (!name) goto fail;
    stmt->as.set.name = xstrdup(name->lexeme);

    char what[96];
    snprintf(what, sizeof what, "'=' after 'set %s'", name->lexeme);
    if (!expect(parser, TOK_ASSIGN, what)) goto fail;

    stmt->as.set.value = parse_expression(parser);
    if (!stmt->as.set.value) goto fail;
    if (!expect_statement_end(parser)) goto fail;
    return stmt;

fail:
    stmt_free(stmt);
    return NULL;
}

/* show = "show" "(" expression ")" ":" */
static Stmt *parse_show(Parser *parser)
{
    const Token *keyword = advance(parser);
    Stmt *stmt = stmt_new(STMT_SHOW, keyword->loc);

    if (!expect(parser, TOK_LPAREN, "'(' after 'show'")) goto fail;
    stmt->as.show.value = parse_expression(parser);
    if (!stmt->as.show.value) goto fail;
    if (!expect_closing(parser, TOK_RPAREN, "')' after the value to show")) goto fail;
    if (!expect_statement_end(parser)) goto fail;
    return stmt;

fail:
    stmt_free(stmt);
    return NULL;
}

/* read = "read" IDENTIFIER ":" */
static Stmt *parse_read(Parser *parser)
{
    const Token *keyword = advance(parser);
    Stmt *stmt = stmt_new(STMT_READ, keyword->loc);

    const Token *name = expect_name(parser, "a variable name after 'read'");
    if (!name) goto fail;
    stmt->as.read.name = xstrdup(name->lexeme);
    if (!expect_statement_end(parser)) goto fail;
    return stmt;

fail:
    stmt_free(stmt);
    return NULL;
}

/* "(" expression ")" after `when` or `otherwise when`. */
static Expr *parse_when_condition(Parser *parser)
{
    if (!expect(parser, TOK_LPAREN, "'(' after 'when'")) return NULL;

    Expr *condition = parse_expression(parser);
    if (!condition) return NULL;

    if (!expect_closing(parser, TOK_RPAREN, "')' after the condition")) {
        expr_free(condition);
        return NULL;
    }
    return condition;
}

/* One `when (condition) { body }` part, added to the when statement. */
static bool parse_when_branch(Parser *parser, Stmt *when)
{
    Expr *condition = parse_when_condition(parser);
    if (!condition) return false;

    Block body;
    if (!parse_block(parser, &body, "when")) {
        expr_free(condition);
        return false;
    }
    when_add_branch(when, condition, body);
    return true;
}

/* when = "when" "(" expression ")" block
 *        { "otherwise" "when" "(" expression ")" block }
 *        [ "otherwise" block ]
 *        ":" */
static Stmt *parse_when(Parser *parser)
{
    const Token *keyword = advance(parser);
    Stmt *stmt = stmt_new(STMT_WHEN, keyword->loc);

    if (!parse_when_branch(parser, stmt)) goto fail;

    while (check(parser, TOK_OTHERWISE)) {
        advance(parser);
        if (check(parser, TOK_WHEN)) {
            advance(parser);
            if (!parse_when_branch(parser, stmt)) goto fail;
            continue;
        }

        /* A plain `otherwise` block: it must be the last part. */
        if (!parse_block(parser, &stmt->as.when.otherwise_body, "otherwise")) goto fail;
        stmt->as.when.has_otherwise = true;

        if (check(parser, TOK_OTHERWISE)) {
            error_at(ERROR_SYNTAX, current(parser)->loc,
                     "a plain 'otherwise' block must be the last part of a when statement");
            goto fail;
        }
        break;
    }

    if (!expect_block_statement_end(parser, "when statement")) goto fail;
    return stmt;

fail:
    stmt_free(stmt);
    return NULL;
}

/* The `when condition )` part of `repeat (when condition) { }`. */
static Stmt *parse_repeat_while_header(Parser *parser, SourceLoc loc)
{
    advance(parser);   /* the 'when' */
    Stmt *stmt = stmt_new(STMT_REPEAT_WHILE, loc);

    stmt->as.repeat_while.condition = parse_expression(parser);
    if (!stmt->as.repeat_while.condition
        || !expect_closing(parser, TOK_RPAREN, "')' after the loop condition")) {
        stmt_free(stmt);
        return NULL;
    }
    return stmt;
}

/* The `count as name )` part of `repeat (count as name) { }`. */
static Stmt *parse_repeat_count_header(Parser *parser, SourceLoc loc)
{
    Stmt *stmt = stmt_new(STMT_REPEAT_COUNT, loc);

    stmt->as.repeat_count.count = parse_expression(parser);
    if (!stmt->as.repeat_count.count) goto fail;

    /* `repeat (5 turns)` lands here: the 'as' is missing. */
    if (!expect(parser, TOK_AS, "'as' and a counter name after the repeat count")) goto fail;

    const Token *counter = expect_name(parser, "a counter name after 'as'");
    if (!counter) goto fail;
    stmt->as.repeat_count.counter = xstrdup(counter->lexeme);

    if (!expect_closing(parser, TOK_RPAREN, "')' after the loop counter name")) goto fail;
    return stmt;

fail:
    stmt_free(stmt);
    return NULL;
}

/* repeat = "repeat" "(" ( "when" expression | expression "as" IDENTIFIER ) ")" block ":" */
static Stmt *parse_repeat(Parser *parser)
{
    const Token *keyword = advance(parser);
    if (!expect(parser, TOK_LPAREN, "'(' after 'repeat'")) return NULL;

    /* A `when` right after the '(' picks the condition form; anything else is a count. */
    Stmt *stmt = check(parser, TOK_WHEN)
        ? parse_repeat_while_header(parser, keyword->loc)
        : parse_repeat_count_header(parser, keyword->loc);
    if (!stmt) return NULL;

    Block *body = stmt->kind == STMT_REPEAT_WHILE
        ? &stmt->as.repeat_while.body
        : &stmt->as.repeat_count.body;
    if (!parse_block(parser, body, "repeat loop")
        || !expect_block_statement_end(parser, "repeat loop")) {
        stmt_free(stmt);
        return NULL;
    }
    return stmt;
}

/* "break" ":" and "skip" ":" */
static Stmt *parse_loop_control(Parser *parser, StmtKind kind)
{
    const Token *keyword = advance(parser);
    if (!expect_statement_end(parser)) return NULL;
    return stmt_new(kind, keyword->loc);
}

/*
 * An `otherwise` where a statement should start. Usually the user put a ':'
 * after the '}' of the when block, which ends the when statement too early.
 */
static void report_stray_otherwise(const Parser *parser)
{
    const Token *before = previous(parser);
    const Token *two_before = parser->position >= 2
        ? &parser->tokens->items[parser->position - 2]
        : NULL;

    if (before && two_before && before->kind == TOK_COLON && two_before->kind == TOK_RBRACE) {
        error_at(ERROR_SYNTAX, current(parser)->loc,
                 "'otherwise' must come straight after the '}' of a when block; "
                 "remove the ':' before it");
    } else {
        error_at(ERROR_SYNTAX, current(parser)->loc,
                 "'otherwise' can only follow the '}' of a when block");
    }
}

/* statement = make | set | show | read | when | repeat | "break" ":" | "skip" ":" */
static Stmt *parse_statement(Parser *parser)
{
    switch (current(parser)->kind) {
    case TOK_MAKE:      return parse_make(parser);
    case TOK_SET:       return parse_set(parser);
    case TOK_SHOW:      return parse_show(parser);
    case TOK_READ:      return parse_read(parser);
    case TOK_WHEN:      return parse_when(parser);
    case TOK_REPEAT:    return parse_repeat(parser);
    case TOK_BREAK:     return parse_loop_control(parser, STMT_BREAK);
    case TOK_SKIP:      return parse_loop_control(parser, STMT_SKIP);
    case TOK_OTHERWISE:
        report_stray_otherwise(parser);
        return NULL;
    case TOK_IDENTIFIER:
        /* Probably `age = 5:`, which is how many other languages assign. */
        error_at(ERROR_SYNTAX, current(parser)->loc,
                 "expected a statement, found '%s'; to change a variable, write 'set %s = ...:'",
                 current(parser)->lexeme, current(parser)->lexeme);
        return NULL;
    default:
        error_expected(parser,
                       "a statement (make, set, show, read, when, repeat, break or skip)");
        return NULL;
    }
}

/* program = { statement } EOF */
Program *parse_program(const TokenList *tokens)
{
    Program *program = program_new();

    /* The contract promises a final EOF token; without any tokens there is nothing to parse. */
    if (tokens->count == 0) return program;

    Parser parser = { tokens, 0 };
    while (!check(&parser, TOK_EOF)) {
        Stmt *stmt = parse_statement(&parser);
        if (!stmt) {
            program_free(program);
            return NULL;
        }
        block_push(&program->statements, stmt);
    }
    return program;
}
