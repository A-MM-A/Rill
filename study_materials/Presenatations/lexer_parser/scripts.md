# Rill: Lexer & Parser · Presenter Scripts

This is the script for the deck in [`index.html`](index.html). There are five parts, one per presenter. Each part has:

1. **What you are presenting:** a plain explanation of your topic. Read this first, even if you read nothing else.
2. **Words you must know:** short definitions of the terms on your slides.
3. **Slide-by-slide script:** what is on the screen, what to say, and what to click.
4. **Handover:** the sentence that passes to the next presenter.
5. **Questions you might get:** likely questions from the lecturer or class, with answers.

The text in quotes is a guide, not a speech to memorise. Say it in your own words once you understand it.

---

## Before you start (everyone reads this)

### The whole presentation in one minute

A **compiler** translates a program written in one language (the *source*) into another language the computer can run (the *target*). It works in **phases**, one after another. This presentation covers only the **first two phases**:

| Phase | Input | Output | Everyday analogy |
| --- | --- | --- | --- |
| **Lexical analysis** (the *lexer*) | the characters of the file | a list of **tokens** | reading a sentence and picking out the separate words |
| **Syntax analysis** (the *parser*) | the list of tokens | a **syntax tree** | checking that the words form a correct sentence, and diagramming it |

**Rill** is the language our group designed. It is small and English-like:

```rill
make number age = 20:          // declare a variable (make)
set age = 21:                  // change it (set)
show ("Age: " + age):          // print (show)
read age:                      // input (read)
when (age >= 18) {             // if
    show ("Adult"):
}
otherwise {                    // else
    show ("Minor"):
}:
repeat (3 as turn) {           // loop 3 times
    show (turn):
}:
```

Three rules everyone should be able to say without thinking:

- Every statement ends with a **colon `:`** (Rill's version of C's semicolon).
- Blocks use **braces `{ }`**, and a statement that has a block ends with **`}:`**.
- There are **4 types**: `number` (whole numbers), `decimal` (fractions), `text` (strings), `flag` (true/false).

### Driving the deck

- Open `index.html` in Chrome or Firefox and press **F11** for full screen.
- **Click your part in the top bar** (01 to 05) to jump to your first slide.
- **↓, →, Space or PageDown:** next slide. **↑, ← or PageUp:** previous slide. Keys **1–5** jump to a part.
- On the two live-demo slides you can click into the text box and type. **Press Esc** (or click outside the box) before using the arrow keys again, otherwise the keys move the cursor instead of the slide.
- Animations play each time a slide appears. Wait a second for the content to fade in before you start talking about it.

### Timing

Aim for about **4–5 minutes per presenter**, about 22 minutes in total. Part 5 has the most slides; parts 2 and 4 have the fewest.

| Presenter | Part | Slides |
| --- | --- | --- |
| 1 | The Language | 1–4 |
| 2 | Grammar | 5–7 |
| 3 | Lexical Analysis | 8–11 |
| 4 | The Lexer in C | 12–14 |
| 5 | The Parser | 15–19 |

### Shared rules

- **Stay on today's topic: the lexer and the parser.** If someone asks about later phases (type checking, generating code, running programs), say: *"That belongs to the later phases. Today we are presenting the front end, the lexer and the parser."* Don't claim more than what is on the slides.
- If you don't know an answer, say *"Good question, let me hand that to [name], who covers that part"*, or note it and answer at the end. Don't guess.
- Point at the screen when you mention something specific ("this box on the left", "this token here").

### Words everyone should know

| Word | Meaning |
| --- | --- |
| **Token** | One meaningful unit of a program, such as a keyword, a name, a number or an operator. The lexer produces tokens. |
| **Lexeme** | The actual characters that formed a token. In `age = 20`, the lexeme `20` forms a `NUMBER_LITERAL` token. |
| **Pattern** | The rule that says which lexemes belong to a token, usually written as a regular expression. |
| **Grammar** | The set of rules that says which token sequences are valid programs. |
| **Terminal / non-terminal** | Terminals are the tokens themselves. Non-terminals are names for groups of them, such as `statement` or `expression`. |
| **Syntax tree (AST)** | A tree that shows how a program is structured: what is inside what. The parser produces it. |
| **Syntax error** | Tokens in a wrong order, such as a missing `:` or a missing `}`. |
| **Lexical error** | A character or word the lexer cannot turn into a token, such as `#` or `2value`. |

---

## Presenter 1 · The Language (slides 1–4)

### What you are presenting

You open the presentation. Your job is to introduce **Rill**, the language we designed, and to show **where the lexer and parser fit** in a compiler. You are not explaining how anything works in detail; you are setting the scene so the next four presenters make sense.

Three ideas to get across:

1. Rill is a **small, readable, English-like** language with a few strict rules (`:` at the end, `{ }` for blocks, explicit `make` and `set`).
2. It has **four types** and a small set of statements: declare, assign, show, read, when, repeat.
3. A compiler works in **phases**. The first two, the **lexer** and the **parser**, read and understand the source code, and they are what the rest of the presentation is about.

### Words you must know

- **Statically typed:** every variable has a type that is fixed when it is declared, and type mistakes are found before the program runs.
- **Imperative:** the program is a list of commands that run from top to bottom.
- **Keyword (reserved word):** a word with a special meaning that cannot be used as a variable name, such as `make` or `when`. Rill has 19.
- **Phase:** one step of the compiler that turns one form of the program into another.

