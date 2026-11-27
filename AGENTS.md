# Working on Rill

Instructions for anyone (human or AI agent) changing this project.

## Read first

1. [`language.md`](language.md): what Rill programs mean. **It is the source of truth.**
2. [`compiler/instructions.md`](compiler/instructions.md): how the compiler is built, the module contracts, and the exact output formats.
3. The header (`.h`) of the module you are working on.

## Build and test

```bash
make            # build bin/rillc (warnings are not allowed)
make test       # build, then run every test in tests/
./rill compile programs/hello.rill
```

All commands run from the project root.

## Rules

- **Language changes go into `language.md` first**, then into the compiler and tests. Don't make the compiler accept or reject something the spec doesn't say.
- **Stay inside your module.** Only edit the files of the module you were given, plus new tests. If you need to change a shared header (`lexer/token.h`, `ast/ast.h`, or another module's `.h`), make the smallest change, and say so clearly in your summary, because other people depend on it.
- C11 and the standard library only. `make` must build with no warnings.
- Write code a student can read and explain: small functions, clear names, comments that say *why*.
- Every feature or fix comes with a test in `tests/run/` or `tests/errors/` (format in `compiler/instructions.md`).
- Do not edit files in `programs/builds/`; they are generated.
- Before you finish, run `make test` and report the result honestly, including tests that still fail because another module isn't built yet.
