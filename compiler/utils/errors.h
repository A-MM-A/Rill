#ifndef RILL_ERRORS_H
#define RILL_ERRORS_H

/*
 * Error reporting shared by every compiler stage.
 *
 * Messages go to stderr in one consistent format:
 *     programs/hello.rill:3:14: syntax error: expected ':' after statement
 */

#if defined(__GNUC__) || defined(__clang__)
#define RILL_PRINTF(fmt_index, args_index) __attribute__((format(printf, fmt_index, args_index)))
#else
#define RILL_PRINTF(fmt_index, args_index)
#endif

/* A position in a Rill source file. Lines and columns start at 1. */
typedef struct {
    int line;
    int column;
} SourceLoc;

typedef enum {
    ERROR_LEXICAL,
    ERROR_SYNTAX,
    ERROR_SEMANTIC,
} ErrorKind;

/* Start reporting errors for a new source file and reset the error count. */
void errors_reset(const char *filename);

/* Report an error at a position in the current source file. */
void error_at(ErrorKind kind, SourceLoc loc, const char *format, ...) RILL_PRINTF(3, 4);

/* Report an error that has no source position (bad command, missing file, ...). */
void error_general(const char *format, ...) RILL_PRINTF(1, 2);

/* Number of errors reported since the last errors_reset(). */
int errors_count(void);

#endif
