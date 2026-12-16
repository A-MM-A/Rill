# Compiler design

This file describes how the compiler in `compiler/` is built: the stages, the contract between them, and the exact formats each stage produces. [`../language.md`](../language.md) says *what* Rill means; this file says *how* the compiler implements it. If the two disagree, `language.md` wins. Fix this file.

## Pipeline

```text
 source text ──► lexer ──► TokenList ──► parser ──► AST ──► semantic ──► checked AST ──► codegen ──► .c file
                                                                                                        │
                       terminal ◄── run ◄── executable ◄── C compiler (cc/gcc/clang) ◄─────────────────┘
```

| Command | Stages run |
| --- | --- |
| `rill tokens f.rill` | lexer, then print tokens |
| `rill ast f.rill` | lexer, parser, then print AST |
| `rill compile f.rill` | lexer, parser, semantic, codegen, C compiler, run |
| `rill compile f.rill --show-all` | every stage, printing what each produces: tokens, AST, type-checked AST and symbol table, three-address code, optimised three-address code, C code; then run |
| `rill compile f.rill --show-2,4` | every stage, printing only the chosen ones (here 2 and 4); then run |

The driver (`driver/driver.c`, and `driver/show_all.c` for `--show-all`) is the only place that knows this order. A stage never calls another stage.

## Modules

Every module has a header (`.h`) that is its contract. Other modules use only what the header declares. Helper functions inside a `.c` file are `static`. A module may add more files in its own folder (e.g. `semantic/scope.c`).

| Folder | Files | Job | Status |
| --- | --- | --- | --- |
| `main.c` | | Calls `cli_run` | done |
| `cli/` | `cli.c/.h` | Reads the command line, dispatches to the driver | done |
| `driver/` | `driver.c/.h`, `show_all.c`, `driver_internal.h` | Runs the stages in order; decides build paths; `--show-all` output | done |
| `utils/` | `errors`, `memory`, `files` | Error reporting, allocation, file and path helpers | done |
| `toolchain/` | `toolchain.c/.h` | Finds the C compiler, compiles generated C, runs the result | done |
| `runtime/` | `rill_runtime.h` | Helpers that the **generated** C program uses (printing, input, checked arithmetic) | done |
| `lexer/` | `token.h`, `lexer.h`, `lexer.c`, `token.c` | Source text → tokens | done |
| `ast/` | `ast.h`, `ast.c`, `ast_print.c` | Tree node types, constructors, printing | done |
| `parser/` | `parser.h`, `parser.c` | Tokens → AST (recursive descent) | done |
| `semantic/` | `semantic.h`, `semantic.c`, `scope.c/.h` | Scopes, types, initialisation, loop rules | done |
| `codegen/` | `codegen.h`, `codegen.c` | Checked AST → C source | done |
| `ir/` | `ir.h`, `ir.c`, `optimize.c` | Checked AST → three-address code, and its peephole optimiser (only for `--show-all`) | done |

## Conventions

- **C11**, standard library only, no compiler extensions. `make` must build with **no warnings** (`-Wall -Wextra -pedantic`).
- Includes are written from the `compiler/` folder: `#include "lexer/lexer.h"`.
- Allocate with `xmalloc` / `xrealloc` / `xstrdup` (`utils/memory.h`). They never return NULL.
- **Ownership:** whoever creates a value frees it. AST nodes own their children and strings. The AST never points into the source text or tokens.
- **Errors:** report with `error_at(kind, loc, ...)` from `utils/errors.h`. Messages are lowercase, have no trailing period, and say what is wrong in words a beginner understands: `'score' has not been declared`, not `undeclared identifier`.
  - Lexer and parser **stop at the first error** and return failure.
  - Semantic analysis **reports every error** it finds. An expression whose type could not be worked out gets `TYPE_UNKNOWN`, and nothing else complains about it, which avoids a flood of follow-on errors.