### Script

#### Slide 1 · Title: "Rill."

**On screen:** the name Rill, a one-line description, the 5-part agenda on the left, a small program `greet.rill` on the right, and four facts at the bottom (Imperative, Statically typed, .rill, C11).

**Say:**
> "Good morning. We are presenting **Rill**, the programming language our group designed for this course, and the first two parts of its compiler: the **lexer** and the **parser**.
>
> Rill is a small, English-oriented language. Look at the program on the right: even without knowing Rill, you can almost read it out loud. *Make* a text called name, *show* a question, *read* the name, and *when* the name is empty show 'Hello, stranger', *otherwise* greet the person.
>
> Rill is imperative, so statements run from top to bottom. It is statically typed, so every variable has a fixed type. Programs are saved in `.rill` files, and the compiler is written in C11.
>
> We have split the presentation into five parts, listed here: the language, its grammar, lexical analysis, how we built the lexer in C, and finally the parser."

**Do:** point at the agenda while reading the five parts, then press ↓.

#### Slide 2 · "Readable by design"

**On screen:** six design principles on the left; the four data types and a syntax table on the right.

**Say:**
> "Rill follows six design principles. *(Point to the cards.)* Short readable keywords. Consistent punctuation: every statement ends with a colon and every block uses braces. Static typing. Explicit declarations: a new variable is always created with `make`. Explicit assignment: an existing variable is only changed with `set`, so you can never create a variable by accident with a typo. And a small core: only what a first version needs.
>
> *(Point to the types.)* There are four types: `number` for whole numbers, `decimal` for numbers with a fractional part, `text` for strings, and `flag` for true or false.
>
> *(Point to the table.)* This table is almost the whole language: declare with `make`, assign with `set`, print with `show`, input with `read`, conditions with `when`, and two kinds of loop with `repeat`, one that runs while a condition is true and one that counts."

#### Slide 3 · "Anatomy of a Rill program"

**On screen:** `grade.rill` on the left; four rules and the 19 keywords on the right.

**Say:**
> "Here is a slightly bigger program that grades a score. Let me point out the rules the compiler has to enforce.
>
> First, **every statement ends with a colon**; it plays the role of the semicolon in C. Second, **blocks use braces**, and a statement that owns a block, like this `when`, closes with a brace followed by a colon. Notice that `otherwise` comes straight after the closing brace, and the colon only appears at the very end of the whole `when` statement.
>
> Third, names are **case-sensitive**: `age`, `Age` and `AGE` are three different variables. Fourth, **comments are ignored**: two slashes for a single line, slash-star for several lines.
>
> Finally, Rill reserves **19 keywords**. They can't be used as variable names, and as you will see, recognising them is one of the lexer's jobs. There is no `main` function: the program just runs from top to bottom."

#### Slide 4 · "Where the lexer and parser fit"

**On screen:** the compiler phases in a row (Lexical and Syntax Analyzer highlighted), one statement travelling through the first two phases, and two cards describing phase 1 and phase 2.

**Say:**
> "A compiler works in phases, like the diagram in our Week 1 notes. The source file goes into the **lexical analyzer**, which produces **tokens**. The tokens go into the **syntax analyzer**, which produces a **syntax tree**. Then come semantic analysis, intermediate code, optimisation and code generation. Today we focus on the two highlighted phases, the front of the compiler that reads and understands the source.
>
> *(Point to the middle strip.)* Here is one statement on its journey. The source text `make number age = 20:` is just characters. The lexer turns it into six tokens: the keyword MAKE, the type NUMBER, an IDENTIFIER `age`, ASSIGN, a NUMBER_LITERAL `20`, and COLON. The parser then turns those tokens into a tree: a *Make* node for a number called `age`, whose child is the value 20.
>
> So the lexer reads characters and produces tokens, and the parser reads tokens and produces a tree. To do that, both of them need precise rules, a **grammar**, which [Presenter 2] will now explain."

### Handover

> "Over to [Presenter 2] for the grammar of Rill."

### Questions you might get

**Q: Why is it called Rill?**
A rill is a small stream. The name fits a small, simple language, and a program flows from top to bottom. *(If the group chose the name for another reason, agree on it beforehand and give that answer.)*

**Q: Why a colon instead of a semicolon?**
It is a design choice for readability: `show ("Hi"):` reads like a short command. The important part is consistency: *every* statement ends with `:`, including statements with a block (`}:`), so there is a single rule to remember.

**Q: Why do you need both `make` and `set`? Python just uses `=`.**
With one keyword for creating and one for changing, a typo can never silently create a new variable. If you write `set scroe = 5:` with a misspelled name, it is an error rather than a new variable.

**Q: What is the difference between `number` and `decimal`?**
`number` holds whole numbers (a 64-bit integer); `decimal` holds numbers with a fractional part, such as `3.14`. Writing `10` gives a number and `10.0` gives a decimal.

**Q: Does Rill have functions or arrays?**
Not in version 1.0. The language is deliberately small; functions and arrays are possible future additions.

**Q: Can you show the compiler running a program?**
*"Today's presentation is about the lexer and the parser, so we show their outputs: the tokens and the syntax tree. You'll see both in parts 4 and 5."*

---

