# Rill Language Specification

**Version:** 1.0 (initial language specification)  
**File extension:** `.rill`  
**Implementation language:** C  
**Paradigm:** Statically typed, imperative

Rill is a small, English-oriented programming language designed to be readable, consistent, and straightforward to learn. Its syntax uses short keywords such as `make`, `set`, `show`, `when`, and `repeat`.

This document defines the language itself: its types, syntax, operators, statements, scope rules, and program behaviour. Compiler architecture and development goals belong in `README.md`.

> **Scope of this version:** Rill 1.0 does not include user-defined functions, arrays, classes, structures, pointers, or modules. These may be considered for later versions.

---

## 1. Design principles

Rill follows these principles:

1. **Readable syntax:** Prefer short, meaningful English keywords.
2. **Consistency:** Statements end with `:` and code blocks use `{` and `}`.
3. **Static typing:** Types are checked before a program is executed.
4. **Explicit declarations:** Variables are declared with `make`.
5. **Explicit assignment:** Existing variables are updated with `set`.
6. **Small core:** Include only the features needed for a useful first version.

Rill is case-sensitive. For example, `age`, `Age`, and `AGE` are different identifiers.

## 2. Data types

Rill 1.0 supports four primitive data types.

| Type | Description | Example values |
| --- | --- | --- |
| `number` | Whole numbers (integers) | `0`, `12`, `-5` |
| `decimal` | Numbers with a fractional part | `3.14`, `-0.5`, `10.0` |
| `text` | A sequence of characters | `"Hello"`, `"Rill"` |
| `flag` | A Boolean value | `true`, `false` |

A variable has one declared type. Its type cannot change after declaration.

### 2.1 Type compatibility

- A `number` value can be assigned to a `number` variable.
- A `decimal` value can be assigned to a `decimal` variable.
- A `text` value can be assigned to a `text` variable.
- A `flag` value can be assigned to a `flag` variable.
- A `number` value can also be assigned to a `decimal` variable; it becomes the same value with a fractional part of zero (`10` becomes `10.0`).
- A `decimal` value cannot be assigned to a `number` variable, because that could lose the fractional part.
- A value of one type cannot be assigned to an incompatible type.

Examples:

```rill
make number age = 20:
make decimal temperature = 28.35:
make text name = "Assad":
make flag isActive = true:

set age = 21:                 // Valid
set age = "twenty":           // Type error
set temperature = 30.5:       // Valid
set temperature = 30:         // Valid: becomes 30.0
set age = 20.5:               // Type error: a decimal cannot go into a number
```

Rill 1.0 does not provide explicit type-conversion functions yet.

## 3. Identifiers and variables

An identifier is the name used for a variable.

### 3.1 Identifier rules

- An identifier must begin with a letter (`A-Z` or `a-z`) or underscore (`_`).
- After the first character, it may contain letters, digits, and underscores.
- Identifiers cannot contain spaces.
- Identifiers are case-sensitive.
- Reserved keywords cannot be used as identifiers.

Examples of valid identifiers:

```text
age
studentName
total_marks
value2
_isReady
```

Examples of invalid identifiers:

```text
2value       // Starts with a digit
student name // Contains a space
make         // Reserved keyword
```

### 3.2 Declaring a variable

Use `make`, followed by the data type and variable name.

```rill
make number age:
make text name:
make decimal temperature:
make flag isActive:
```

A declaration may include an initial value:

```rill
make number age = 20:
make text name = "Assad":
make decimal temperature = 28.35:
make flag isActive = true:
```

A declaration without an initial value creates an **uninitialized variable**. It must be assigned a value before it is read or used in an expression.

### 3.3 Assigning a value

Use `set` followed by the variable name, `=`, and the new value.

```rill
make number score = 50:

set score = 75:
set score = score + 5:
```

The variable must already be declared, and the assigned value must have a compatible type.

### 3.4 Declaration rules