- **Positions:** a token's `loc` is its first character. A statement's `loc` is its first keyword. A binary or unary expression's `loc` is its **operator** token, and a literal's or variable's is its own token. Errors point at the most specific node.
- Keep the code readable for a student: small functions, comments that explain *why*, no macro tricks.

## Lexer

Contract: `lexer/lexer.h`. Token kinds: `lexer/token.h`.

- Skip spaces, tabs, `\r`, `\n`, `// ...` comments, and `/* ... */` comments (not nested).
- Track line and column. Both start at 1; a tab counts as one column.
- Identifiers: `[A-Za-z_][A-Za-z0-9_]*`. If the word is one of the keywords in language.md section 12, emit that keyword's kind instead.
- Numbers: `digits` → `TOK_NUMBER_LITERAL`, `digits.digits` → `TOK_DECIMAL_LITERAL`. A number cannot start with `-` (that is the `TOK_MINUS` operator). Errors: out of range (`strtoll`/`ERANGE`), `5.` (no digits after the point), a letter straight after a number (`12abc`).
- Text: `"..."` on one line with escapes `\" \\ \n \t`. `value.text` holds the decoded text; `lexeme` holds the raw source including the quotes. Errors: end of line or file before the closing quote, an unknown escape.
- Two-character operators first: `==`, `!=`, `<=`, `>=`. A lone `!` is an error.
- Any other character is an error: `unexpected character '#'`.
- An unterminated `/*` is an error reported at the position of the `/*`.

### `rill tokens` output

A header line, then one line per token, including the final `EOF`:

```c
fprintf(out, "%-9s %-17s %s\n", "POSITION", "KIND", "LEXEME");
fprintf(out, "%-9s %-17s %s\n", position, token_kind_name(kind), lexeme);  /* position = "line:col" */
fprintf(out, "%-9s %s\n", position, "EOF");                                 /* EOF: no lexeme column */
```

```text
POSITION  KIND              LEXEME
1:1       MAKE              make
1:6       NUMBER            number
1:13      IDENTIFIER        age
1:17      ASSIGN            =
1:19      NUMBER_LITERAL    20
1:21      COLON             :
2:1       EOF
```

`token_kind_name` returns the enum name without `TOK_`.

## Parser

Contract: `parser/parser.h`. Recursive descent: one function per grammar rule below.

```ebnf
program        = { statement } EOF ;
statement      = make | set | show | read | when | repeat | "break" ":" | "skip" ":" ;
make           = "make" type IDENTIFIER [ "=" expression ] ":" ;
set            = "set" IDENTIFIER "=" expression ":" ;
show           = "show" "(" expression ")" ":" ;
read           = "read" IDENTIFIER ":" ;
when           = "when" "(" expression ")" block
                 { "otherwise" "when" "(" expression ")" block }
                 [ "otherwise" block ]
                 ":" ;
repeat         = "repeat" "(" ( "when" expression | expression "as" IDENTIFIER ) ")" block ":" ;
block          = "{" { statement } "}" ;
type           = "number" | "decimal" | "text" | "flag" ;

expression     = or ;
or             = and { "or" and } ;
and            = not { "and" not } ;
not            = "not" not | comparison ;
comparison     = additive { ( "==" | "!=" | "<" | ">" | "<=" | ">=" ) additive } ;
additive       = multiplicative { ( "+" | "-" ) multiplicative } ;
multiplicative = unary { ( "*" | "/" | "%" ) unary } ;
unary          = "-" unary | primary ;
primary        = NUMBER_LITERAL | DECIMAL_LITERAL | TEXT_LITERAL | "true" | "false"
               | IDENTIFIER | "(" expression ")" ;
```

- All binary operators are left-associative. `a < b < c` parses as `(a < b) < c`, and semantic analysis then rejects it as a type error.
- `repeat (`: if the next token is `when`, it is the condition form. Otherwise it is the count form.
- Syntax error messages name what was expected and what was found: `expected ':' at the end of the statement, found 'show'`, `expected '}' to close the block started on line 4`.
- The parser does **not** check types or names. That is semantic analysis.