## Presenter 2 · Grammar (slides 5–7)

### What you are presenting

You explain the **rules** that define Rill. A grammar is like the rules of English: which words exist and how they can be combined into sentences. A compiler needs these rules written precisely so a program can follow them.

Rill uses **two levels** of grammar:

- **Regular grammar (words):** describes what a single token looks like, for example "a name is a letter followed by letters, digits or underscores". The **lexer** uses these rules.
- **Context-free grammar (sentences):** describes how tokens combine into statements, for example "a `set` statement is `set`, a name, `=`, an expression and `:`". The **parser** uses these rules. Unlike regular grammars, these can describe **nesting** (blocks inside blocks, brackets inside brackets).

Your last slide shows how the grammar handles **operator precedence**, so that `2 + 3 * 4` means `2 + (3 * 4)` and never `(2 + 3) * 4`.

### Words you must know

- **Chomsky hierarchy:** four types of grammar, from most powerful (Type 0) to most restricted (Type 3). Each type is contained in the one above it.
- **Regular grammar (Type 3):** can be written as regular expressions and recognised by a finite automaton. Good for tokens.
- **Context-free grammar, CFG (Type 2):** every rule has a single non-terminal on the left. Can describe nesting. Good for statements.
- **Production (rule):** a line such as `set = "set" IDENTIFIER "=" expression ":"`, read as "a set statement *is made of* …".
- **G = (N, T, S, P):** the formal definition of a grammar: Non-terminals, Terminals, Start symbol, Productions.
- **EBNF:** the notation we use to write the rules. `{ x }` means repeat x zero or more times, `[ x ]` means x is optional, `|` means "or", and quoted text is a literal token.
- **Precedence:** which operator is grouped first (`*` before `+`).
- **Associativity:** how operators of the same level group. Left-associative means `a - b - c` = `(a - b) - c`.
- **Ambiguous grammar:** a grammar that allows two different parse trees for the same input. Bad for a compiler, because the meaning becomes unclear.

### Script

#### Slide 5 · "Two grammars, two jobs"

**On screen:** nested boxes for the Chomsky hierarchy (Type 2 marked PARSER, Type 3 marked LEXER), and three cards on the right.

**Say:**
> "From our Week 2 notes, Chomsky classified grammars into four types. Each inner box is more restricted than the one around it. Types 0 and 1 are too general to be practical for us. Rill is described with the two inner ones.
>
> *(Point to Type 3.)* The innermost, the **regular grammar**, describes the *words* of Rill: what a name, a number or an operator looks like. These rules are written as regular expressions; for example, an identifier is a letter followed by any number of letters, digits or underscores. The **lexer** uses this level.
>
> *(Point to Type 2.)* The next level, the **context-free grammar**, describes the *sentences*: how tokens combine into statements. Its rules can refer to themselves, so they can describe nesting, like a `repeat` inside a `when` inside another block. The **parser** uses this level.
>
> *(Point to the bottom card.)* Why not use regular expressions for everything? Because a regular expression cannot count. It cannot check that every opening bracket has a matching closing bracket, however deep the nesting goes. That needs a context-free grammar."

#### Slide 6 · "Rill's grammar: G = (N, T, S, P)"

**On screen:** four cards (N, T, S, P), an EBNF notation key, and the statement grammar on the right.

**Say:**
> "Formally, a grammar is four things. **N**, the non-terminals: names for parts of the program such as *statement*, *block* or *expression*. **T**, the terminals: the actual tokens that come from the lexer, such as keywords, names, numbers and the colon. **S**, the start symbol: for Rill that is `program`. And **P**, the productions, which are the rules on the right.
>
> *(Point to the notation key.)* We write the rules in EBNF. Text in quotes is a token written exactly as shown, braces mean 'repeat zero or more times', square brackets mean 'optional', and the bar means 'or'.
>
> *(Walk through the grammar.)* A `program` is any number of statements followed by the end of the file. A `statement` is one of these: make, set, show, read, when, repeat, break or skip. Look at `make`: the word make, a type, a name, *optionally* an equals sign and a value, then a colon. That optional part is why both `make number age:` and `make number age = 20:` are valid.
>
> `when` has a condition and a block, then any number of `otherwise when` parts, then an optional final `otherwise`, and a colon at the end. A `block` is braces with statements inside. Because `block` contains `statement`, and a statement can be a `when` with another block, the grammar allows nesting to any depth. That is exactly what makes it context-free.
>
> Each of these rules becomes one function in our parser, which [Presenter 5] will show."

#### Slide 7 · "Precedence without ambiguity"

**On screen:** an 8-level precedence ladder on the left; two trees for `2 + 3 * 4` on the right, the wrong one in red and the right one in cyan.

**Say:**
> "Expressions need extra care. In our Week 4 notes, the grammar `E → E + E | E * E | id` is **ambiguous**: for `2 + 3 * 4` it allows two different trees. *(Point to the left tree.)* This one multiplies `(2 + 3) * 4` and gives 20. *(Point to the right tree.)* This one gives `2 + (3 * 4)`, which is 14, the correct answer. A compiler cannot have two meanings for one expression.
>
> We remove the ambiguity by giving every precedence level **its own rule**. *(Point to the ladder.)* At the top, binding most loosely, is `or`, then `and`, then `not`, then the comparisons, then plus and minus, then times, divide and remainder, then unary minus, and at the bottom, binding tightest, the values and parentheses.
>
> Each rule only refers to the level below it. So `additive` is built out of `multiplicative` pieces. That means `3 * 4` must be grouped *before* the plus can use it, and only the right-hand tree is possible. The deeper the rule, the earlier it is evaluated.
>
> *(Point to the bottom-left card.)* All binary operators are **left-associative**, so `a - b - c` means `(a - b) - c`, as in normal maths.
>
> Now that we have the rules, [Presenter 3] will explain how the lexer uses the first level, the regular grammar, to read a program."

