# Rill: final presentation · Scripts

Six members, one compiler stage each. The slides take about **10 minutes**, which leaves about **5 minutes** for the live compiler.

| Member | Stage | Slides | Time | Your special moment |
| --- | --- | --- | --- | --- |
| 1 | Opening + Lexical analysis | 1–4 | 2:15 | The scanner and the finite automaton |
| 2 | Syntax analysis | 5–6 | 1:30 | Two trees, two answers |
| 3 | Semantic analysis | 7–8 | 1:35 | The class example climbing to 77 |
| 4 | Intermediate code | 9–11 | 1:35 | 20 wires collapsing into 9 |
| 5 | Code optimisation | 12–13 | 1:30 | 26 instructions shrinking to 9 |
| 6 | Target code + closing | 14–17 | 1:35 | Values moving through the registers |

Member 1 has the longest part, so give it to a confident speaker.

## Everyone: read this first

**The idea that holds it together.** We follow one line of Rill through the whole compiler, like Fig. 1.7 in our Week 1 notes:

```rill
make decimal total = count + rate * 60:
```

`count` is 10 and `rate` is 2.5, so the answer is 10 + 2.5 × 60 = **160.0**. Know that number.

**Rill in four facts.** `make` creates a variable, `set` changes it, `show` prints, `read` takes input. `when` / `otherwise` is if / else, and `repeat` is a loop. Every statement ends with a colon `:`. There are four types: `number`, `decimal`, `text`, `flag`.

**Controls**

| Key | What it does |
| --- | --- |
| **Scroll down** (or `→`, `Space`, `PageDown`) | next step (most slides have several) |
| **Scroll up** (or `←`, `PageUp`) | back one step |
| `1` to `6` | jump to that member's first slide |
| `R` | replay the last animation |
| `F` | full screen |
| `S` | scroll settings: how far to scroll for one step, and the pause between steps |

The dots at the bottom right show how many steps are left on the slide. Below, **[next]** means scroll down once.

**Set the scrolling before the day.** Use the same laptop, browser and mouse or touchpad you will present with. Press `S`, move the sliders, and scroll to test. If it moves too easily, choose a longer scroll. The browser remembers your choice.

**Names on the title slide (optional).** Open `script.js` and fill in the `PRESENTERS` list at the top.

The quotes are a guide. Understand your part, then say it your own way.

---

## Member 1 · Opening and lexical analysis (slides 1–4)

**Slide 1 · Rill**
> "Good morning. We designed our own programming language, called Rill, and built a compiler for it in C. A rill is a small stream, and that is how our compiler works: the program flows through six stages. Today we follow one line, the highlighted one, from source code to the answer, 160."

**Slide 2 · Open the box**
> "From the outside, a compiler takes a source program and gives back an equivalent target program. Let's open the box."

**[next]**
> "The front end does the analysis: it understands the program. What are the words? Is the sentence correct? Does it make sense? Then it writes the program in simple steps."

**[next]**
> "The back end does the synthesis: it improves that code and produces the result."

**[next]**
> "The symbol table remembers every name. And if one of the first three stages finds an error, the compiler stops there."

**Slide 3 · Characters become tokens**
> "Stage one, lexical analysis. To the computer, our line is only characters."

**[next]** *(the scan takes 5 seconds: talk over it)*
> "The scanner reads them one at a time and groups them into tokens. Spaces and comments are thrown away. 39 characters become 10 tokens."

**[next]**
> "Three words matter here. The lexeme is the actual text, `rate`. The pattern is the rule it matches: a letter or underscore, then letters, digits or underscores. The token is what we pass on: an identifier called rate."

**Slide 4 · A finite automaton**
> "How does it decide? Each pattern is a regular expression, and a finite automaton recognises it."

**[next]**
> "60: digit, digit, and we stop in an accepting state. It is a number."

**[next]**
> "2.5: the dot moves us on, and the next digit makes it a decimal."

**[next]**
> "But '5.' stops in q2, which is not an accepting state. That is a lexical error."

**Hand over:** "We have the words. [Name] will check the sentence."

**Questions you might get**
- **Compiler or interpreter?** A compiler translates the whole program first. An interpreter runs it statement by statement.
- **How does it read `>=`?** Longest match: it takes the longest valid token, so `>=` is one token, not `>` and then `=`.
- **Keyword or identifier?** Both match the same pattern. The scanner reads the whole word, then checks the list of reserved words.
- **Did you use LEX?** No, the lexer is written by hand in C.
- **Is there really an automaton in the code?** Not as a table. The code checks characters in the same order as the diagram.

---

## Member 2 · Syntax analysis (slides 5–6)

**Slide 5 · Tokens become a tree**
> "Stage two, syntax analysis. The parser checks that the tokens are in a correct order, and builds a tree. We use recursive descent: each grammar rule is one C function, and we start from the top."