### `rill ast` output

One node per line, indented two spaces per level:

```text
Program
  Make number age
    Number 20
  Make text name
  Set age
    Binary +
      Variable age
      Number 1
  Read name
  Show
    Binary +
      Text "Age: "
      Variable age
  When
    Branch
      Binary >=
        Variable age
        Number 18
      Body
        Show
          Text "Adult"
    Otherwise
      Show
        Text "Minor"
  RepeatWhile
    Binary <
      Variable count
      Number 5
    Body
      Break
  RepeatCount turns
    Number 5
    Body
      Skip
```

- `Make <type> <name>` has its initial value as a child, if there is one.
- Each `when`/`otherwise when` part is a `Branch` (condition, then `Body`). An `Otherwise` node holds the final block's statements directly.
- `Number 42`, `Decimal 3.14` (same format as `show`: `10.0`, not `10`), `Text "..."` (with the escapes written back), `Flag true`, `Variable x`, `Unary -`, `Unary not`, `Binary <op>` (e.g. `Binary +`, `Binary and`).
- An empty block still prints its `Body` line.

## Semantic analysis

Contract: `semantic/semantic.h`. Every rule is in language.md. Checklist:

- [ ] Scopes: a stack of scopes. Each block (`when` branch, `otherwise`, loop body) opens one. The loop counter lives in its loop's scope.
- [ ] Declare before use; no declaring a name that is already visible in any enclosing scope (no shadowing).
- [ ] `make` and `set` types must match, with one exception: a number value may go into a decimal variable (section 2.1). A decimal into a number is an error; say why: `cannot store a decimal in the number 'age': the fractional part would be lost`.
- [ ] Loop counters are read-only (`set` and `read` on them are errors).
- [ ] Initialisation (section 3.5): track which variables definitely have a value. At a `when`, the result is the intersection over all branches, and only counts if there is an `otherwise`. After a loop, use the state from before the loop.
- [ ] Operator typing (section 6). Fill in `Expr.type` for every expression:
  - `+`: if either side is text → text. Otherwise both numeric → number if both are number, else decimal.
  - `-` `*`: numeric only → number or decimal as above. `/`: numeric → **always decimal**. `%`: number and number → number.
  - Unary `-`: number or decimal.
  - `== !=`: numeric/numeric, text/text, flag/flag → flag. `< > <= >=`: numeric/numeric → flag.
  - `and` `or`: flag and flag → flag. `not`: flag → flag.
- [ ] Conditions in `when` and `repeat (when ...)` must be flag. A `repeat` count must be number.
- [ ] `break` and `skip` only inside a loop. A `when` inside a loop still counts as inside the loop.
- [ ] Fill in `set.var_type` and `read.var_type`.

## Code generation

Contract: `codegen/codegen.h`. Output is written to `programs/builds/<name>.c` by the driver, which also copies `runtime/rill_runtime.h` next to it, so the generated file compiles on its own (`cc hello.c`) and prints the same as the Rill program.

Students read this C while they are still learning C, so it must look like plain C a beginner would write: C types, the Rill variable names, and `printf`. Runtime helpers (all named `rill_...`) are used **only** where plain C would behave differently from Rill: reading input, `/` and `%` by zero, printing decimals, joining text outside `show`, and a repeat count that is not a plain number.

```c
/* Generated by the Rill compiler. Do not edit: change the .rill file instead. */
#include "rill_runtime.h"  /* also includes stdio.h, stdbool.h and string.h */

int main(void)
{
    long long age = 20;
    printf("Age: %lld\n", age);
    return 0;
}
```

