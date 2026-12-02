/* ==========================================================================
   Rill · Lexer & Parser presentation
   1. Navigation (top bar, keyboard, slide counter)
   2. Syntax highlighting for code blocks
   3. A JavaScript copy of the Rill lexer (same rules and messages as lexer.c)
   4. A JavaScript copy of the Rill expression parser + SVG tree drawing
   5. Slide animations and live demos
   ========================================================================== */

(function () {
    "use strict";

    /* ----------------------------------------------------------------------
       1. Navigation
       ---------------------------------------------------------------------- */

    const slides = Array.from(document.querySelectorAll(".slide"));
    const tabs = Array.from(document.querySelectorAll(".sections a"));
    const counter = document.querySelector(".counter");
    let current = 0;

    function sectionOf(slide) {
        return Number(slide.dataset.section);
    }

    function slidesInSection(n) {
        return slides.filter((s) => sectionOf(s) === n);
    }

    function goTo(index) {
        const i = Math.max(0, Math.min(slides.length - 1, index));
        slides[i].scrollIntoView({ behavior: "smooth", block: "start" });
    }

    function goToSection(n) {
        const first = slidesInSection(n)[0];
        if (first) goTo(slides.indexOf(first));
    }

    function setActive(index) {
        current = index;
        const slide = slides[index];
        const section = sectionOf(slide);

        slides.forEach((s, i) => s.classList.toggle("is-active", i === index));

        tabs.forEach((tab) => {
            const n = Number(tab.dataset.section);
            const group = slidesInSection(n);
            const bar = tab.querySelector(".bar");
            tab.classList.toggle("active", n === section);

            let done = 0;
            if (n < section) done = group.length;
            if (n === section) done = group.indexOf(slide) + 1;
            bar.style.width = (76 * done) / group.length + "%";
        });

        counter.innerHTML =
            "<b>" + String(index + 1).padStart(2, "0") + "</b> / " + String(slides.length).padStart(2, "0");

        slide.dispatchEvent(new CustomEvent("slide:enter"));
    }

    /* The current slide is the one whose top is closest to the top bar.
       Worked out from the scroll position, so it is right even after a jump. */
    const topbar = document.querySelector(".topbar");
    function slideAtScroll() {
        const y = window.scrollY + topbar.offsetHeight;
        let best = 0;
        slides.forEach((s, i) => {
            if (Math.abs(s.offsetTop - y) < Math.abs(slides[best].offsetTop - y)) best = i;
        });
        return best;
    }

    let scrollQueued = false;
    function onScroll() {
        if (scrollQueued) return;
        scrollQueued = true;
        requestAnimationFrame(() => {
            scrollQueued = false;
            const i = slideAtScroll();
            if (i !== current || !slides[i].classList.contains("is-active")) setActive(i);
        });
    }
    window.addEventListener("scroll", onScroll, { passive: true });
    window.addEventListener("resize", onScroll);

    document.querySelectorAll("[data-goto]").forEach((link) => {
        link.addEventListener("click", (event) => {
            event.preventDefault();
            goToSection(Number(link.dataset.goto));
        });
    });

    document.addEventListener("keydown", (event) => {
        const typing = /^(INPUT|TEXTAREA)$/.test(document.activeElement.tagName);
        if (typing) {
            if (event.key === "Escape") document.activeElement.blur();
            return;
        }
        if (event.metaKey || event.ctrlKey || event.altKey) return;

        const key = event.key;
        if (key === "ArrowDown" || key === "PageDown" || key === "ArrowRight" || key === " ") {
            event.preventDefault();
            goTo(current + 1);
        } else if (key === "ArrowUp" || key === "PageUp" || key === "ArrowLeft") {
            event.preventDefault();
            goTo(current - 1);
        } else if (key === "Home") {
            event.preventDefault();
            goTo(0);
        } else if (key === "End") {
            event.preventDefault();
            goTo(slides.length - 1);
        } else if (/^[1-5]$/.test(key)) {
            goToSection(Number(key));
        }
    });

    /* ----------------------------------------------------------------------
       2. Syntax highlighting
       ---------------------------------------------------------------------- */

    function escapeHtml(s) {
        return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
    }

    function span(cls, text) {
        return '<span class="' + cls + '">' + escapeHtml(text) + "</span>";
    }

    const RILL_KEYWORDS = new Set([
        "make", "set", "show", "read", "when", "otherwise", "repeat", "as",
        "break", "skip", "and", "or", "not",
    ]);
    const RILL_TYPES = new Set(["number", "decimal", "text", "flag"]);

    function highlightRill(src) {
        const re = /(\/\/[^\n]*|\/\*[\s\S]*?\*\/)|("(?:[^"\\\n]|\\.)*"?)|(\b\d+(?:\.\d+)?\b)|([A-Za-z_]\w*)|([:{}])|(==|!=|<=|>=|[-+*/%=<>()])/g;
        let out = "";
        let last = 0;
        let m;
        while ((m = re.exec(src))) {
            out += escapeHtml(src.slice(last, m.index));
            last = re.lastIndex;
            if (m[1]) out += span("t-com", m[1]);
            else if (m[2]) out += span("t-str", m[2]);
            else if (m[3]) out += span("t-num", m[3]);
            else if (m[4]) {
                if (RILL_KEYWORDS.has(m[4])) out += span("t-kw", m[4]);
                else if (RILL_TYPES.has(m[4])) out += span("t-ty", m[4]);
                else if (m[4] === "true" || m[4] === "false") out += span("t-lit", m[4]);
                else out += escapeHtml(m[4]);
            } else if (m[5]) out += span("t-punct", m[5]);
            else out += span("t-op", m[6]);
        }
        return out + escapeHtml(src.slice(last));
    }

    const C_KEYWORDS = new Set([
        "if", "else", "for", "while", "return", "switch", "case", "default", "break",
        "continue", "goto", "typedef", "struct", "enum", "union", "static", "const", "sizeof",
    ]);
    const C_TYPES = new Set([
        "bool", "char", "int", "long", "double", "void", "size_t", "Token", "TokenKind",
        "TokenList", "SourceLoc", "Lexer", "Parser", "Expr", "Stmt", "Program", "Operator",
    ]);

    function highlightC(src) {
        const re = /(\/\*[\s\S]*?\*\/|\/\/[^\n]*)|("(?:[^"\\\n]|\\.)*"|'(?:[^'\\\n]|\\.)*')|(\b\d+\b)|([A-Za-z_]\w*)(\s*\()?/g;
        let out = "";
        let last = 0;
        let m;
        while ((m = re.exec(src))) {
            out += escapeHtml(src.slice(last, m.index));
            last = re.lastIndex;
            if (m[1]) out += span("t-com", m[1]);
            else if (m[2]) out += span("t-str", m[2]);
            else if (m[3]) out += span("t-num", m[3]);
            else {
                const word = m[4];
                const call = m[5] || "";
                if (C_KEYWORDS.has(word)) out += span("t-kw", word);
                else if (C_TYPES.has(word)) out += span("t-ty", word);
                else if (/^TOK_/.test(word)) out += span("t-lit", word);
                else if (call) out += span("t-fn", word);
                else out += escapeHtml(word);
                out += escapeHtml(call);
            }
        }
        return out + escapeHtml(src.slice(last));
    }

    function highlightEbnf(src) {
        return src
            .split("\n")
            .map((line) => {
                const re = /^(\s*)([a-z]+)(\s*=)|("[^"]*")|(\b[A-Z_]{2,}\b)|([{}\[\]|()])|(;)/g;
                let out = "";
                let last = 0;
                let m;
                while ((m = re.exec(line))) {
                    out += escapeHtml(line.slice(last, m.index));
                    last = re.lastIndex;
                    if (m[2]) out += m[1] + span("rule-name", m[2]) + span("eq", m[3]);
                    else if (m[4]) out += span("t", m[4]);
                    else if (m[5]) out += span("t", m[5]);
                    else if (m[6]) out += span("meta", m[6]);
                    else out += span("eq", m[7]);
                }
                return out + escapeHtml(line.slice(last));
            })
            .join("\n");
    }

    const AST_STATEMENTS = new Set([
        "Program", "Make", "Set", "Show", "Read", "When", "Branch", "Body",
        "Otherwise", "RepeatWhile", "RepeatCount", "Break", "Skip",
    ]);

    /* `rill ast` output: indentation becomes guide lines. */
    function highlightAst(src) {
        return src
            .split("\n")
            .map((line) => {
                const indent = line.match(/^ */)[0].length / 2;
                const rest = line.trim();
                const space = rest.indexOf(" ");
                const name = space < 0 ? rest : rest.slice(0, space);
                const value = space < 0 ? "" : rest.slice(space);
                const guides = "│ ".repeat(indent);
                return (
                    span("g", guides) +
                    span(AST_STATEMENTS.has(name) ? "s" : "n", name) +
                    span("v", value)
                );
            })
            .join("\n");
    }

    document.querySelectorAll("pre[data-lang]").forEach((pre) => {
        const src = pre.textContent.replace(/^\n/, "").replace(/\s+$/, "");
        const lang = pre.dataset.lang;
        if (lang === "rill") pre.innerHTML = highlightRill(src);
        else if (lang === "c") pre.innerHTML = highlightC(src);
        else if (lang === "ebnf") pre.innerHTML = highlightEbnf(src);
        else if (lang === "ast") pre.innerHTML = highlightAst(src);
    });

    /* ----------------------------------------------------------------------
       3. The Rill lexer, in JavaScript (mirrors compiler/lexer/lexer.c)
       ---------------------------------------------------------------------- */

    const KEYWORDS = {
        make: "MAKE", set: "SET", show: "SHOW", read: "READ", when: "WHEN",
        otherwise: "OTHERWISE", repeat: "REPEAT", as: "AS", break: "BREAK", skip: "SKIP",
        and: "AND", or: "OR", not: "NOT", true: "TRUE", false: "FALSE",
        number: "NUMBER", decimal: "DECIMAL", text: "TEXT", flag: "FLAG",
    };

    const SYMBOLS = {
        "+": "PLUS", "-": "MINUS", "*": "STAR", "/": "SLASH", "%": "PERCENT",
        "(": "LPAREN", ")": "RPAREN", "{": "LBRACE", "}": "RBRACE", ":": "COLON",
        "=": "ASSIGN", "==": "EQUAL", "!=": "NOT_EQUAL",
        "<": "LESS", "<=": "LESS_EQUAL", ">": "GREATER", ">=": "GREATER_EQUAL",
    };

    const MAX_NUMBER = 9223372036854775807n;

    function tokenClass(kind) {
        if (kind === "EOF") return "eof";
        if (kind === "IDENTIFIER") return "ident";
        if (/_LITERAL$/.test(kind)) return "literal";
        if (Object.values(KEYWORDS).includes(kind)) return "keyword";
        if (/^(LPAREN|RPAREN|LBRACE|RBRACE|COLON)$/.test(kind)) return "punct";
        return "op";
    }

    function lex(source) {
        const chars = Array.from(source);
        const tokens = [];
        let pos = 0;
        let line = 1;
        let col = 1;

        const peek = (k = 0) => chars[pos + k] || "";
        const isDigit = (c) => c >= "0" && c <= "9";
        const isStart = (c) => /^[A-Za-z_]$/.test(c);
        const isPart = (c) => /^[A-Za-z0-9_]$/.test(c);

        function advance() {
            const c = chars[pos++];
            if (c === "\n") {
                line++;
                col = 1;
            } else {
                col++;
            }
            return c;
        }

        function fail(l, c, message) {
            return { tokens, error: { line: l, col: c, message } };
        }

        function add(kind, start, l, c, extra) {
            tokens.push(Object.assign({ kind, lexeme: chars.slice(start, pos).join(""), line: l, col: c, start, end: pos }, extra));
        }

        for (;;) {
            /* whitespace and comments */
            for (;;) {
                const c = peek();
                if (c === " " || c === "\t" || c === "\r" || c === "\n") {
                    advance();
                } else if (c === "/" && peek(1) === "/") {
                    while (peek() && peek() !== "\n") advance();
                } else if (c === "/" && peek(1) === "*") {
                    const l = line, cc = col;
                    advance();
                    advance();
                    while (peek() && !(peek() === "*" && peek(1) === "/")) advance();
                    if (!peek()) return fail(l, cc, "this comment is never closed: add '*/' to end it");
                    advance();
                    advance();
                } else {
                    break;
                }
            }
            if (!peek()) break;

            const start = pos;
            const l = line;
            const c0 = col;
            const c = peek();

            if (isStart(c)) {
                while (isPart(peek())) advance();
                const word = chars.slice(start, pos).join("");
                add(KEYWORDS[word] || "IDENTIFIER", start, l, c0);
                continue;
            }

            if (isDigit(c)) {
                const letterAfter = () => {
                    while (isPart(peek())) advance();
                    const word = chars.slice(start, pos).join("");
                    return fail(l, c0, "'" + word + "' is not a valid number: a number cannot be followed directly by a letter or '_' (names must start with a letter or '_')");
                };
                while (isDigit(peek())) advance();
                if (peek() !== ".") {
                    if (isStart(peek())) return letterAfter();
                    const digits = chars.slice(start, pos).join("");
                    if (BigInt(digits) > MAX_NUMBER) {
                        return fail(l, c0, "the number " + digits + " is too large (the largest number is 9223372036854775807)");
                    }
                    add("NUMBER_LITERAL", start, l, c0);
                    continue;
                }
                advance();
                if (!isDigit(peek())) {
                    const text = chars.slice(start, pos).join("");
                    return fail(l, c0, "'" + text + "' is not a valid decimal: write at least one digit after the point (e.g. " + text + "0)");
                }
                while (isDigit(peek())) advance();
                if (isStart(peek())) return letterAfter();
                add("DECIMAL_LITERAL", start, l, c0);
                continue;
            }

            if (c === '"') {
                advance();
                let value = "";
                for (;;) {
                    const ch = peek();
                    if (!ch || ch === "\n" || ch === "\r") {
                        return fail(l, c0, "this text is missing its closing '\"' (text must end on the same line)");
                    }
                    if (ch === '"') break;
                    if (ch === "\\") {
                        const el = line, ec = col;
                        advance();
                        const e = peek();
                        const map = { '"': '"', "\\": "\\", n: "\n", t: "\t" };
                        if (!(e in map)) {
                            return fail(el, ec, "unknown escape '\\" + e + "' in text (use \\\" \\\\ \\n or \\t)");
                        }
                        value += map[e];
                        advance();
                        continue;
                    }
                    value += advance();
                }
                advance();
                add("TEXT_LITERAL", start, l, c0, { value });
                continue;
            }

            const two = c + peek(1);
            if (peek(1) && SYMBOLS[two]) {
                advance();
                advance();
                add(SYMBOLS[two], start, l, c0);
                continue;
            }
            if (SYMBOLS[c]) {
                advance();
                add(SYMBOLS[c], start, l, c0);
                continue;
            }
            if (c === "!") {
                return fail(l, c0, "unexpected character '!': use '!=' for 'not equal', or 'not' to reverse a flag");
            }
            if (c === "." && isDigit(peek(1)) && !(pos > 0 && isDigit(chars[pos - 1]))) {
                return fail(l, c0, "a decimal needs a digit before the point (write 0.5, not .5)");
            }
            if (c.charCodeAt(0) >= 128) {
                return fail(l, c0, "unexpected non-ASCII character: such characters are only allowed in text and comments");
            }
            return fail(l, c0, "unexpected character '" + c + "'");
        }

        tokens.push({ kind: "EOF", lexeme: "", line, col, start: pos, end: pos });
        return { tokens, error: null };
    }

    /* ----------------------------------------------------------------------
       4. Expression parser (mirrors the expression part of parser.c)
       ---------------------------------------------------------------------- */

    function describe(token) {
        if (token.kind === "EOF") return "the end of the expression";
        return "'" + token.lexeme + "'";
    }

    function parseExpressionSource(source) {
        const lexed = lex(source);
        if (lexed.error) return { error: "lexical error: " + lexed.error.message };

        const tokens = lexed.tokens;
        let pos = 0;
        const cur = () => tokens[pos];
        const check = (...kinds) => kinds.includes(cur().kind);

        function SyntaxErr(message) {
            this.message = message;
        }
        const expected = (what) => {
            throw new SyntaxErr("syntax error: expected " + what + ", found " + describe(cur()));
        };

        const binary = (op, left, right) => ({ label: op, op: true, children: [left, right] });

        function leftAssoc(next, kinds) {
            return function () {
                let left = next();
                while (check(...kinds)) {
                    const op = tokens[pos++].lexeme;
                    left = binary(op, left, next());
                }
                return left;
            };
        }

        function primary() {
            const t = cur();
            switch (t.kind) {
                case "NUMBER_LITERAL":
                    pos++;
                    return { label: t.lexeme, kind: "Number", children: [] };
                case "DECIMAL_LITERAL":
                    pos++;
                    return { label: t.lexeme, kind: "Decimal", children: [] };
                case "TEXT_LITERAL":
                    pos++;
                    return { label: t.lexeme, kind: "Text", children: [] };
                case "TRUE":
                case "FALSE":
                    pos++;
                    return { label: t.lexeme, kind: "Flag", children: [] };
                case "IDENTIFIER":
                    pos++;
                    return { label: t.lexeme, kind: "Variable", children: [] };
                case "LPAREN": {
                    pos++;
                    const inner = expression();
                    if (!check("RPAREN")) expected("')' to close the '(' at line " + t.line + ", column " + t.col);
                    pos++;
                    return inner;
                }
                default:
                    return expected("a value (a number, a text, true, false, a variable or '(')");
            }
        }

        function unary() {
            if (!check("MINUS")) return primary();
            pos++;
            return { label: "-", op: true, children: [unary()] };
        }

        const multiplicative = leftAssoc(unary, ["STAR", "SLASH", "PERCENT"]);
        const additive = leftAssoc(multiplicative, ["PLUS", "MINUS"]);
        const comparison = leftAssoc(additive, ["EQUAL", "NOT_EQUAL", "LESS", "GREATER", "LESS_EQUAL", "GREATER_EQUAL"]);

        function not() {
            if (!check("NOT")) return comparison();
            pos++;
            return { label: "not", op: true, children: [not()] };
        }

        const and = leftAssoc(not, ["AND"]);
        const or = leftAssoc(and, ["OR"]);
        function expression() {
            return or();
        }

        try {
            if (check("EOF")) expected("a value (a number, a text, true, false, a variable or '(')");
            const tree = expression();
            if (!check("EOF")) {
                return { error: "syntax error: unexpected " + describe(cur()) + " after the end of the expression" };
            }
            return { tree };
        } catch (e) {
            if (e instanceof SyntaxErr) return { error: e.message };
            throw e;
        }
    }

    /* Draw a tree into an <svg>. Leaves are placed left to right; a parent
       sits centred above its children. */
    function drawTree(svg, tree) {
        const NS = "http://www.w3.org/2000/svg";
        const GAP = 22;
        const LEVEL = 82;
        let cursor = 0;
        let maxDepth = 0;
        const nodes = [];

        function width(n) {
            return Math.max(n.op ? 46 : 58, n.label.length * 10 + 28);
        }

        (function place(n, depth) {
            n.w = width(n);
            n.h = n.op ? 38 : 48;
            n.depth = depth;
            n.y = depth * LEVEL;
            maxDepth = Math.max(maxDepth, depth);
            nodes.push(n);
            if (n.children.length === 0) {
                n.x = cursor + n.w / 2;
                cursor += n.w + GAP;
            } else {
                n.children.forEach((c) => place(c, depth + 1));
                n.x = (n.children[0].x + n.children[n.children.length - 1].x) / 2;
            }
        })(tree, 0);

        const minX = Math.min(...nodes.map((n) => n.x - n.w / 2)) - 10;
        const maxX = Math.max(...nodes.map((n) => n.x + n.w / 2)) + 10;
        const height = maxDepth * LEVEL + 60;
        const viewWidth = Math.max(maxX - minX, 260);
        const shift = (viewWidth - (maxX - minX)) / 2;
        svg.setAttribute("viewBox", [minX - shift, -30, viewWidth, height].join(" "));
        svg.setAttribute("preserveAspectRatio", "xMidYMid meet");
        svg.innerHTML = "";

        const make = (tag, attrs) => {
            const el = document.createElementNS(NS, tag);
            Object.entries(attrs).forEach(([k, v]) => el.setAttribute(k, v));
            return el;
        };

        nodes.forEach((n) => {
            n.children.forEach((c) => {
                const y1 = n.y + n.h / 2;
                const y2 = c.y - c.h / 2;
                const mid = (y1 + y2) / 2;
                const path = make("path", {
                    class: "edge pop",
                    d: "M" + n.x + "," + y1 + " C" + n.x + "," + mid + " " + c.x + "," + mid + " " + c.x + "," + y2,
                    style: "--d:" + c.depth * 110 + "ms",
                });
                svg.appendChild(path);
            });
        });

        nodes.forEach((n) => {
            const g = make("g", {
                class: "node pop" + (n.op ? " op" : ""),
                transform: "translate(" + n.x + "," + n.y + ")",
                style: "--d:" + n.depth * 110 + "ms",
            });
            g.appendChild(make("rect", { x: -n.w / 2, y: -n.h / 2, width: n.w, height: n.h, rx: n.op ? 19 : 8 }));
            if (n.op) {
                const t = make("text", { x: 0, y: 1 });
                t.textContent = n.label;
                g.appendChild(t);
            } else {
                const t = make("text", { x: 0, y: -7 });
                t.textContent = n.label;
                const k = make("text", { x: 0, y: 12, class: "kind" });
                k.textContent = n.kind;
                g.appendChild(t);
                g.appendChild(k);
            }
            svg.appendChild(g);
        });
    }

    /* ----------------------------------------------------------------------
       5. Slide animations and demos
       ---------------------------------------------------------------------- */

    /* Slide "From characters to tokens": light up each lexeme, then show its token. */
    document.querySelectorAll("[data-scan]").forEach((box) => {
        const source = box.dataset.scan;
        const charsEl = box.querySelector(".chars");
        const tokensEl = box.querySelector(".tokens");
        const { tokens } = lex(source);
        const real = tokens.filter((t) => t.kind !== "EOF");

        const cells = Array.from(source).map((ch) => {
            const cell = document.createElement("div");
            cell.className = "char" + (ch === " " ? " space" : "");
            cell.textContent = ch === " " ? "␣" : ch;
            charsEl.appendChild(cell);
            return cell;
        });

        const chips = real.map((t) => {
            const chip = document.createElement("div");
            chip.className = "tok " + tokenClass(t.kind);
            chip.innerHTML = '<span class="lx">' + escapeHtml(t.lexeme) + '</span><span class="k">' + t.kind + "</span>";
            tokensEl.appendChild(chip);
            return chip;
        });

        let timer = null;
        function run() {
            clearTimeout(timer);
            cells.forEach((c) => c.classList.remove("lit"));
            chips.forEach((c) => c.classList.remove("show"));
            let i = 0;
            (function step() {
                cells.forEach((c) => c.classList.remove("lit"));
                if (i === real.length) {
                    timer = setTimeout(run, 2600);
                    return;
                }
                const t = real[i];
                for (let k = t.start; k < t.end; k++) cells[k].classList.add("lit");
                chips[i].classList.add("show");
                i++;
                timer = setTimeout(step, 650);
            })();
        }
        const slide = box.closest(".slide");
        slide.addEventListener("slide:enter", run);
    });

    /* Mini token rows written as data-tokens="make number age = 20 :" */
    document.querySelectorAll("[data-tokens]").forEach((el) => {
        const { tokens } = lex(el.dataset.tokens);
        tokens
            .filter((t) => t.kind !== "EOF")
            .forEach((t, i) => {
                const chip = document.createElement("div");
                chip.className = "tok reveal " + tokenClass(t.kind);
                chip.style.setProperty("--i", i + 2);
                chip.innerHTML = '<span class="lx">' + escapeHtml(t.lexeme) + '</span><span class="k">' + t.kind + "</span>";
                el.appendChild(chip);
            });
    });

    /* Finite automata: trace a word through the states, one character at a time. */
    document.querySelectorAll("[data-trace]").forEach((fa) => {
        const steps = fa.dataset.trace.split(" ");
        const input = fa.parentElement.querySelector(".trace-input");
        const states = fa.querySelectorAll(".state");
        let timer = null;
        function run() {
            clearTimeout(timer);
            let i = 0;
            (function step() {
                states.forEach((s) => s.classList.remove("hot"));
                const [stateId, upto] = steps[i].split(":");
                fa.querySelector("#" + stateId).classList.add("hot");
                if (input) {
                    const word = input.dataset.word;
                    const n = Number(upto);
                    input.innerHTML = '<span class="cyan">' + escapeHtml(word.slice(0, n)) + '</span><span class="dim">' + escapeHtml(word.slice(n)) + "</span>";
                }
                i++;
                timer = setTimeout(i < steps.length ? step : run, i < steps.length ? 800 : 2000);
            })();
        }
        fa.closest(".slide").addEventListener("slide:enter", run);
    });

    /* Static trees (ambiguity slide) */
    document.querySelectorAll("svg[data-tree]").forEach((svg) => {
        const spec = svg.dataset.tree;
        if (spec.startsWith("expr:")) {
            const result = parseExpressionSource(spec.slice(5));
            if (result.tree) drawTree(svg, result.tree);
        } else {
            drawTree(svg, JSON.parse(spec));
        }
    });

    /* Re-trigger tree animations when a slide is shown again */
    slides.forEach((slide) => {
        slide.addEventListener("slide:enter", () => {
            slide.querySelectorAll("svg.tree").forEach((svg) => {
                svg.querySelectorAll(".pop").forEach((el) => {
                    el.classList.remove("pop");
                    void el.getBoundingClientRect();
                    el.classList.add("pop");
                });
            });
        });
    });

    /* Live tokenizer */
    const lexInput = document.getElementById("lex-input");
    if (lexInput) {
        const body = document.getElementById("lex-output");
        const status = document.getElementById("lex-status");
        const presets = document.querySelectorAll("#lex-presets button");

        function renderTokens() {
            const { tokens, error } = lex(lexInput.value);
            let html = '<table class="token-table"><thead><tr><th>POSITION</th><th>KIND</th><th>LEXEME</th></tr></thead><tbody>';
            tokens.forEach((t, i) => {
                const delay = Math.min(i, 30) * 18;
                html +=
                    '<tr class="' + tokenClass(t.kind) + '" style="animation-delay:' + delay + 'ms">' +
                    '<td class="pos">' + t.line + ":" + t.col + "</td>" +
                    '<td class="kind">' + t.kind + "</td>" +
                    "<td>" + escapeHtml(t.lexeme) + "</td></tr>";
            });
            html += "</tbody></table>";
            if (error) {
                html =
                    '<div class="error-box"><span class="where">' + error.line + ":" + error.col +
                    "</span> lexical error: " + escapeHtml(error.message) + "</div>" + html;
                status.className = "status err";
                status.textContent = "stopped at " + error.line + ":" + error.col;
            } else {
                status.className = "status ok";
                status.textContent = tokens.length + " tokens";
            }
            body.innerHTML = html;
        }

        presets.forEach((button) => {
            button.addEventListener("click", () => {
                presets.forEach((b) => b.classList.remove("active"));
                button.classList.add("active");
                lexInput.value = button.dataset.src.replace(/\\n/g, "\n");
                renderTokens();
            });
        });
        lexInput.addEventListener("input", () => {
            presets.forEach((b) => b.classList.remove("active"));
            renderTokens();
        });
        lexInput.addEventListener("keydown", (event) => {
            if (event.key === "Tab") {
                event.preventDefault();
                const s = lexInput.selectionStart;
                lexInput.setRangeText("    ", s, lexInput.selectionEnd, "end");
                renderTokens();
            }
        });
        renderTokens();
    }

    /* Live expression tree */
    const exprInput = document.getElementById("expr-input");
    if (exprInput) {
        const svg = document.getElementById("expr-tree");
        const message = document.getElementById("expr-message");
        const presets = document.querySelectorAll("#expr-presets button");

        function renderExpr() {
            const result = parseExpressionSource(exprInput.value);
            if (result.error) {
                svg.style.display = "none";
                message.style.display = "";
                message.textContent = result.error;
            } else {
                svg.style.display = "";
                message.style.display = "none";
                drawTree(svg, result.tree);
            }
        }

        presets.forEach((button) => {
            button.addEventListener("click", () => {
                presets.forEach((b) => b.classList.remove("active"));
                button.classList.add("active");
                exprInput.value = button.textContent;
                renderExpr();
            });
        });
        exprInput.addEventListener("input", () => {
            presets.forEach((b) => b.classList.remove("active"));
            renderExpr();
        });
        renderExpr();
    }

    /* Activate the first visible slide only now, after every slide has its listeners. */
    setActive(slideAtScroll());
})();