- A variable must be declared before it is used.
- A variable cannot be declared while another variable with the same name is still visible. This includes variables of enclosing blocks: an inner block cannot hide (shadow) an outer variable.
- A variable's type is fixed at declaration.
- Reading an uninitialized variable is an error (see 3.5).
- Variables declared inside a block are local to that block and its nested blocks. When the block ends, its variables disappear and their names can be declared again.

```rill
make number x = 1:

when (x > 0) {
    make number x = 2:     // Error: x is already declared
    make number y = 3:     // Valid: y exists only inside this block
}:

make number y = 4:         // Valid: the inner y no longer exists
```

### 3.5 Initialization rule

The compiler checks, before the program runs, that every variable has a value before it is read. A variable gets a value from an initial value in `make`, from `set`, or from `read`. To keep the rule simple and predictable:

- Statements are followed from top to bottom.
- After a `when` statement, a variable counts as having a value only if **every** branch gives it one, including a final `otherwise` branch. Without an `otherwise`, the variable might be skipped, so it does not count.
- Assignments inside a loop do not count after the loop ends, because the loop might run zero times.

```rill
make number total:

when (marks >= 50) {
    set total = 1:
}
otherwise {
    set total = 0:
}:

show (total):              // Valid: both branches set total

make number bonus:
when (marks >= 90) {
    set bonus = 10:
}:
show (bonus):              // Error: bonus may not have a value
```

## 4. Literals

A literal is a value written directly in source code.

| Literal type | Examples |
| --- | --- |
| Integer | `0`, `42`, `-7` |
| Decimal | `2.5`, `0.75`, `10.0` |
| Text | `"Hello world"` |
| Boolean | `true`, `false` |

A negative value such as `-7` is written with the unary minus operator (section 6.4) applied to `7`, so `make number x = -7:` works as expected.

Literal rules:

- A `number` is a 64-bit signed integer, from `-9223372036854775808` to `9223372036854775807`. A number literal too large for this range is a lexical error.
- A `decimal` literal needs digits on both sides of the point: `2.5` and `0.5` are valid; `.5` and `5.` are not.
- A number written without a point is always a `number`: `10` is a `number`, `10.0` is a `decimal`.

Text literals use double quotes. A text literal cannot continue onto another line in Rill 1.0.

The language supports these escape sequences inside text literals:

| Escape | Meaning |
| --- | --- |
| `\"` | Double quote |
| `\\` | Backslash |
| `\n` | New line |
| `\t` | Tab |

Example:

```rill
show ("She said: \"Hello!\""):
show ("First line\nSecond line"):
```

## 5. Statements and punctuation

Every simple statement must end with a colon (`:`).

Examples:

```rill
make number age = 20:
set age = 21:
show (age):
read age:
```

A block is enclosed in curly braces (`{` and `}`). The statement that introduces the block does not end with a colon; the complete block statement ends with `}:`.

Example:

```rill
when (age >= 18) {
    show ("Adult"):
}:
```

Blank lines and indentation may be used for readability. Indentation does not determine program meaning.

## 6. Operators and expressions

An expression is a combination of literals, variables, operators, and parentheses that produces a value.

### 6.1 Arithmetic operators

| Operator | Operation | Example |
| --- | --- | --- |
| `+` | Addition | `a + b` |
| `-` | Subtraction | `a - b` |
| `*` | Multiplication | `a * b` |
| `/` | Division | `a / b` |
| `%` | Remainder (modulus) | `a % b` |

Arithmetic rules:

- Arithmetic operators require numeric operands (`number` or `decimal`).
- Operations on two `number` values produce a `number`, except division, which produces a `decimal`.
- If either operand is `decimal`, arithmetic produces a `decimal`.
- `%` is only supported for two `number` operands and produces a `number`.
- Division or remainder by zero causes a runtime error.
- Rill does not silently convert a `decimal` result to `number`.

Examples:

```rill
make number a = 10:
make number b = 3:
make number sum = a + b:
make decimal result = a / b:
make number remainder = a % b:
```

### 6.2 Comparison operators

| Operator | Meaning |
| --- | --- |
| `==` | Equal to |
| `!=` | Not equal to |
| `<` | Less than |
| `>` | Greater than |
| `<=` | Less than or equal to |
| `>=` | Greater than or equal to |

Comparison rules:

- Numeric values can be compared with other numeric values, including a `number` with a `decimal` (`5 == 5.0` is `true`).
- Text values can be compared with other text values for equality or inequality.
- Flag values can be compared with other flag values for equality or inequality.
- Values of other type combinations cannot be compared (`"5" == 5` is a type error).
- Ordering comparisons (`<`, `>`, `<=`, `>=`) are only supported for numeric values.
- Every comparison produces a `flag`.

Examples:

```rill
make number age = 20:
make flag isAdult = age >= 18:
make flag sameAge = age == 20:
```

### 6.3 Logical operators

| Operator | Meaning | Example |
| --- | --- | --- |
| `and` | `true` when both sides are `true` | `age >= 18 and age < 65` |
| `or` | `true` when at least one side is `true` | `day == "Sat" or day == "Sun"` |
| `not` | Reverses a flag | `not isActive` |

Logical rules:

- The operands of `and`, `or`, and `not` must be `flag` values, and the result is a `flag`.
- `and` and `or` evaluate their right side only when it is needed. In `count != 0 and total / count > 2`, the division is skipped when `count` is `0`.

```rill
make number age = 30:
make flag isWorkingAge = age >= 18 and age < 65:

when (not isWorkingAge) {
    show ("Not of working age"):
}:
```

### 6.4 Operator precedence

Operators are evaluated in the following order, from highest to lowest:

1. Parentheses: `( )`
2. Unary minus: `-value`
3. Multiplication, division, and remainder: `*`, `/`, `%`
4. Addition and subtraction: `+`, `-`
5. Comparisons: `==`, `!=`, `<`, `>`, `<=`, `>=`
6. `not`
7. `and`
8. `or`

Operators at the same precedence level are evaluated from left to right. Because comparisons come before the logical operators, `age >= 18 and age < 65` needs no parentheses, and `not age == 30` means `not (age == 30)`.

Example:

```rill
make number result = (2 + 3) * 4:
```

The result is `20`.

### 6.5 Text concatenation

The `+` operator joins text values.

```rill
make text firstName = "Ada":
make text greeting = "Hello " + firstName:
```

For convenient output, Rill 1.0 also allows a `text` value to be joined with a `number`, `decimal`, or `flag`. The non-text value is converted to its readable text representation for that concatenation.

```rill
make number age = 20:
show ("Age: " + age):
```

This conversion applies to text concatenation; it does not change the declared type of the variable.

The rule is: if at least one operand of `+` is `text`, the result is `text`. Operators are evaluated left to right, so in `1 + 2 + " apples"` the numbers are added first and the result is `"3 apples"`. Two `flag` values cannot be joined with `+`, and neither can a `flag` with a number.

## 7. Input and output

### 7.1 Output with `show`

Use `show` followed by an expression in parentheses. End the statement with `:`.

```rill
show ("Hello, Rill!"):
show (age):
show ("Hello " + name):
show (10 + 20):
```

`show` displays the evaluated value in the console, then moves to a new line. `show` accepts a value of any type. Values are displayed as follows:

| Type | Displayed as | Examples |
| --- | --- | --- |
| `number` | The whole number | `42`, `-7` |
| `decimal` | Up to 15 significant digits, always with a decimal point for whole values | `3.14`, `10.0`, `3.33333333333333` |
| `text` | The text itself, without quotes | `Hello` |
| `flag` | `true` or `false` | `true` |

### 7.2 Input with `read`

Use `read` followed by an already-declared variable name.