| Rill | C |
| --- | --- |
| `number`, `decimal`, `text`, `flag` | `long long`, `double`, `char *`, `bool` |
| variable `age` | `age`. A name C cannot use (a C keyword, `main`, `printf`, `strcmp`, a macro such as `EOF` or `errno`, a name starting with `_`, `E` + capital or digit, or `rill_`) becomes `rill_var_NAME` |
| `make number x:` | `long long x = 0;` (defaults: `0.0`, `""`, `false`) |
| `make number x = e:` / `set x = e:` | `long long x = E;` / `x = E;` (a number stored in a decimal needs no cast: C converts it) |
| `show (e):` | one `printf`. The value is split into the pieces a chain of text `+` joins. Literal pieces go straight into the format string (written the way Rill shows them; `%` becomes `%%`); other pieces become `%lld` (number), `%s` with `rill_decimal_to_text(E)` (decimal), `%s` with `C ? "true" : "false"` (flag), or `%s` (text). The format ends with `\n` |
| `read x:` | `x = rill_read_number(LINE);` (or `_decimal`, `_text`, `_flag`) |
| `when / otherwise when / otherwise` | `if (...) { } else if (...) { } else { }` |
| `repeat (when c) { }:` | `while (C) { }` |
| `repeat (5 as i) { }:` (count is a non-negative number literal) | `for (long long i = 1; i <= 5; i++) { }` |
| `repeat (n as i) { }:` (any other count) | `long long rill_count_1 = rill_repeat_count(N, LINE);` then `for (long long i = 1; i <= rill_count_1; i++) { }` (number each such loop: `_1`, `_2`, ...) |
| `break:` / `skip:` | `break;` / `continue;` |

Parentheses are written where C's precedence needs them (`(a + b) * c`, `a - (b - c)`), not otherwise (`a + b + c`). A few more are kept for clarity and to avoid C compiler warnings: `&&` inside `\|\|`, a comparison inside a comparison, the operand of unary `-` or `!` unless it is a plain name or non-negative literal, and the condition of `? :`.

| Expression | C |
| --- | --- |
| number literal | `42`. Written `42LL` inside arithmetic with no variables (`2000000000LL * 3LL`, which would overflow an `int`) and in a `%lld` printf argument |
| decimal literal | the shortest of `%.15g`, `%.16g`, `%.17g` that reads back as the same double, with `.0` added if it has no `.` or `e` |
| text literal | C string literal; escape `"` `\` newline, tab, other control characters (`\ooo`), and `?` after `?` (trigraphs) |
| `true` / `false` | `true` / `false` |
| `-e` / `not e` | `-E` / `!E` |
| `+ - *` on numbers/decimals | `L op R` (C converts number to decimal automatically) |
| `and` / `or` | `L && R` / `L \|\| R` (C's `&&` and `\|\|` skip the right side, as Rill requires) |
| `+` with text (outside `show`) | `rill_concat(TEXT(l), TEXT(r))` where TEXT is `rill_number_to_text(E)`, `rill_decimal_to_text(E)`, `(C ? "true" : "false")`, or just `E` for text |
| `/` | `rill_divide(L, R, LINE)` |
| `%` | `rill_remainder(L, R, LINE)` |
| numeric or flag comparison | `L op R` |
| text `==` / `!=` | `strcmp(L, R) == 0` / `strcmp(L, R) != 0` |

`LINE` is the source line of the operator (or of the statement, for `read` and `repeat`), so runtime errors can say where they happened.

If code generation needs a new runtime helper, add it to `runtime/rill_runtime.h` as a `static inline` function, and use it only where plain C cannot do the same thing.

## `--show-all` and `--show-N`

`rill compile f.rill --show-all` is for showing the compiler working, stage by stage. It prints six numbered sections, then the program's output and its exit code:

1. **Lexical analysis**: the `rill tokens` table and the token count.
2. **Syntax analysis**: the `rill ast` tree.
3. **Semantic analysis**: the type-checked syntax tree (below), then a symbol table (name, type, variable or loop counter, scope, position).
4. **Intermediate code generation**: three-address code (`ir/ir.c`), then the same instructions as quadruples.
5. **Code optimisation**: every change `ir_optimize` (`ir/optimize.c`) made, step by step (the instruction before, after, and why the change is allowed), then the optimised three-address code and a count of each technique. If stage 4 is not shown, the code before optimisation is printed first.
6. **Target code**: the generated C file, then the C compiler builds it.

If a stage reports errors, they appear in that stage's section and the later stages are skipped.

The type-checked syntax tree (`ast_print_typed`) is the `rill ast` tree with `:Type` after every expression, read from `Expr.type`:

```text
Program
  Make number count
    Number 10           :Number
  Make decimal rate
    Decimal 2.5         :Decimal
  Make decimal total
    Binary +            :Decimal
      Variable count    :Number
      Binary *          :Decimal
        Variable rate   :Decimal
        Number 60       :Number