**[next]**
> "`parse_make` sees `make`, a type, a name and an equals sign. Then it needs an expression."

**[next]**
> "`parse_additive` finds the plus. On its left is count."

**[next]**
> "On its right, `parse_multiplicative` finds rate times 60. The multiplication is lower in the tree, so it is done first."

**[next]**
> "If we forget the colon, the sentence is broken. The parser says exactly what it expected and what it found."

**Slide 6 · Two trees, two answers**
> "Why must the grammar be designed carefully? Take this textbook grammar."

**[next]**
> "For the same tokens it allows two different trees."

**[next]**
> "And they give two different answers: 750 and 160. A grammar like this is ambiguous."

**[next]**
> "In Rill, each level of precedence has its own rule. Plus is built from multiplications, so multiplication is always deeper. Only one tree is possible, the correct one."

**Hand over:** "The sentence is correct. But does it make sense? [Name] will tell us."

**Questions you might get**
- **Top-down or bottom-up?** Top-down, with one token of lookahead.
- **What about left recursion?** A rule such as `A → A + B` would make the function call itself forever. We write it as repetition, `B { + B }`, which is a loop in C.
- **Parse tree or syntax tree?** A parse tree shows every rule and token. Ours is an abstract syntax tree: it keeps only what matters, so there are no colons or brackets in it.
- **What if I want plus first?** Use brackets: `(count + rate) * 60`.
- **What happens after a syntax error?** The parser stops at the first one, so you get one clear message.

---

## Member 3 · Semantic analysis (slides 7–8)

**Slide 7 · Meaning climbs the tree**
> "Stage three is about meaning. This is our class example, 3 plus 4, times 5 plus 6. On the left, each grammar rule has a semantic rule. Together they are a syntax-directed definition."

**[next]**
> "We start at the leaves: the digits get their values from the lexer."

**[next]** *(3 seconds)*
> "The values climb. 3 plus 4 gives 7, and 5 plus 6 gives 11."

**[next]**
> "And 7 times 11 gives 77 at the root. Parents get their values from their children. These are synthesised attributes."

**Slide 8 · Types climb the same way**
> "Our compiler does the same with types. The question is: does this line make sense?"

**[next]**
> "First, scope. We look up each name in the symbol table: count is a number, rate is a decimal."

**[next]**
> "A decimal times a number: 60 is converted to a decimal automatically. That is a coercion."

**[next]**
> "Count is converted too. The result is a decimal, and total is a decimal, so it fits."

**[next]**
> "Now suppose rate were text. The grammar is still perfect, but text times a number means nothing. That is a semantic error."

**Hand over:** "Now we know the program is correct. [Name] will start turning it into code."

**Questions you might get**
- **What errors does this stage find that the parser cannot?** Wrong types, undeclared variables, a variable declared twice, use outside its scope, and use before it has a value.
- **Synthesised or inherited?** Synthesised values come from the children. Inherited values come from the parent or siblings, like the type in `int a, b` being passed to each name.
- **S-attributed or L-attributed?** S-attributed uses only synthesised attributes. L-attributed also allows inherited ones, but never from a sibling on the right. The class example is S-attributed.
- **Does Rill convert decimal to number?** No, it would lose the fraction. That is an error.
- **Does this stage work out 77?** In the class example the values are calculated. In our compiler the same climb calculates *types*.
- **How many errors does it report?** All of them, unlike the lexer and the parser, which stop at the first.

---

## Member 4 · Intermediate code (slides 9–11)

**Slide 9 · Why not go straight to the machine?**
> "Stage four. Suppose we have five languages and four machines. Going directly, we need a translator for every pair: 20 of them."

**[next]**
> "If everyone meets at one intermediate representation, we need five front ends and four back ends. That is 9 parts instead of 20, and they share one optimiser."

**Slide 10 · Three-address code**
> "Our intermediate representation is three-address code. Each line does at most one operation."

**[next]** *(6 seconds: follow the tree and the code together)*
> "We walk the tree from the bottom. Convert 60: that is t1. Multiply by rate: t2. Convert count: t3. Add them: t4. And store it in total. The t's are temporaries, made by the compiler."

**[next]**
> "The same code can be stored as a table of quadruples: the operation, two arguments, and the result."

**Slide 11 · Decisions become jumps**
> "What about decisions? A machine has no `when`. It has labels and jumps."

**[next]**
> "With 75 the condition is true, so we print Pass and jump over the other part."

**[next]**
> "With 30 it is false, so we jump straight to L2 and print Fail."

**Hand over:** "This code works, but it is wasteful. [Name] will fix that."

**Questions you might get**
- **Quadruples or triples?** Quadruples name the result. Triples have no result column and refer to the line number instead.
- **Is `t1 = int_to_float(60)` really three-address code?** Yes. Three is the maximum; some lines need fewer.
- **How do loops look?** The same way: a label at the top, a test that jumps out, and a `goto` back to the top.
- **High-level or low-level IR?** A syntax tree is high-level, close to the source. Three-address code is closer to the machine.

