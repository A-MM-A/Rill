/*
 * Parser: recursive descent over the TokenList, building the AST.
 * Contract: parser/parser.h. Grammar: compiler/instructions.md.
 *
 * TODO(parser): replace this stub.
 */
#include "parser/parser.h"
#include "utils/errors.h"

#include <stddef.h>

Program *parse_program(const TokenList *tokens)
{
    (void)tokens;
    error_general("the parser is not implemented yet");
    return NULL;
}
