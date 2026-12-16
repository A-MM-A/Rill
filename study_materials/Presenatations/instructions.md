# Presentation Folder Instructions

This folder holds the presentation decks for the Rill project (course: **Compiler Construction**). Each deck is a web page that is shown full-screen on the classroom display while the group presents, plus a `scripts.md` that the presenters study beforehand. Treat every deck as the **final version**: no placeholder text, no "draft" or "for presentation only" notes, no TODOs on the page.

## Context

- **Course:** Compiler Construction. Each group designs its own programming language and writes a compiler for it in C.
- **Our language:** Rill, a small, English-oriented, statically typed, imperative language (`make`, `set`, `show`, `read`, `when`, `otherwise`, `repeat`). Statements end with `:`, blocks use `{ }`, and a block statement ends with `}:`.
- **Sources of truth:** [`../../language.md`](../../language.md) for the language, [`../../compiler/instructions.md`](../../compiler/instructions.md) for the compiler design, and the course notes in [`../notes/`](../notes/) (Week 1 Introduction, Week 2 Grammars, Week 3 Lexical Analysis, Week 4 Syntax Analysis). Use the notes' vocabulary (token, lexeme, pattern, regular expression, finite automata, CFG, derivation, parse tree, ambiguity, left recursion, recursive descent) so the slides match what the lecturer taught.
- **Group of five:** every deck is split into **five sections, one per presenter**.
- **Disclose only the topic of the deck.** Do not reveal compiler stages that the deck is not about. For example, the lexer and parser deck must not show semantic analysis, code generation or `rill compile`, and must not suggest that the compiler is already finished. Showing `./rill tokens` and `./rill ast` output is fine.
- When a slide quotes compiler output or error messages, use **real output** from `./rill tokens` / `./rill ast`, not invented text.

## Folder layout

One folder per deck. Every deck has the same four files:

```text
Presenatations/
  instructions.md
  lexer_parser/        lexer and parser deck (the reference deck)
    index.html         slides (content only)
    styles.css         all styling (the fixed design system, see below)
    script.js          navigation, highlighting, animations, live demos
    scripts.md         what each presenter reads, says and answers
  final/               final presentation, all six stages (see the note below)
  <next_topic>/        same four files
```

**`final/` is an exception to some rules in this file.** It is for **six** presenters, one per compiler stage, covers the whole compiler, and shows one slide at a time, with several steps per slide: scrolling down or up moves one step (press `S` for the scroll settings). It keeps the same colours, fonts and top bar, and has its own `styles.css` and `script.js`.

No build step and no external dependencies (no CDNs, web fonts or libraries): the classroom may have no internet. Opening `index.html` in a browser must be enough.

## Fixed design system

All decks must look like one series. **`lexer_parser/` is the reference deck**: copy its `styles.css` unchanged and keep its page structure. Add new CSS only for a genuinely new component, in the same style, and never change the values below.

| Element | Fixed value |
| --- | --- |
| Background | `#060708`, with a faint cyan radial glow at the top right |
| Surfaces (cards, windows) | `#101215` / `#15181c`, 1px border `#1e2227`, radius `0.7rem` |
| Text | `#edf0f2`; secondary `#949ba4`; dim `#5b636c` |
| Accent | cyan `#22d3ee` (lighter `#67e8f9`); soft fill `rgba(34, 211, 238, 0.10)` |
| Errors only | `#f87171` |
| Fonts | system sans-serif for text, system monospace for code, labels and numbers |
| Root size | `font-size: clamp(10px, min(1.08vw, 1.92vh), 28px)`; everything else in `rem` |
| Top bar | `3.4rem` high, fixed: brand (cyan "R" mark + "Rill" + deck name) · five numbered tabs with cyan progress bars · `NN / NN` counter |
| Slide | one screen tall, padding `2.4rem 3.2rem`; header = cyan mono **eyebrow** (`03 · Section`), **h2** title (`2.5rem`, bold, tight), grey **lead** sentence aligned right |
| Title slide | huge "Rill." (cyan dot), subtitle, clickable 5-part agenda, a code window and 4 fact tiles |
| Last slide | summary cards for the deck plus "Thank you. Questions?" |

Reusable components already in `styles.css` / `script.js`: `card` (and `card accent`), `window` (code window with title bar), `pre.code` with `data-lang` highlighting (`rill`, `c`, `ebnf`, `ast`), `table.grid`, `chip` / `chip kw`, token chips (`tok`), `note`, `field`, `err` (error example with a red wavy mark), `terminal`, flowchart (`flow`, `branches`), finite automata SVG (`fa` with `data-trace`), tree drawing (`svg.tree` with `data-tree`), the live tokenizer and live expression tree, and the `.reveal` entrance animation. Use these before inventing new ones.

## Design approach

### Desktop first, big screen