```rill
make text name:
show ("Enter your name:"):
read name:
show ("Hello " + name):
```

The input is converted according to the variable's declared type:

- `number`: input must be a valid whole number.
- `decimal`: input must be a valid decimal number.
- `text`: input is accepted as text.
- `flag`: input must be `true` or `false`.

Each `read` takes one whole line of input. For `number`, `decimal`, and `flag`, spaces around the value are ignored; for `text`, the line is kept exactly as typed. A `decimal` variable accepts input written either way (`5` or `5.0`).

Invalid input causes a runtime error, and so does reaching the end of the input. `read` assigns the received value to the variable; it does not declare a new variable. A loop counter cannot be the target of `read`.

## 8. Conditional statements

Rill uses `when` and `otherwise` for conditional execution.

### 8.1 `when`

A `when` statement executes its block when its condition is `true`.

```rill
make number age = 20:

when (age >= 18) {
    show ("You are an adult"):
}:
```

The condition must evaluate to a `flag`. Rill does not treat numbers or text as true or false.

### 8.2 `otherwise`

An `otherwise` block executes when the preceding condition is false.

```rill
make number age = 16:

when (age >= 18) {
    show ("Adult"):
}
otherwise {
    show ("Minor"):
}:
```

### 8.3 `otherwise when`

Use `otherwise when` to test another condition.

```rill
make number marks = 75:

when (marks >= 80) {
    show ("Grade A"):
}
otherwise when (marks >= 60) {
    show ("Grade B"):
}
otherwise when (marks >= 40) {
    show ("Grade C"):
}
otherwise {
    show ("Fail"):
}:
```

Conditions are checked from top to bottom. Only the first matching block executes. The final `otherwise` block is optional.

## 9. Loops

Rill 1.0 supports two forms of repetition, both introduced by `repeat`.

### 9.1 Condition-based loop

Use `repeat (when condition)` to repeat a block while its condition remains true.

```rill
make number count = 0:

repeat (when count < 5) {
    show ("Count is: " + count):
    set count = count + 1:
}:
```

The condition is checked before each iteration. If it is false initially, the block does not execute.

### 9.2 Fixed-count loop

Use `repeat (count as variable)` to repeat a block a fixed number of times.

```rill
repeat (5 as turns) {
    show ("Turn number: " + turns):
}:
```

Rules:

- The repetition count must be a `number` expression. It is evaluated once, before the first iteration.
- The count must not be negative. A negative count is a runtime error.
- The counter starts at `1` and increases by `1` after each iteration.
- A count of `0` executes the block zero times.
- The counter is a `number` variable local to the loop.
- The counter's name must not be the name of a variable that is already visible (section 3.4).
- The counter is read-only inside the loop in Rill 1.0.

### 9.3 Loop control

Rill 1.0 reserves `break` and `skip` as loop-control statements:

- `break:` exits the nearest enclosing loop.
- `skip:` skips the rest of the current iteration and proceeds to the next iteration.

They may only appear inside a loop.

Example:

```rill
make number count = 0:

repeat (when count < 10) {
    set count = count + 1:

    when (count == 3) {
        skip:
    }:

    when (count == 7) {
        break:
    }:

    show (count):
}:
```

## 10. Comments

Comments are ignored by the compiler and are not executed.

### 10.1 Single-line comments

A single-line comment begins with `//` and continues to the end of the line.

```rill
// This is a single-line comment
make number age = 20:
```

### 10.2 Multi-line comments

A multi-line comment begins with `/*` and ends with `*/`.

```rill
/*
This is a multi-line comment.
It can span several lines.
*/
make text name = "Rill":
```

Comments may appear between statements. Rill 1.0 does not support nested multi-line comments.

## 11. Errors

A Rill implementation should report errors with a useful message and, where available, the source line and column.

### 11.1 Lexical errors

Detected while converting source text into tokens. Examples:

- Invalid or unexpected character.
- Unterminated text literal.
- Unterminated multi-line comment.
- Invalid numeric literal.

### 11.2 Syntax errors

Detected when the token sequence does not follow the language grammar. Examples:

- Missing colon after a statement.
- Missing closing parenthesis.
- Missing closing brace.
- Incorrect variable declaration.
- Malformed conditional or loop statement.

### 11.3 Semantic errors

Detected when a syntactically valid program breaks language rules. Examples:

- Use of an undeclared variable.
- Duplicate declaration in the same scope.
- Assignment of an incompatible type.
- Use of an uninitialized variable.
- Non-flag condition in a conditional or loop.
- Invalid operands for an operator.
- `break` or `skip` outside a loop.

### 11.4 Runtime errors

Detected while a program is executing. Examples:

- Division by zero.
- Invalid user input for the target variable type.
- Numeric overflow, if detected by the implementation.

A compiler should stop execution when it encounters an unrecoverable error and should not report successful execution.

Runtime errors stop the program with a message that names the source line, for example:

```text
runtime error (line 12): division by zero
```

## 12. Reserved keywords

The following words are reserved in Rill 1.0 and cannot be used as variable names.

```text
make
set
show
read
when
otherwise
repeat
as
break
skip
and
or
not
true
false
number
text
decimal
flag
```

The compiler may recognise additional words as reserved only when they are introduced by a documented language-version change.

## 13. Program structure

Rill 1.0 is a top-level, statement-based language. A source file contains statements in the order they should execute.

There is no required `main()` function or `start` block in this version.

Example:

```rill
make text name = "Assad":

show ("Welcome to Rill"):
show ("Hello " + name):
```

Statements execute from top to bottom. User-defined functions are not part of Rill 1.0.

## 14. Complete example

The following example demonstrates variable declarations, assignment, output, input, conditions, and both loop forms.

```rill
/*
This is an example of a Rill program.
It demonstrates the basic syntax and structure of the language.
*/

// Variable declarations
make number age:
make text name:
make decimal temperature:
make flag isActive:

// Assign values
set age = 20:
set name = "Hello world!":
set temperature = 28.35:
set isActive = true:

// Declare and initialize
make number age2 = 34:
make text name2 = "Hello Dev!":
make decimal temperature2 = 26.35:
make flag isActive2 = false:

// Output
show ("Hi there!"):
show (name):
show ("Hey " + name + "! The temperature is: " + temperature2):

// Input
make text hobby:
show ("What is your hobby?"):
read hobby:
show ("Your hobby is: " + hobby):

// Conditional statements
make number marks = 75:

when (marks >= 80) {
    show ("Grade A"):
}
otherwise when (marks >= 60) {
    show ("Grade B"):
}
otherwise when (marks >= 40) {
    show ("Grade C"):
}
otherwise {
    show ("Fail"):
}:

// Condition-based loop
make number count = 0:

repeat (when count < 5) {
    show ("Count is: " + count):
    set count = count + 1:
}:

// Fixed-count loop
repeat (5 as turns) {
    show ("Turn number: " + turns):
}:
```

## 15. Compact syntax reference

| Purpose | Syntax |
| --- | --- |
| Declare | `make number age:` |
| Declare and initialize | `make number age = 20:` |
| Assign | `set age = 21:` |
| Output | `show (age):` |
| Input | `read age:` |
| Condition | `when (age >= 18) { ... }:` |
| Alternative | `otherwise { ... }` |
| Alternative condition | `otherwise when (age >= 13) { ... }` |
| Condition loop | `repeat (when age < 18) { ... }:` |
| Fixed-count loop | `repeat (5 as turns) { ... }:` |
| Logic | `when (age >= 18 and not isBanned) { ... }:` |
| Exit loop | `break:` |
| Skip iteration | `skip:` |
| Single-line comment | `// comment` |
| Multi-line comment | `/* comment */` |

---

**End of Rill Language Specification — Version 1.0**