---

## Member 5 · Code optimisation (slides 12–13)

**Slide 12 · Looking through a peephole**
> "Stage five makes the program do less work, without changing its answer. We use peephole optimisation: look at a few lines at a time and improve them. Our line has five instructions."

**[next]**
> "60 never changes, so we convert it now, once, while compiling. That is constant folding."

**[next]**
> "t1 is always 60.0, so we use 60.0 directly and delete t1. That is constant propagation."

**[next]**
> "t4 only carries the value to total, so we remove the copy."

**[next]**
> "Five instructions became three, and the answer is still 160."

**Slide 13 · The diet**
> "Here is a program we wrote badly on purpose. It has 26 instructions, and this is what our optimiser really does to it."

**[next]** "Constant folding: 60 times 60 is simply 3600."

**[next]** "Algebra: adding 0 or multiplying by 1 does nothing, so it goes."

**[next]** "Strength reduction: times 2 becomes an addition, which is cheaper."

**[next]** "Unreachable code: lines that can never run are deleted."

**[next]**
> "And jumps that go nowhere disappear. From 26 instructions to 9, with the same output."

**Hand over:** "Now [name] will turn it into something a computer can run."

**Questions you might get**
- **Does optimisation change the program?** Never its result. For example, `10 % 0` is not folded, because it must remain a runtime error.
- **Is optimisation compulsory?** No, it is an optional stage.
- **Does the final C code use this optimised code?** Be honest: in our compiler, the C is generated from the checked tree. Stages 4 and 5 produce the three-address code that you see with `--show-4,5`. The C compiler can apply its own optimisations.
- **Does it run in this order?** The slide groups the changes by technique. The real optimiser mixes them, because one change makes another possible. `--show-5` lists every change in its real order.
- **Is adding really cheaper?** On the simple machine in our notes, yes. Modern processors make the difference small.

---

## Member 6 · Target code and closing (slides 14–17)

**Slide 14 · Rill in, C out**
> "Stage six produces the target code. Our target is C, so ours is a source-to-source compiler. Almost every computer has a C compiler, so Rill can run almost anywhere."

**[next]** "A `number` becomes `long long`, and a `decimal` becomes `double`."

**[next]** "`when` and `otherwise` become `if` and `else`."

**[next]** "And `repeat` becomes a `for` loop."

**Slide 15 · The last mile**
> "The C compiler then turns that into machine code. Here is the idea, on the simple machine from our notes. Calculations happen in registers, which are very fast."

**[next]** *(4 seconds)*
> "Load rate into R2. Multiply it by 60: now R2 holds 150."

**[next]** *(6 seconds)*
> "Load 10 into R1. Add the two registers: 160. And store the answer in total."

**Slide 16 · One line, six stages**
> "That is the whole journey: tokens, a tree, a checked tree, three-address code, optimised code, and C."

**[next]**
> "And the answer is 160."

**Slide 17 · Now the real compiler**
> "Everything you saw is real. Let us show you."

*Switch to the terminal. Come back and press `End` for "Thank you" when the demo is over.*

**Questions you might get**
- **Why C and not assembly?** It is portable, and the C compiler handles registers and each processor's instructions for us.
- **Is slide 15 your compiler's output?** No. Our compiler's output is the C code. Slide 15 is the machine from Fig. 1.7 in the notes, showing what happens after that.
- **What are register and address descriptors?** A register descriptor says what each register holds now: the small text under R1 and R2. An address descriptor says where each variable's value can be found.
- **What about dividing by zero?** It is caught while the program runs: `runtime error (line 8): division by zero`.

---

## The live demo (about 5 minutes)

Before you start: open a terminal in the `Rill` folder, make the text large, and run the first command once so that the compiler is already built.

1. **Prove the slides are real** (1 minute). Scroll slowly and point out each stage, ending at `Total: 160.0`.
   ```bash
   ./rill compile programs/journey.rill --show-all
   ```
2. **Show two or three stages** from `programs/stages/` (3 minutes). Good choices:
   - `3_semantic.rill --show-3`: uncomment two or three errors at once, and all of them are reported.
   - `5_optimisation.rill --show-5`: every change comes with its reason.
   - `6_target.rill --show-6`: the generated C, then the program running.
3. **Let the lecturer choose** (1 minute). Change a value in `journey.rill`, or break the line on purpose, and run it again.

`2_syntax.rill`: uncomment the example program before showing the tree. While every line is a comment, the tree is empty.

## Questions for anyone

- **How do you know it works?** We have 68 automatic tests: programs that must run, programs that must fail with the right error, and checks of the stage output. `make test` runs them all.
- **What is missing from Rill?** Functions and arrays. We chose a small language, so that every stage could be complete.
- **How did you share the work?** Agree on this answer together before the day.