### Handover

> "Over to [Presenter 3] for lexical analysis."

### Questions you might get

**Q: What is the difference between a regular and a context-free grammar?**
A regular grammar's rules have the form `A → a` or `A → aB` (one terminal, optionally followed by one non-terminal); it can be written as regular expressions and recognised by a finite automaton, which has no memory. A context-free grammar allows any sequence on the right-hand side, including the rule itself, so it can describe nesting. It is recognised by a pushdown automaton, which has a stack.

**Q: Is Rill's grammar context-sensitive anywhere?**
Some rules depend on context, for example "a variable must be declared before it is used". Those are not written in the grammar; as the notes say, they are checked separately by a later phase (semantic analysis). The grammar itself is context-free.

**Q: Is the grammar LL(1)?**
Yes. One token of lookahead is always enough to choose a rule: the first keyword chooses the statement, and after `otherwise` the next token (`when` or `{`) chooses between another branch and the final block. That second case is **left factoring** from the notes: `otherwise when …` and `otherwise {…}` share the prefix `otherwise`, so the parser reads it once and then decides.

**Q: Why is `not` below the comparisons?**
So that `not age == 30` means `not (age == 30)`, which is what people expect. If `not` bound tighter, it would try to apply to `age` alone.

**Q: What does `a < b < c` do?**
Like every binary operator it is left-associative, so it parses as `(a < b) < c`. The parser accepts the shape; comparing a true/false result with a number is a type mistake, which is the job of a later phase, not the parser.

**Q: Where is the expression grammar written?**
In the compiler's design document; it is the ladder on slide 7. Each line is `level = next_level { operator next_level }`.

**Q: What is the difference between BNF and EBNF?**
EBNF adds shortcuts: `{ }` for repetition and `[ ]` for optional parts. In plain BNF you would need extra rules (and often recursion) to say the same thing.

---

## Presenter 3 · Lexical Analysis (slides 8–11)

### What you are presenting

You explain **what the lexer does**, in theory. The lexer is the first phase of the compiler. It reads the source file **one character at a time** and groups the characters into **tokens**, the "words" of the program. It throws away spaces and comments, remembers the line and column of every token (for error messages), and reports characters that do not belong to Rill.

You also explain **how it decides** what a token is: every kind of token has a **pattern** (a regular expression), and a pattern can be drawn as a **finite automaton**, a small machine that moves between states as it reads characters. Two rules settle the tricky cases: **longest match** and **keyword priority**.

You finish with a **live demo**: you type Rill code and the token list appears.

### Words you must know

- **Token / lexeme / pattern:** see the shared table above. Example: in `score >= 10`, the lexeme `>=` matches the pattern for the token `GREATER_EQUAL`.
- **Regular expression:** a pattern notation. `[0-9]+` means "one or more digits"; `[A-Za-z_]` means "a letter or underscore"; `*` means "zero or more".
- **Finite automaton (FA):** circles are states, arrows are transitions labelled with the character that moves along them, the start state has an incoming arrow, and **double circles are accepting states**: if the input ends there, it is a valid token.
- **Longest match:** keep reading as long as the token can continue. `<=` is one token, not `<` then `=`; `maker` is one name, not `make` + `r`.
- **Keyword priority:** a word that matches a reserved word becomes that keyword token; otherwise it is an identifier.

### Script

#### Slide 8 · "From characters to tokens"

**On screen:** an animation. The characters of `when (score >= 10) {` light up group by group, and the matching token appears below each time. Four cards at the bottom.

**Say:**
> "Lexical analysis is the first phase, and the lexer is the only part of the compiler that ever sees the raw characters of the file.
>
> *(Let the animation run and point at it.)* Watch the top row: these are the characters, including the spaces. The lexer reads from left to right. `w`, `h`, `e`, `n` group into the keyword **WHEN**. The space is skipped. The bracket becomes **LPAREN**. `s-c-o-r-e` becomes an **IDENTIFIER**. And see this: the two characters `>` and `=` become **one** token, GREATER_EQUAL. Then `10` becomes a NUMBER_LITERAL, and so on.
>
> *(Point to the cards.)* So the lexer has four jobs. It **groups characters into lexemes**. It **strips the noise**: spaces, tabs, newlines and comments never reach the parser. It **tracks positions**: every token remembers its line and column, which is how we can give exact error messages. And it **rejects bad input** early: a character like `#` stops here."

#### Slide 9 · "Token, lexeme, pattern"

**On screen:** a table of Rill's token classes with their regular-expression patterns and sample lexemes; a big **41** with a breakdown; a card about `-7`.

