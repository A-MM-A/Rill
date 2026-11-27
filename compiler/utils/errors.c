#include "utils/errors.h"

#include <stdarg.h>
#include <stdio.h>

static const char *current_file = "<input>";
static int error_count = 0;

static const char *kind_label(ErrorKind kind)
{
    switch (kind) {
    case ERROR_LEXICAL:  return "lexical error";
    case ERROR_SYNTAX:   return "syntax error";
    case ERROR_SEMANTIC: return "semantic error";
    }
    return "error";
}

void errors_reset(const char *filename)
{
    current_file = filename;
    error_count = 0;
}

void error_at(ErrorKind kind, SourceLoc loc, const char *format, ...)
{
    va_list args;

    fprintf(stderr, "%s:%d:%d: %s: ", current_file, loc.line, loc.column, kind_label(kind));
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
    error_count++;
}

void error_general(const char *format, ...)
{
    va_list args;

    fprintf(stderr, "rill: error: ");
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
    error_count++;
}

int errors_count(void)
{
    return error_count;
}
