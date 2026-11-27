#ifndef RILL_RUNTIME_H
#define RILL_RUNTIME_H

/*
 * Rill runtime: helpers used by the C code the Rill compiler generates.
 *
 * Every generated program does  #include "rill_runtime.h"  and the toolchain
 * passes -I compiler/runtime. Everything here is `static`, so there is no
 * separate library to build or link.
 *
 * This file defines what Rill programs print (value formatting) and how they
 * fail (runtime errors). Keep it in sync with language.md sections 7 and 11.4.
 */

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef long long   rill_number;
typedef double      rill_decimal;
typedef const char *rill_text;
typedef bool        rill_flag;

/* ---------- Errors and memory ---------- */

/* Print "runtime error (line N): message" and stop the program with exit status 1. */
static void rill_runtime_error(int line, const char *message)
{
    fflush(stdout);
    fprintf(stderr, "runtime error (line %d): %s\n", line, message);
    exit(1);
}

static void *rill_alloc(size_t size)
{
    void *pointer = malloc(size ? size : 1);
    if (!pointer) {
        fprintf(stderr, "runtime error: out of memory\n");
        exit(1);
    }
    return pointer;
}

/* Text values are never freed: Rill programs are short-lived. */
static char *rill_copy_text(const char *text)
{
    char *copy = rill_alloc(strlen(text) + 1);
    strcpy(copy, text);
    return copy;
}

/* ---------- Converting values to text (show and text concatenation) ---------- */

static rill_text rill_number_to_text(rill_number value)
{
    char buffer[32];
    snprintf(buffer, sizeof buffer, "%lld", value);
    return rill_copy_text(buffer);
}

/* Up to 15 significant digits; whole values keep a ".0" (10.0 prints as "10.0"). */
static rill_text rill_decimal_to_text(rill_decimal value)
{
    char buffer[64];
    snprintf(buffer, sizeof buffer, "%.15g", value);
    if (strspn(buffer, "-0123456789") == strlen(buffer)) strcat(buffer, ".0");
    return rill_copy_text(buffer);
}

static rill_text rill_flag_to_text(rill_flag value)
{
    return value ? "true" : "false";
}

static rill_text rill_concat(rill_text left, rill_text right)
{
    size_t left_length = strlen(left);
    size_t right_length = strlen(right);
    char *result = rill_alloc(left_length + right_length + 1);
    memcpy(result, left, left_length);
    memcpy(result + left_length, right, right_length + 1);
    return result;
}

static rill_flag rill_text_equal(rill_text left, rill_text right)
{
    return strcmp(left, right) == 0;
}

/* ---------- Checked arithmetic ---------- */

static rill_decimal rill_divide(rill_decimal left, rill_decimal right, int line)
{
    if (right == 0.0) rill_runtime_error(line, "division by zero");
    return left / right;
}

static rill_number rill_remainder(rill_number left, rill_number right, int line)
{
    if (right == 0) rill_runtime_error(line, "remainder by zero");
    if (right == -1) return 0;  /* avoids overflow for the smallest number */
    return left % right;
}

/* Validates the count of `repeat (count as counter)`. */
static rill_number rill_repeat_count(rill_number count, int line)
{
    if (count < 0) rill_runtime_error(line, "repeat count cannot be negative");
    return count;
}

/* ---------- Output ---------- */

/* `show`: the generated code converts the value to text first. */
static void rill_show(rill_text value)
{
    fputs(value, stdout);
    fputc('\n', stdout);
}

/* ---------- Input ---------- */

static void rill_invalid_input(int line, const char *input, const char *expected)
{
    char message[200];
    snprintf(message, sizeof message, "invalid input \"%.60s\": expected %s", input, expected);
    rill_runtime_error(line, message);
}

/* One whole line of input, without the line ending. */
static char *rill_read_line(int line)
{
    fflush(stdout);
    size_t capacity = 64;
    size_t length = 0;
    char *buffer = rill_alloc(capacity);
    int c;
    while ((c = getchar()) != EOF && c != '\n') {
        if (length + 1 >= capacity) {
            capacity *= 2;
            char *bigger = realloc(buffer, capacity);
            if (!bigger) rill_runtime_error(line, "out of memory");
            buffer = bigger;
        }
        buffer[length++] = (char)c;
    }
    if (c == EOF && length == 0) rill_runtime_error(line, "no input left to read");
    if (length > 0 && buffer[length - 1] == '\r') length--;
    buffer[length] = '\0';
    return buffer;
}

/* Remove spaces and tabs around a value typed for number, decimal or flag. */
static char *rill_trim(char *text)
{
    while (*text == ' ' || *text == '\t') text++;
    size_t length = strlen(text);
    while (length > 0 && (text[length - 1] == ' ' || text[length - 1] == '\t')) length--;
    text[length] = '\0';
    return text;
}

static rill_text rill_read_text(int line)
{
    return rill_read_line(line);
}

static rill_number rill_read_number(int line)
{
    char *input = rill_trim(rill_read_line(line));
    const char *p = input;
    if (*p == '-' || *p == '+') p++;
    if (*p == '\0' || strspn(p, "0123456789") != strlen(p)) rill_invalid_input(line, input, "a whole number");

    errno = 0;
    rill_number value = strtoll(input, NULL, 10);
    if (errno == ERANGE) rill_invalid_input(line, input, "a whole number that is not so large");
    return value;
}

static rill_decimal rill_read_decimal(int line)
{
    char *input = rill_trim(rill_read_line(line));
    const char *p = input;
    if (*p == '-' || *p == '+') p++;
    size_t whole = strspn(p, "0123456789");
    size_t fraction = 0;
    if (p[whole] == '.') fraction = strspn(p + whole + 1, "0123456789");
    size_t used = whole + (p[whole] == '.' ? 1 + fraction : 0);
    if (whole == 0 || (p[whole] == '.' && fraction == 0) || p[used] != '\0') {
        rill_invalid_input(line, input, "a decimal number such as 2.5");
    }
    return strtod(input, NULL);
}

static rill_flag rill_read_flag(int line)
{
    char *input = rill_trim(rill_read_line(line));
    if (strcmp(input, "true") == 0) return true;
    if (strcmp(input, "false") == 0) return false;
    rill_invalid_input(line, input, "true or false");
    return false;
}

#endif