**Say:**
> "Three words from our Week 3 notes. A **pattern** is the rule, a **lexeme** is the actual text that matched it, and the **token** is the category we give it.
>
> *(Walk down the table.)* Keywords match their own spelling. An **identifier** is a letter or underscore followed by letters, digits or underscores. A **number** is one or more digits. A **decimal** is digits, a point, then digits, and we require digits on *both* sides, so `.5` and `5.` are not allowed. **Text** is anything between double quotes on one line, with four escape sequences: quote, backslash, newline and tab. Then the operators and punctuation. The last row is what the lexer skips: whitespace and the two kinds of comment.
>
> *(Point to 41.)* In total Rill has **41 token kinds**: 19 keywords, 12 operators, 5 punctuation marks, 4 for names and literals, and one end-of-file token that tells the parser the input is finished.
>
> *(Point to the bottom card.)* One interesting decision: a number never includes a minus sign. `-7` is two tokens, MINUS then the number 7. The parser treats the minus as an operator. That's why `a-7` and `a - 7` mean exactly the same thing."

#### Slide 10 · "Recognising tokens with finite automata"

**On screen:** two automata, one for numbers/decimals and one for identifiers, each tracing an input (`3.14` and `age2`) with the current state lit up. Two rule cards and examples on the right.

**Say:**
> "Each pattern can be drawn as a finite automaton, as in the notes. The circle with the arrow coming in is the start; **double circles are accepting states**: if we stop there, we have a valid token.
>
> *(Point to the top machine as it traces `3.14`.)* For numbers: from q0, a digit takes us to q1, an accepting state, so `3` alone is a NUMBER. More digits loop on q1. If we see a point, we go to q2, which is *not* accepting, so `3.` alone is an error. A digit takes us to q3, accepting, so `3.14` is a DECIMAL.
>
> *(Point to the bottom machine as it traces `age2`.)* For identifiers: a letter or underscore takes us to the accepting state, and letters, digits or underscores keep us there.
>
> *(Point to the rule cards.)* When more than one pattern could apply, two rules decide. **Longest match**: keep reading while the token can still grow, so `<=` is one token and `10.5` is one decimal, not `10`, `.`, `5`. **Keyword priority**: a word is first read with the identifier machine, then looked up in the keyword table. `make` is found, so it's the keyword MAKE; `maker` is not in the table, so it's an ordinary identifier."

#### Slide 11 · "Live: tokenize Rill code" (live demo)

**On screen:** an editor on the left with a small program; the token stream with position, kind and lexeme on the right; preset buttons under the editor.

**Say and do:**
> "This is a live version of our lexer running in the browser, with the same rules and the same error messages as the C version. *(Point to the right.)* Every token, with its line and column. Notice there are no tokens for the comments or the spaces: they're gone."

1. **Click into the editor** and type something simple at the end, for example `show (count):`. Say: *"As I type, the tokens update."*
2. Click the **`unknown character`** preset: *"A `#` is not part of Rill, so the lexer stops and says exactly where: line 1, column 19."*
3. Click **`unclosed text`**: *"Text must end on the same line, so a missing quote is reported at the position of the opening quote."*
4. Click **`2value`**: *"A name cannot start with a digit. Instead of producing the number 2 and a name `value`, the lexer reports the whole word, which is clearer."*
5. Optionally click **`lone !`**: *"Rill has `!=` but no `!` on its own; the message tells you to use `not` instead."*
6. **Press Esc** before moving on.

> "So the lexer gives the parser a clean list of tokens, or stops with a precise error. [Presenter 4] will now show how we wrote this lexer in C."

### Handover

> "Over to [Presenter 4] to show the lexer's code in C."

### Questions you might get

**Q: Does your lexer give tokens to the parser one at a time (getNextToken)?**
No. Our lexer reads the whole file first and produces a complete list of tokens ending with an EOF token; the parser then walks through the list. Rill source files are small, so this is simple and lets the parser look at the current and previous tokens easily. The notes describe the on-demand style as the common one; both are valid designs.

**Q: How are keywords recognised: one automaton per keyword?**
No. Every word is read with the identifier pattern, then looked up in a table of the 19 keywords. If it is in the table it becomes that keyword token; otherwise it is an IDENTIFIER. This is simpler and is the usual approach.

