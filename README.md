# Rill

Rill is a small, statically typed, imperative programming language, together with a compiler that translates Rill programs into C.

The goal of this project is to design a language with clear, beginner-friendly syntax and build its compiler in C. The compiler takes a `.rill` source file, checks it, generates equivalent C source code, compiles that C code with the system's C compiler, and runs the result.

- [`language.md`](./language.md) defines the language: how to write Rill programs.
- [`compiler/instructions.md`](./compiler/instructions.md) describes how the compiler is built inside.
- This README explains how to use the project.

## Quick start

```bash
cd Rill
./rill compile programs/hello.rill
```

```text
Hello, Rill!
```

There is nothing to install. The first time you run `./rill`, it builds the compiler (a few seconds) and then runs your command. After that it rebuilds only when the compiler's source code changes.

### Requirements

- A **C compiler**: `cc`, `gcc` or `clang`. Rill turns your program into C, so a C compiler is needed to build and run it. Most Linux and macOS systems already have one. If not, install `gcc` (Linux), or run `xcode-select --install` (macOS).
- A **POSIX shell** (`sh`), which every Linux and macOS system has. Windows does not need one: see [Windows](#windows).
- `make` is optional. `./rill` uses it if it is there.

To use a specific C compiler, set `CC`, for example `CC=clang ./rill compile programs/hello.rill`.

### Windows

In PowerShell or Command Prompt, use `rill.cmd`, which does the same job as `./rill`:

```powershell
.\rill.cmd compile programs\demo.rill
```

It needs a C compiler. If you don't have one, install gcc, then close and reopen the terminal (and VS Code):

```powershell
winget install BrechtSanders.WinLibs.POSIX.UCRT
```

In WSL, use `./rill` as on Linux.

### Typing `rill` instead of `./rill`

`./rill` works from the project folder. To type just `rill` in this terminal session, add the project folder to your `PATH`:

```bash
export PATH="$PWD:$PATH"
rill compile programs/hello.rill
```

## How it works

```text
   hello.rill
       │
       ▼
   ┌────────┐  tokens   ┌────────┐   AST   ┌──────────┐ checked AST ┌─────────┐
   │ Lexer  │ ────────► │ Parser │ ──────► │ Semantic │ ──────────► │ C code  │
   └────────┘           └────────┘         │ analysis │             │generator│
                                           └──────────┘             └─────────┘
                                                                         │
                                                                         ▼
     terminal output ◄── run ◄── programs/builds/hello ◄── cc ◄── programs/builds/hello.c
```

1. The **lexer** turns the source text into tokens (keywords, names, values, operators).
2. The **parser** checks the tokens against Rill's grammar and builds an **Abstract Syntax Tree (AST)**.
3. **Semantic analysis** checks the meaning: declarations, scopes, types, and that variables have values before use.
4. The **C code generator** writes an equivalent C program to `programs/builds/`.
5. The system's **C compiler** builds it, and the program runs in your terminal.

If any stage finds an error, the compiler reports it and stops. Nothing is generated or run.

## Commands

Run commands from the project root. File paths are relative to where you are, or absolute.

| Command | Purpose |
| --- | --- |
| `./rill compile <file>` | Check the program, generate C, compile it, and run it. |
| `./rill compile <file> --show-all` | The same, but print what every compiler stage produces along the way. |
| `./rill compile <file> --show-2,4` | The same, but print only the chosen stages (1 to 6). |
| `./rill tokens <file>` | Show the tokens produced by the lexer. Nothing is generated or run. |
| `./rill ast <file>` | Show the AST produced by the parser. Nothing is generated or run. |
| `./rill help` | Show the commands and how to use them. |

### `compile`

```bash
./rill compile programs/hello.rill
```

Runs every stage, then runs the program. The program's own output goes to the terminal as usual, and `read` statements wait for you to type. The generated C file is kept as `programs/builds/hello.c` so that you can see how Rill was translated.

### `compile --show-all`

```bash
./rill compile programs/demo.rill --show-all
```

Runs the same stages as `compile`, but prints the result of each one in numbered sections:

1. **Lexical analysis**: the tokens.
2. **Syntax analysis**: the AST.
3. **Semantic analysis**: the type-checked syntax tree (the AST with the type of every expression), then the symbol table.
4. **Intermediate code generation**: three-address code and quadruples.
5. **Code optimisation**: each change the optimiser made (before, after, and why), then the optimised three-address code.
6. **Target code**: the generated C code, which is then compiled.

Then it runs the program and shows its exit code. If a stage finds errors, they are shown in that stage and the compiler stops there.

To see only some stages, give their numbers instead of `all`:

```bash
./rill compile programs/demo.rill --show-3        # only the type-checked tree and the symbol table
./rill compile programs/demo.rill --show-4,5      # intermediate code, before and after optimisation
./rill compile programs/demo.rill --show-146      # the same as --show-1,4,6
```

[`programs/stages/`](./programs/stages/) has one short program per stage, for demonstrating it, e.g. `./rill compile programs/stages/2_syntax.rill --show-2`. Each file says which command to run and what to point out, and the first three contain example errors in comments: uncomment one to see the compiler catch it.

### `tokens`

```bash
./rill tokens programs/hello.rill
```

```text
POSITION  KIND              LEXEME
2:1       SHOW              show
2:6       LPAREN            (
2:7       TEXT_LITERAL      "Hello, Rill!"
2:21      RPAREN            )
2:22      COLON             :
3:1       EOF
```

### `ast`

```bash
./rill ast programs/hello.rill
```

```text
Program
  Show
    Text "Hello, Rill!"
```

### Errors

Errors give the file, line and column, and say what went wrong:

```text
programs/hello.rill:3:14: syntax error: expected ':' at the end of the statement, found 'show'
programs/hello.rill:5:7: semantic error: 'score' has not been declared
runtime error (line 8): division by zero
```

Exit status: `0` on success, `1` if the program has errors (or fails while running), `2` if the command itself was wrong.

## Project structure

```text
Rill/
├── rill                  launcher: builds the compiler when needed, then runs it
├── rill.cmd              the same launcher for Windows
├── Makefile              how to build the compiler (bin/rillc) and run tests
├── README.md             this file
├── language.md           the Rill language specification
├── AGENTS.md             rules for anyone changing the project
├── compiler/
│   ├── instructions.md   how the compiler is built: contracts, formats, C mapping
│   ├── main.c            entry point
│   ├── cli/              reads the command line, picks the command
│   ├── driver/           runs the stages in order for each command
│   ├── lexer/            source text → tokens
│   ├── parser/           tokens → AST
│   ├── ast/              AST node types, constructors, printing
│   ├── semantic/         scope, type and rule checks
│   ├── codegen/          AST → C source code
│   ├── ir/               three-address code and its optimiser (for --show-all)
│   ├── toolchain/        finds the C compiler, builds and runs the program
│   ├── runtime/          rill_runtime.h: helpers used by the generated C
│   └── utils/            error reporting, memory and file helpers
├── programs/
│   ├── hello.rill        example programs
│   ├── demo.rill         a short program for `compile --show-all`
│   ├── stages/           one program per compiler stage (1_lexer.rill ... 6_target.rill), with example errors
│   └── builds/           generated C files and executables (created by compile)
└── tests/
    ├── run_tests.sh      runs all tests
    ├── run/              programs that must work, with expected output (.out)
    ├── errors/           programs that must fail, with expected errors (.err)
    └── show_all/         `compile --show-...` runs, with lines the output must (or must not) contain (.expect)
```

Each folder in `compiler/` is one module with a header (`.h`) that is its public interface. Modules talk to each other only through those headers, so each part can be built, read and tested on its own.

## Testing

```bash
make test
```

Every `.rill` file in `tests/run/` is compiled and run, and its output is compared with the matching `.out` file. Every file in `tests/errors/` must fail with the errors listed in its `.err` file. See [`compiler/instructions.md`](./compiler/instructions.md#tests) for details.

## Development approach

The compiler is built stage by stage. Each stage has its own module and contract and can be tested on its own:

1. **Lexer:** recognise the words, names, values, operators and punctuation.
2. **Parser:** check the token sequence against the grammar and build the AST.
3. **Semantic analysis:** check declarations, scopes, types and statement rules.
4. **C code generation:** translate the checked program into C.
5. **Build and run:** compile the C code and run it (`toolchain/`, `runtime/`).
6. **CLI:** `compile`, `tokens`, `ast` and `help` (`cli/`, `driver/`).

Any change to Rill's syntax or behaviour goes into [`language.md`](./language.md) first, then into the compiler and tests.

## Project status

| Part | Status |
| --- | --- |
| CLI, driver, launcher, build | Done |
| Toolchain and runtime | Done |
| Lexer | Done |
| Parser and AST | Done |
| Semantic analysis | Done |
| C code generation | Done |
| Intermediate code and optimisation (`--show-all`) | Done |
| Tests | 68 tests, all passing (`make test`) |