- Design for a **projector or large display** (16:9 first, 16:10 too), not for phones.
- Every slide is exactly **one screen tall** (`100vh` minus the top bar) and must never scroll or clip inside. Check at 1920×1080, 1440×900, 1366×768 and 1280×800.
- All sizes are in `rem`, and the root font size scales with the screen (`font-size: clamp(10px, min(1.08vw, 1.92vh), 28px)`), so the layout is identical on every display.
- **No unnecessary white space.** Content fills the slide: use grids, size text and diagrams so they use the space, and avoid large empty areas at the bottom of a slide.

### Look and feel

- Minimal and professional. Dark theme: near-black background (`#060708`), white text (`#edf0f2`), grey for secondary text, and **cyan accents** (`#22d3ee`). Use red (`#f87171`) only for errors.
- System fonts only: a sans-serif stack for text and a monospace stack for code.
- Keep the text on each slide short: a title, one lead sentence, then visuals. Prefer diagrams, code, tables, token chips, trees and live demos over paragraphs.
- Animations are subtle: elements fade up when their slide becomes active (`.reveal` with a `--i` stagger), plus small purposeful motion (flowing connectors, step-by-step traces). Respect `prefers-reduced-motion`.

### Navigation

- A **sticky top bar** with the brand on the left, the **five sections** in the middle and a slide counter (`05 / 19`) on the right.
- Clicking a section scrolls smoothly to its first slide, so presenter 1 clicks section 1, presenter 2 clicks section 2, and so on. Each tab shows a cyan progress bar for how far through that section the deck is.
- Slides snap into place (`scroll-snap-type: y mandatory`).
- Keyboard: `↓` / `→` / `PageDown` / `Space` next slide, `↑` / `←` / `PageUp` previous, `1`–`5` jump to a section, `Home` / `End`. Keys are ignored while typing in a demo input; `Esc` leaves the input.

### Slide structure (HTML)

```html
<section class="slide" id="section-anchor" data-section="3">
    <div class="slide-head">
        <div>
            <p class="eyebrow">03 · Section name</p>
            <h2>Slide title</h2>
        </div>
        <p class="lead">One short sentence.</p>
    </div>
    <div class="body cols-2"> ... </div>
</section>
```

- `data-section` (1–5) ties the slide to its top-bar tab; the first slide of each section has the `id` the tab links to.
- Code blocks use `<pre class="code" data-lang="rill|c|ebnf|ast">`; `script.js` highlights them.

## Presenter scripts (`scripts.md`)

Every deck ships with a `scripts.md`. Some presenters will not know the material, so the script must let anyone understand and present their part after reading it carefully, and handle questions without help. Write it for the presenters, not for the lecturer.

Structure (follow `lexer_parser/scripts.md`):

1. **Short intro:** what the file is and how each part is organised.
2. **Before you start (everyone):** the whole presentation explained in about a minute in plain words (with an analogy), the Rill basics everyone must know, how to drive the deck (F11, top-bar tabs, keys, `Esc` after typing in a demo), a timing table (presenter → part → slide numbers), the shared rules (stay on the deck's topic, don't guess, hand over a question to whoever covers it) and a shared glossary.
3. **One `##` heading per presenter (five in total)**, each with:
   - **What you are presenting:** a plain-language explanation of the topic and the 2–3 ideas the audience must leave with. Assume the presenter has never seen the topic.
   - **Words you must know:** every technical term on their slides, defined simply.
   - **Script, slide by slide:** for each slide, *On screen* (what the audience sees), *Say* (a natural spoken script in quotes, with *(stage directions)* for where to point) and, for demos, *Do* (exact clicks and inputs, in order).
   - **Handover:** the one sentence that passes to the next presenter.
   - **Questions you might get:** the likely questions from the lecturer or class, with correct, short answers. Include questions that link back to the course notes.
4. **Whole-group questions:** questions anyone may get, such as why C or how the work was divided.

Rules for scripts:

- Every fact must be true for the real compiler and `language.md`. Quote real error messages and real command output. Don't invent motives or history: where only the group knows the answer, write *(agree on this as a group)*.
- Respect the disclosure rule above: answers about later phases say they belong to a later phase and are outside today's presentation, without claiming more.
- Use the course-notes vocabulary, and say "as in our Week N notes" where it helps.
- Keep slide numbers, slide titles and the demo presets in the script in sync with `index.html`. When a slide changes, update the script.

## Reuse for a new deck

1. Copy `lexer_parser/` to a new folder.
2. Keep `styles.css` unchanged, and keep the navigation, highlighting and tree-drawing parts of `script.js`.
3. Replace the slides in `index.html`: rename the five sections in the top bar, keep the title-slide and summary-slide pattern, and update the slide count in `.counter`.
4. Write a new `scripts.md` with the structure above.
5. Re-check that every slide fits at the four screen sizes listed above, and that the script matches the final slides.