**Q: Is `Make` a keyword?**
No. Rill is case-sensitive; only the lower-case `make` is reserved. `Make` is an ordinary identifier (and the parser then complains that a statement can't start with a name).

**Q: What about `3e5` or other scientific notation?**
Not supported in Rill 1.0. The lexer reports `'3e5' is not a valid number: a number cannot be followed directly by a letter…`.

**Q: What is the largest number?**
9223372036854775807, the largest 64-bit signed integer. A bigger literal is a lexical error that says the number is too large.

**Q: Can comments be nested?**
No. `/* a /* b */` ends at the first `*/`. An unclosed `/*` is reported at the position where the comment started.

**Q: Can I use accented letters or emoji?**
Only inside text and comments. In names they are a lexical error ("non-ASCII character … only allowed in text and comments").

**Q: Why does the lexer stop at the first error?**
One bad character usually makes everything after it meaningless (an unclosed quote swallows the rest of the line), so later messages would mostly be noise. One precise error is more useful to a beginner.

**Q: Why not use a generator like Lex/Flex?**
The notes list three approaches: a generator, a hand-written lexer in a normal language, or assembly. We wrote it by hand in C, which keeps it small and readable and gives us full control over the error messages.

---

## Presenter 4 · The Lexer in C (slides 12–14)

### What you are presenting

You show **how the lexer is actually written in C**. Presenter 3 explained the theory; you show the real code.

Three things to explain:

1. **The data:** a `Token` is a C `struct` holding its kind, its exact text (lexeme), its position and, for literals, its value. The token kinds are an `enum`.
2. **The algorithm:** a loop that skips spaces and comments, looks at the next character, and calls a small function depending on what kind of token starts with that character.
3. **The result:** the token list (shown with the real `./rill tokens` command) and the error messages for bad input.

You don't need to explain every line of C. Explain what each part *does*.

### Words you must know

- **`enum`:** a list of named constants, here every kind of token (`TOK_MAKE`, `TOK_PLUS`, …).
- **`struct`:** a group of fields stored together.
- **`union`:** like a struct, but only one of its fields is used at a time. A token is a number, a decimal *or* a text, never two, so the union saves space.
- **`peek()`:** look at the next character *without* consuming it.
- **`advance()`:** consume one character and move on, updating the line and column counters.
- **EOF token:** a special final token meaning "end of file", so the parser always knows where the input ends.

### Script

#### Slide 12 · "What a token looks like in C"

**On screen:** `lexer/token.h` on the left; the four fields explained on the right; two example tokens.

**Say:**
> "Our lexer is hand-written in C11 with only the standard library. Its whole interface is one function: `lex_source`, which takes the source text and fills a list of tokens.
>
> *(Point to the enum.)* All 41 token kinds are an `enum`: end of file, the identifier and the three literals, the 19 keywords, the 12 operators and the punctuation.
>
> *(Point to the struct, then to the field cards.)* Each token stores four things. **kind**: which token it is, and this is what the parser looks at. **lexeme**: the exact characters from the source. **loc**: the line and column where it starts. And **value**: for literals, the converted value. Value is a `union` because a token holds only one kind of value: a number, a decimal or a text.
>
> *(Point to the two example cards.)* For `20`, the kind is NUMBER_LITERAL and the value is the integer 20. For the text `"Hi\n"`, the lexeme keeps the backslash-n exactly as written, but the value has the escape *decoded* into a real newline. So the later phases never have to deal with escape sequences."

#### Slide 13 · "The scanning loop"

**On screen:** the real code of `lex_token` and `lex_source` on the left; a flowchart of the loop on the right.

**Say:**
> "*(Point to the flowchart; it's easier to follow than the code.)* The lexer is one loop. First it **skips whitespace and comments**. If it has reached the **end of the input**, it adds the EOF token and stops. Otherwise it **peeks** at the next character, and that single character decides what kind of token starts here:
>
> a letter or underscore means a name or keyword, so `lex_identifier`; a digit means a number or decimal, so `lex_number`; a double quote means text, so `lex_text`; anything else is an operator, punctuation or an error, so `lex_symbol`.
>
> Each of those functions reads the rest of its token, appends it to the list, and the loop starts again.
>
> *(Point to the code.)* On the left is the real code; it matches the flowchart line for line. `lex_token` is the four-way decision, and `lex_source` is the loop. If anything returns false, meaning an error was found, the lexer stops immediately.
>
> One helper does a lot of quiet work: `advance()`. Every time a character is consumed, it updates the line and column counters. That's how every token knows its exact position."

#### Slide 14 · "Output and lexical errors"

**On screen:** a terminal on the left with the real output of `./rill tokens score.rill`; seven error examples on the right.

**Say:**
> "*(Point to the terminal.)* Our compiler has a command that prints just the lexer's output. For `make number score = 2 + 3 * 4:` it prints each token with its position, kind and lexeme: MAKE at line 1 column 1, NUMBER at column 6, and so on, ending with EOF on line 2. This is exactly what the parser receives.
>
> *(Point to the errors.)* When the input is wrong, the lexer stops at the **first** error, gives the line and column, and explains how to fix it in plain words. The red wavy line marks the spot. An unknown character like `#`. A text missing its closing quote. A name starting with a digit. A decimal with nothing after the point, where the message even suggests `5.0`. A lone exclamation mark, where it suggests `!=` or `not`. A comment that is never closed. And an escape sequence Rill doesn't have.
>
> We wrote these messages for beginners: they say *what is wrong* and *what to write instead*, not just 'invalid token'.
>
> Now the token list goes to the parser, which [Presenter 5] will present."

### Handover

> "Over to [Presenter 5] for the parser."

### Questions you might get

**Q: How does the lexer know whether `=` is ASSIGN or the start of `==`?**
It peeks at the *next* character (`peek_next`). If it is `=`, it takes both characters as `==`; otherwise just `=` as ASSIGN. The same goes for `<`/`<=` and `>`/`>=`. This is the longest-match rule in code.

**Q: How do you track line and column?**
Both start at 1. `advance()` increases the column for each character; on a newline it increases the line and resets the column to 1. A tab counts as one column.

**Q: How is the number value computed?**
With the C standard function `strtoll` (string to long long). If the value doesn't fit in 64 bits, `strtoll` reports an overflow and the lexer gives the "too large" error. Decimals use `strtod`.

**Q: What does the lexer do with Windows line endings (`\r\n`)?**
`\r` is treated as whitespace and skipped, so files from Windows work the same.

**Q: Who frees the memory?**
Each token owns its lexeme (and decoded text). A single function frees the whole token list when the compiler is done with it. The parser copies what it needs into the tree, so the tokens can be freed safely.

**Q: How did you test it?**
We have a test folder of Rill programs: valid ones that must be accepted, and broken ones that must be rejected with a specific error message. They run automatically with one command. We also inspect the lexer's output directly with `./rill tokens`.

**Q: Why is EOF its own token?**
So the parser always has a token to look at. When it sees EOF it knows the program is finished, and if it sees EOF while still inside a block, it can report "expected `}` … found the end of the file".

---

## Presenter 5 · The Parser (slides 15–19)

### What you are presenting

You explain the **parser**, the second phase. It takes the token list from the lexer and checks it against the grammar from Presenter 2. If the tokens are in a valid order, it builds a **syntax tree** that shows the structure of the program: which statements there are, what is inside each block, and how each expression is grouped. If they are not, it reports a **syntax error**.

Our parser uses **recursive descent**: one C function for each grammar rule, and the functions call each other the way the rules refer to each other. It looks at **one token at a time** to decide what to do. A known problem, **left recursion**, is solved with loops. You finish with a live tree demo, the real tree output, and a summary of the whole presentation.

### Words you must know

- **Parser / syntax analysis:** checks the order of tokens and builds the tree.
- **Recursive descent:** a top-down parsing method: start from `program` and go *down* through the rules, one function per rule.
- **Lookahead:** the next token, which the parser looks at to decide which rule applies. Rill needs only **one** token of lookahead.
- **Left recursion:** a rule that starts with itself, such as `additive → additive + multiplicative`. A recursive-descent function for it would call itself forever.
- **AST (abstract syntax tree):** a tree that keeps only the meaning. Brackets, colons and braces are not stored; their effect is already in the shape of the tree.
- **Parse tree vs AST:** a parse tree (from the notes) shows every grammar rule and every token; an AST is the compact version a compiler actually uses.

### Script

#### Slide 15 · "Recursive descent: one function per rule"

**On screen:** a mapping from grammar rules to C functions on the left; the real code of `parse_statement` and `parse_set` on the right.

**Say:**
> "The parser is the second phase. It receives the tokens and checks them against the grammar [Presenter 2] showed. We wrote a **recursive descent** parser by hand: it starts at the top rule, `program`, and works its way *down*.
>
> *(Point to the mapping.)* The idea is simple: **each grammar rule becomes one C function**. `program` becomes `parse_program`, `statement` becomes `parse_statement`, `make` becomes `parse_make`, and so on. When a rule mentions another rule, the function calls the other function. Because a block contains statements, and a statement can contain a block, the functions call each other recursively, hence the name.
>
> *(Point to `parse_statement`.)* Here is how a statement is chosen. The parser looks at the **current token only**. If it's MAKE, call `parse_make`; SET, call `parse_set`; and so on. One token is enough to decide; that is called one token of lookahead.
>
> *(Point to `parse_set`.)* And here is one rule in full. The comment is the grammar rule: `set`, a name, equals, an expression, a colon. The code follows it step by step: take the keyword, expect a name, expect the equals sign, parse an expression, expect the colon. If any `expect` fails, that is a syntax error.
>
> *(Point to the lookahead card.)* The only place that needs care is `repeat`. After `repeat (`, if the next token is `when` it is a condition loop; anything else is a counted loop like `repeat (5 as turn)`. Still just one token of lookahead."

#### Slide 16 · "Removing left recursion with loops"

**On screen:** problem, textbook fix and Rill's fix on the left with the code of `parse_additive`; the chain of expression functions on the right.

**Say:**
> "Our notes warn about **left recursion**. *(Point to PROBLEM.)* If we write additive as 'additive, plus, multiplicative', then the function `parse_additive` must start by calling `parse_additive`, which calls `parse_additive` again, forever. A top-down parser cannot handle a rule that starts with itself.
>
> *(Point to TEXTBOOK.)* The textbook fix rewrites `A → A α | β` into two rules with a new non-terminal A-prime. *(Point to RILL.)* We use the equivalent EBNF form: additive is a multiplicative, followed by any number of 'plus multiplicative'. The braces mean repetition, and in C repetition is simply a **while loop**.
>
> *(Point to the code.)* Read one multiplicative as `left`. Then, *while* the next token is plus or minus, read another multiplicative as `right` and combine them into a new node, which becomes the new `left`. Because each new node is built on top of the previous one, `a - b - c` becomes `(a - b) - c`: left-associative, as required.
>
> *(Point to the call chain.)* The whole expression grammar is a chain of these functions: expression calls or, or calls and, down to primary. Each level only handles its own operators and calls the next, tighter level. This is how the precedence ladder from slide 7 becomes code."

#### Slide 17 · "Live: build an expression tree" (live demo)

**On screen:** an expression input, preset buttons, and a tree drawn below (operators in cyan circles, values in boxes).

**Say and do:**
> "This is the expression part of our parser running live. It follows the same rules as the C code and draws the tree it builds."

1. It starts with **`age >= 18 and not banned`**. Say: *"`and` is at the top because it binds loosest. The comparison is grouped first on the left, and `not` applies to `banned`."*
2. Click **`2 + 3 * 4`**: *"Multiplication is deeper in the tree, so it happens first: the correct tree from slide 7."*
3. Click **`(2 + 3) * 4`**: *"Brackets change the shape. Notice there is no bracket node in the tree; the brackets only decided the grouping."*
4. Click **`a - b - c`**: *"Left-associative: the first minus is lower in the tree, so it is computed first."*
5. Click **`(1 + 2`**: *"A missing bracket is a syntax error, and the message says which bracket is unclosed."*
6. Optionally let the lecturer suggest an expression and type it. **Press Esc** before moving on.

#### Slide 18 · "From source to syntax tree"

**On screen:** `score.rill` at the top left; four syntax errors below it; the real `./rill ast` output on the right.

**Say:**
> "Here is the parser working on a whole program. *(Point to the code.)* A declaration and a `when` statement. *(Point to the tree.)* This is the real output of our `./rill ast` command. The root is Program, with two statements. The Make node holds the expression `2 + 3 * 4`, and you can see the multiplication grouped deeper, under the plus. The When has one Branch with a condition, `score >= 10`, and a Body containing the Show.
>
> Notice what is *not* in the tree: no colons, no brackets, no braces. They were needed to read the program, but once the structure is known they carry no meaning. That is why it is called an **abstract** syntax tree.
>
> *(Point to the errors.)* When the tokens are in the wrong order, the parser stops at the first error and says **what it expected and what it found**. A missing colon: the error points just after the 5 and says it found `show`. A missing type after `make`. A counted loop missing `as`. And a block that is never closed: it tells you which line the block started on, which makes the missing brace easy to find."

#### Slide 19 · "Summary"

**On screen:** three summary cards (4 types, 41 tokens, 1 tree) and "Thank you. Questions?"

**Say:**
> "To summarise. **The language**: Rill has four types, English keywords, a colon at the end of every statement and braces for blocks. **The lexer** turns characters into 41 kinds of token using regular patterns and finite automata, with longest match, keyword priority and precise error positions. **The parser** uses Rill's context-free grammar and recursive descent, with one token of lookahead and precedence built into the rules, so every valid program has exactly **one** syntax tree.
>
> Together they form the front end of the compiler: plain text in, a clear structure out. Thank you. We are happy to take questions."

**Do:** stay on this slide during questions. To revisit a slide for an answer, click its part in the top bar.

### Questions you might get

**Q: Is your parser LL(1)?**
Yes. It is a top-down, recursive-descent parser that always decides with one token of lookahead. Where two alternatives start with the same token (`otherwise when` and `otherwise {`), the grammar is left-factored: the parser consumes `otherwise` and then the next token decides.

**Q: What are FIRST sets, and where do they appear?**
FIRST(statement) = { make, set, show, read, when, repeat, break, skip }. That is exactly the set of `case` labels in `parse_statement`: the switch *is* the FIRST-set decision. For `primary`, FIRST = { number, decimal, text, true, false, identifier, `(` }.

**Q: What does your parser do after a syntax error? The notes mention error recovery.**
It stops at the first syntax error and reports it clearly. We chose this deliberately: after one syntax error, the parser's guess about where the program "really" continues is often wrong, which produces confusing follow-on errors. For a beginner, one accurate message is more helpful than several misleading ones.

**Q: What is the difference between the parse tree and your AST?**
A parse tree has a node for every grammar rule and every token, including `(`, `)`, `:` and the intermediate rules like `multiplicative` that just pass through. Our AST keeps only meaningful nodes, such as Make, When, Binary +. Brackets disappear because their effect is already in the shape.

**Q: How does the parser detect a missing `}`?**
While reading a block, if it reaches the end of the file, or meets `otherwise` (which can never start a statement), before the `}`, it reports "expected '}' to close the block started on line N".

**Q: What if someone writes `age = 5:` like in C?**
The parser recognises this common mistake and says: `expected a statement, found 'age'; to change a variable, write 'set age = ...:'`.

**Q: What if someone puts `:` before `otherwise`?**
`}: otherwise {` ends the `when` too early. The parser detects this and says: `'otherwise' must come straight after the '}' of a when block; remove the ':' before it`.

**Q: Does the parser check types or whether a variable was declared?**
No. As the Week 4 notes say under *limitations of syntax analyzers*, the parser cannot check declarations, initialisation or types. It only checks structure. Those checks belong to semantic analysis, the next phase, which is outside today's presentation.

**Q: Why does `-x * -2` work?**
Unary minus is its own level (`unary = "-" unary | primary`), just above the values, so each minus attaches to the value right after it: `(-x) * (-2)`.

**Q: How do you know the tree is right?**
The `./rill ast` command prints the tree, so we can check it by eye for any program, and our test folder includes programs with syntax mistakes that must be rejected with a specific error message.

---

## Whole-group questions (anyone may answer)

**Q: Why did you write the compiler in C?**
It was the course requirement, and C makes every step explicit: we manage memory and data structures ourselves, so each phase is clear to read and explain.

**Q: Is the compiler finished? Can it run programs?**
*"Today we are presenting the front end, the lexer and the parser. The later phases will be presented separately."*

**Q: How long is the code?**
The lexer is roughly 500 lines of C and the parser roughly 700, both with many comments, because we wanted every function to be readable and explainable.

**Q: How did you divide the work?**
*(Agree on the answer as a group before the presentation, and make sure everyone gives the same one.)*