```

- Statements, `Body`, `Branch` and `Otherwise` have no type, so nothing is added to them.
- Each expression shows its own type. A number used with a decimal is still `:Number`; its parent shows the `:Decimal` result.
- The types line up three spaces after the longest expression line. Lines over 48 characters don't count, so one long text cannot push the column off the screen; their type simply follows after three spaces.

To print only some sections, name them: `--show-3`, `--show-1,4,6` or `--show-146` (digits 1 to 6, each at most once), or repeat the option (`--show-1 --show-4`). Every stage still runs, because each needs the one before it; only the chosen ones are printed. The program's output and exit code are always printed. If a hidden stage fails, its errors are still shown, and the message names the stage: `Compilation failed at stage 3 (SEMANTIC ANALYSIS)`. The CLI turns the options into a set of stages (`DRIVER_STAGE(n)` in `driver/driver.h`) and calls `driver_show_stages`.

The three-address code is for display only. C is still generated from the checked AST, so the intermediate code cannot change what a program does.

Three-address code: one operation per line, temporaries `t1, t2, ...`, labels `L1, L2, ...`:

| Rill | Three-address code |
| --- | --- |
| `make number x = a + b * c:` | `t1 = b * c`, `t2 = a + t1`, `x = t2` |
| a number used as a decimal | `t1 = int_to_float(price)` |
| `show (e):` / `read x:` | `print t1` / `read x` |
| `when (c) { } otherwise { }:` | `ifFalse c goto L2`, then-block, `goto L1`, `L2:`, otherwise-block, `L1:` |
| `repeat (when c) { }:` | `L1:`, `ifFalse c goto L2`, block, `goto L1`, `L2:` |
| `repeat (n as i) { }:` | `i = 1`, `L1:`, `t = i <= n`, `ifFalse t goto L3`, block, `L2:`, `i = i + 1`, `goto L1`, `L3:` |
| `a and b` / `a or b` | `t = a`, `ifFalse t goto L` (`if t goto L` for `or`), `t = b`, `L:` |
| `break:` / `skip:` | `goto` the loop's end / next-turn label |

The optimiser repeats these passes until none changes anything: constant folding (`2 * 3` → `6`), constant propagation, algebraic simplification (`x + 0`, `x * 1` → `x`, numbers only), strength reduction (`x * 2` → `x + x`), redundant copy removal (`t1 = a + b; x = t1` → `x = a + b`), jump simplification, unused label removal, and unreachable code removal. It never folds an operation that would fail or overflow at run time (`10 % 0`, `/` by zero). Each change is recorded in an `IrChangeLog` (technique, before, after, why) for stage 5 to print.

## Tests

See [`../tests/run_tests.sh`](../tests/run_tests.sh). Run all tests with `make test`.

- `tests/run/NAME.rill`: must compile and run successfully. Its output must equal `NAME.out`. Optional `NAME.in` is fed to the program's input.
- `tests/errors/NAME.rill`: must **fail** (compile error or runtime error). Every line of `NAME.err` must appear somewhere in the error output. Optional `NAME.in` as above.
- `tests/show_all/NAME.rill`: run with `compile --show-all`, or with the options in `NAME.args` if there is one (e.g. `--show-2,5`). Every line of `NAME.expect` must appear in the output (stdout and stderr together), except lines starting with `!`, which must **not** appear. The exit status must equal the number in `NAME.status`, or 0 if there is no such file.

Each new feature or bug fix comes with a test.
