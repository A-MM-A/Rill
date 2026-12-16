/* Rill · final presentation.
   The deck is a list of slides, and each slide has a number of steps.
   Everything on screen depends only on (slide, step), so going back, replaying
   and reloading always give the right picture. */

// Optional: put the six presenters' names here and they appear on the title slide.
const PRESENTERS = ["", "", "", "", "", ""];

// Scrolling: the starting values. The settings panel (press S) changes them
// while presenting, and this browser remembers what you chose there.
const SCROLL_DEFAULTS = {
    distance: 100,   // how far to scroll for one step; one notch of a mouse wheel is about 100-120
    pause: 400,      // shortest time between two steps, in milliseconds
};

const $ = (s, root = document) => root.querySelector(s);
const $$ = (s, root = document) => [...root.querySelectorAll(s)];
const REDUCED = matchMedia("(prefers-reduced-motion: reduce)").matches;

/* ---------- Small SVG helpers ---------- */

function svg(tag, attrs = {}, parent, text) {
    const node = document.createElementNS("http://www.w3.org/2000/svg", tag);
    for (const [k, v] of Object.entries(attrs)) node.setAttribute(k, v);
    if (text !== undefined) node.textContent = text;
    if (parent) parent.append(node);
    return node;
}
const group = (parent, cls, attrs = {}) => svg("g", { class: cls, ...attrs }, parent);
const step = (n, delay = 0) => ({ "data-at": n, style: `--d:${delay}s` });

function arrowHead(root, id, colour) {
    const m = svg("marker", { id, viewBox: "0 0 10 10", refX: 9, refY: 5, markerWidth: 7, markerHeight: 7, orient: "auto-start-reverse" }, svg("defs", {}, root));
    svg("path", { d: "M0,0 L10,5 L0,10 z", fill: colour }, m);
}

// A tree node: a rounded box with centred text.
function treeNode(root, x, y, text, cls = "", attrs = {}) {
    const g = group(root, `t-node ${cls}`, attrs);
    const w = cls.includes("op") ? 42 : Math.max(44, text.length * 9.2 + 20), h = cls.includes("op") ? 42 : 34;
    svg("rect", { x: x - w / 2, y: y - h / 2, width: w, height: h, rx: cls.includes("op") ? 21 : 8 }, g);
    svg("text", { x, y: y + 1 }, g, text);
    return g;
}
const treeEdge = (root, x1, y1, x2, y2, attrs = {}) => svg("line", { class: "t-edge " + (attrs.class || ""), x1, y1, x2, y2, ...attrs, ...(attrs.class ? { class: "t-edge " + attrs.class } : {}) }, root);

/* ---------- Syntax colouring ---------- */

function colour(code, lang) {
    const keys = lang === "rill" ? /^(make|set|show|read|when|otherwise|repeat|as)$/ : /^(if|else|for|return|printf)$/;
    const types = lang === "rill" ? /^(number|decimal|text|flag)$/ : /^(long|double|bool|char|int)$/;
    return code.replace(/"[^"]*"|[A-Za-z_]\w*|[<>&]|[(){}:;]/g, (w) => {
        const safe = w.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
        const cls = w[0] === '"' ? "s" : keys.test(w) ? "k" : types.test(w) ? "ty" : /^[(){}:;]$/.test(w) ? "p" : "";
        return cls ? `<span class="${cls}">${safe}</span>` : safe;
    });
}
$$("pre.code").forEach((pre) => {
    const hot = $("mark", pre)?.textContent;
    pre.innerHTML = pre.textContent.split("\n").map((l) => `<span class="cl${l === hot ? " hot" : ""}">${colour(l, pre.dataset.lang)}</span>`).join("");
});

/* ---------- Timers: cancelled on every step change ---------- */

let timers = [];
const later = (ms, fn) => timers.push(setTimeout(fn, REDUCED ? 0 : ms));
const stopTimers = () => { timers.forEach(clearTimeout); timers = []; };

const hooks = {};   // slide id -> function (step, instant)

/* ---------- Title and last slide: the stream ---------- */

const STAGES = ["Lexical", "Syntax", "Semantic", "Intermediate", "Optimisation", "Target code"];
function drawStream(id, labels) {
    const root = $(id), y = (i) => (i % 2 ? 48 : 26), x = (i) => 75 + i * 142;
    let d = "M-40,40 ";
    d += `C0,40 30,${y(0)} ${x(0)},${y(0)} `;
    for (let i = 1; i < 6; i++) d += `C${x(i) - 71},${y(i - 1)} ${x(i) - 71},${y(i)} ${x(i)},${y(i)} `;
    d += `C830,${y(5)} 860,36 900,36`;
    svg("path", { class: "stream-line", d }, root);
    svg("path", { class: "stream-flow", d }, root);
    STAGES.forEach((name, i) => {
        svg("circle", { class: "stream-node", cx: x(i), cy: y(i), r: labels ? 15 : 8 }, root);
        if (!labels) return;
        svg("text", { x: x(i), y: y(i) + 5, "text-anchor": "middle", style: "font:600 14px var(--mono);fill:var(--cyan)" }, root, i + 1);
        svg("text", { x: x(i), y: 88, "text-anchor": "middle", style: "font-size:15.5px;font-weight:600" }, root, name);
        svg("text", { x: x(i), y: 108, "text-anchor": "middle", style: "font-size:13px;fill:var(--muted)" }, root, PRESENTERS[i]);
    });
}
drawStream("#stream", true);
drawStream("#stream-end", false);

/* ---------- 1 · Scanner ---------- */

const LINE = "make decimal total = count + rate * 60:";
const TOKENS = [["make", "MAKE"], ["decimal", "DECIMAL"], ["total", "IDENTIFIER"], ["=", "ASSIGN"], ["count", "IDENTIFIER"],
                ["+", "PLUS"], ["rate", "IDENTIFIER"], ["*", "STAR"], ["60", "NUMBER_LITERAL"], [":", "COLON"]];
{
    const root = $("#scan-svg"), cw = 22, perChar = 4.7 / LINE.length;
    const cells = group(root, "");
    [...LINE].forEach((c, i) => {
        const isRate = i >= 29 && i < 33;
        const g = group(cells, `ch ${c === " " ? "" : "w"} ${isRate ? "" : "dimmable"}`, { style: `--d:${(i * perChar).toFixed(2)}s` });
        svg("rect", { x: 2 + i * cw, y: 22, width: cw - 2, height: 40, rx: 4 }, g);
        svg("text", { x: 2 + i * cw + (cw - 2) / 2, y: 49 }, g, c);
    });
    svg("rect", { class: "scanhead", x: 0, y: 16, width: cw + 2, height: 52, rx: 6 }, root);

    let at = 0;
    TOKENS.forEach(([lexeme, kind], i) => {
        at = LINE.indexOf(lexeme, at);
        const end = at + lexeme.length, cx = 1 + (at + lexeme.length / 2) * cw, w = 80, tx = 2 + i * 86.2 + w / 2;
        const g = group(root, "tok", step(1, (end * perChar).toFixed(2)));
        const inner = group(g, lexeme === "rate" ? "" : "dimmable");
        svg("path", { d: `M${cx},66 C${cx},115 ${tx},105 ${tx},150` }, inner);
        svg("rect", { x: tx - w / 2, y: 150, width: w, height: 62, rx: 8 }, inner);
        svg("text", { class: "lx", x: tx, y: 177 }, inner, lexeme);
        svg("text", { class: "kd", x: tx, y: 199 }, inner, kind);
        at = end;
    });

    const sum = group(root, "", { "data-only": 1, style: "--d:4.9s" });
    svg("text", { x: 430, y: 300, "text-anchor": "middle", style: "font:600 30px var(--font)" }, sum, "39 characters → 10 tokens");
    svg("text", { x: 430, y: 332, "text-anchor": "middle", style: "font:17px var(--font);fill:var(--muted)" }, sum, "spaces and comments are thrown away");

    [["Lexeme: the characters", "rate"], ["Pattern: the rule", "[A-Za-z_][A-Za-z0-9_]*"], ["Token: what the parser gets", "⟨IDENTIFIER, rate⟩"]].forEach(([h, v], i) => {
        const x = [2, 222, 552][i], w = [190, 300, 306][i];
        const g = group(root, "tri", step(2, 0.2 + i * 0.5));
        svg("rect", { x, y: 262, width: w, height: 88, rx: 10 }, g);
        svg("text", { class: "h", x: x + 18, y: 291 }, g, h);
        svg("text", { class: "v", x: x + 18, y: 326 }, g, v);
    });
}

/* ---------- 1 · Finite automaton ---------- */
{
    const root = $("#dfa-svg");
    arrowHead(root, "ah", "#a3aab3");
    const S = { q0: [60, 120], q1: [205, 120, "number"], q2: [350, 120], q3: [495, 120, "decimal"], q4: [205, 265, "identifier"] };
    const R = 29, edge = (d) => svg("path", { class: "edge", d, "marker-end": "url(#ah)" }, root);
    const label = (x, y, t) => svg("text", { class: "edge-l", x, y }, root, t);
    edge(`M5,120 L${60 - R - 2},120`);
    edge(`M${60 + R},120 L${205 - R - 2},120`); label(132, 108, "digit");
    edge(`M${205 + R},120 L${350 - R - 2},120`); label(277, 108, ".");
    edge(`M${350 + R},120 L${495 - R - 2},120`); label(422, 108, "digit");
    edge("M188,96 C165,42 245,42 222,96"); label(205, 44, "digit");
    edge("M478,96 C455,42 535,42 512,96"); label(495, 44, "digit");
    edge(`M82,140 L182,246`); label(82, 212, "letter or _");
    edge("M229,248 C292,222 292,308 229,282"); label(362, 270, "letter, digit or _");
    const node = {};
    for (const [id, [x, y, accepts]] of Object.entries(S)) {
        const g = node[id] = group(root, "st");
        svg("circle", { cx: x, cy: y, r: R }, g);
        if (accepts) svg("circle", { cx: x, cy: y, r: R - 5, style: "fill:none" }, g);
        svg("text", { x, y: y + 5 }, g, id);
        if (accepts) svg("text", { class: "lab", x, y: y + 49 }, g, accepts);
    }
    const dot = svg("circle", { class: "pulse", r: 8, cx: 0, cy: 0 }, root);
    const runs = [
        { text: "60", path: ["q0", "q1", "q1"], res: "Accepted: <code>NUMBER_LITERAL</code>" },
        { text: "2.5", path: ["q0", "q1", "q2", "q3"], res: "Accepted: <code>DECIMAL_LITERAL</code>" },
        { text: "5.", path: ["q0", "q1", "q2"], bad: true, res: "<b>lexical error</b> '5.' is not a valid decimal" },
    ];
    const tapes = runs.map((r, i) => {
        const div = document.createElement("div");
        div.className = "tape" + (r.bad ? " bad" : "");
        div.dataset.at = i + 1;
        div.innerHTML = `<div class="cells">${[...r.text].map((c) => `<span>${c}</span>`).join("")}</div><div class="res">${r.res}</div>`;
        $("#tapes").append(div);
        return div;
    });
    const show = (run, n) => {   // n characters read
        const id = run.path[n], [x, y] = S[id];
        Object.values(node).forEach((g) => g.classList.remove("here", "dead"));
        node[id].classList.add("here");
        dot.style.opacity = 1;
        dot.style.transform = `translate(${x}px, ${y - R - 2}px)`;
        $$(".cells span", tapes[runs.indexOf(run)]).forEach((c, i) => c.classList.toggle("read", i < n));
        if (n === run.text.length) {
            tapes[runs.indexOf(run)].classList.add("finished");
            if (run.bad) node[id].classList.add("dead");
        }
    };
    hooks.dfa = (s, instant) => {
        Object.values(node).forEach((g) => g.classList.remove("here", "dead"));
        dot.style.opacity = 0;
        tapes.forEach((t, i) => { t.classList.toggle("finished", i + 1 < s); $$("span", t).forEach((c) => c.classList.toggle("read", i + 1 < s)); });
        const run = runs[s - 1];
        if (!run) return;
        if (instant) return show(run, run.text.length);
        run.path.forEach((_, n) => later(250 + n * 850, () => show(run, n)));
    };
}

/* ---------- 2 · Parser ---------- */
{
    const row = $("#parse-tokens");
    TOKENS.forEach(([t]) => { const s = document.createElement("span"); s.textContent = t; row.append(s); });
    const cells = $$("span", row), used = { 1: [0, 1, 2, 3, 9], 2: [4, 5], 3: [6, 7, 8] };
    hooks.parse = (s) => cells.forEach((c, i) => {
        c.className = Object.entries(used).some(([k, list]) => k <= s && list.includes(i)) ? "used" : "";
        if (s === 4 && i === 9) c.className = "lost";
    });
    const r = $("#parse-svg");
    treeEdge(r, 260, 35, 260, 110, step(2));
    treeEdge(r, 260, 110, 160, 190, step(2, 0.5)); treeEdge(r, 260, 110, 360, 190, step(3));
    treeEdge(r, 360, 190, 285, 268, step(3, 0.5)); treeEdge(r, 360, 190, 435, 268, step(3, 0.5));
    treeNode(r, 260, 35, "make decimal total", "root", step(1, 0.2));
    treeNode(r, 260, 110, "+", "op", step(2, 0.2)); treeNode(r, 160, 190, "count", "", step(2, 0.7));
    treeNode(r, 360, 190, "*", "op", step(3, 0.2)); treeNode(r, 285, 268, "rate", "", step(3, 0.7)); treeNode(r, 435, 268, "60", "", step(3, 0.9));
}

/* ---------- 2 · Ambiguity ---------- */
{
    const draw = (id, top, low, leaves, side, lowVal, topVal) => {
        const r = $(id), lx = side === "left" ? 130 : 270, ox = side === "left" ? 290 : 110;
        treeEdge(r, 200, 50, lx, 130); treeEdge(r, 200, 50, ox, 130);
        treeEdge(r, lx, 130, lx - 60, 215); treeEdge(r, lx, 130, lx + 60, 215);
        treeNode(r, 200, 50, top, "op"); treeNode(r, lx, 130, low, "op"); treeNode(r, ox, 130, leaves[0]);
        treeNode(r, lx - 60, 215, leaves[1]); treeNode(r, lx + 60, 215, leaves[2]);
        svg("text", { class: "val", x: lx + 28, y: 134, ...step(2, 0.4) }, r, lowVal);
        svg("text", { class: "val", x: 228, y: 54, ...step(2, 1) }, r, topVal);
    };
    draw("#amb-a", "*", "+", ["60", "count", "rate"], "left", "= 12.5", "12.5 * 60");
    draw("#amb-b", "+", "*", ["count", "rate", "60"], "right", "= 150", "10 + 150");
}

/* ---------- 3 · Annotated parse tree: (3 + 4) x (5 + 6) = 77 ---------- */
{
    const r = $("#sdd-svg"), Y = (l) => 18 + l * 35;
    // [id, x, level, symbol, value, step, delay, parent]
    const N = [
        ["L", 290, 0, "L", "L.val = 77", 3, 1.3], ["E", 290, 1, "E", "E.val = 77", 3, 0.9, "L"], ["T", 290, 2, "T", "T.val = 77", 3, 0.4, "E"],
        ["T1", 150, 3, "T", "T.val = 7", 2, 2.6, "T"], ["F1", 150, 4, "F", "F.val = 7", 2, 2.2, "T1"], ["E1", 150, 5, "E", "E.val = 7", 2, 1.7, "F1"],
        ["E3", 85, 6, "E", "E.val = 3", 2, 0.9, "E1"], ["T3", 85, 7, "T", "T.val = 3", 2, 0.5, "E3"], ["F3", 85, 8, "F", "F.val = 3", 2, 0.1, "T3"], ["d3", 85, 9, "digit", "lexval = 3", 1, 0, "F3"],
        ["T4", 215, 6, "T", "T.val = 4", 2, 0.5, "E1"], ["F4", 215, 7, "F", "F.val = 4", 2, 0.1, "T4"], ["d4", 215, 8, "digit", "lexval = 4", 1, 0.25, "F4"],
        ["F2", 430, 3, "F", "F.val = 11", 2, 2.2, "T"], ["E2", 430, 4, "E", "E.val = 11", 2, 1.7, "F2"],
        ["E5", 365, 5, "E", "E.val = 5", 2, 0.9, "E2"], ["T5", 365, 6, "T", "T.val = 5", 2, 0.5, "E5"], ["F5", 365, 7, "F", "F.val = 5", 2, 0.1, "T5"], ["d5", 365, 8, "digit", "lexval = 5", 1, 0.5, "F5"],
        ["T6", 495, 5, "T", "T.val = 6", 2, 0.5, "E2"], ["F6", 495, 6, "F", "F.val = 6", 2, 0.1, "T6"], ["d6", 495, 7, "digit", "lexval = 6", 1, 0.75, "F6"],
    ];
    const at = Object.fromEntries(N.map((n) => [n[0], n]));
    N.forEach(([, x, l, , , , , p]) => p && treeEdge(r, at[p][1], Y(at[p][2]), x, Y(l)));
    [[290, 3, "×", "T"], [78, 5, "(", "F1"], [222, 5, ")", "F1"], [150, 6, "+", "E1"], [358, 4, "(", "F2"], [502, 4, ")", "F2"], [430, 5, "+", "E2"], [400, 1, "n", "L"]].forEach(([x, l, t, p]) => {
        treeEdge(r, at[p][1], Y(at[p][2]), x, Y(l) - 10);
        svg("rect", { x: x - 9, y: Y(l) - 11, width: 18, height: 22, fill: "#0b0d0f" }, r);
        svg("text", { class: "a-sym", x, y: Y(l) }, r, t);
    });
    N.forEach(([id, x, l, sym, val, s, d]) => {
        const g = group(r, "a-node" + (id === "L" ? " top" : ""), { "data-lit": s, style: `--d:${d}s` });
        svg("rect", { x: x - 46, y: Y(l) - 12, width: 92, height: 24, rx: 7 }, g);
        svg("text", { x, y: Y(l) + 1, "data-until": s }, g, sym);
        svg("text", { class: "v", x, y: Y(l) + 1, "data-at": s }, g, val);
    });
}

/* ---------- 3 · Types climb ---------- */
{
    const r = $("#types-svg");
    treeEdge(r, 290, 32, 290, 115, { class: "fade4" });
    treeEdge(r, 290, 115, 170, 215, { class: "fade4" }); treeEdge(r, 290, 115, 410, 200, { class: "fade4" });
    treeEdge(r, 410, 200, 320, 295); treeEdge(r, 410, 200, 480, 295);
    treeNode(r, 290, 32, "make decimal total", "root fade4"); treeNode(r, 290, 115, "+", "op fade4");
    treeNode(r, 170, 215, "count", "fade4"); treeNode(r, 410, 200, "*", "op bad4"); treeNode(r, 320, 295, "rate", "bad4"); treeNode(r, 480, 295, "60");
    const tag = (x, y, t, s, d, cls = "") => svg("text", { class: "ty-tag", x, y }, group(r, cls, step(s, d)), t);
    tag(211, 220, "number", 1, 0.2, "fade4"); tag(357, 300, "decimal", 1, 0.6, "hide4"); tag(508, 300, "number", 1, 1);
    svg("text", { class: "ty-tag", x: 357, y: 300, style: "fill:var(--error) !important;--d:0s", "data-at": 4 }, r, "text");
    const pill = (x, y, s, d) => treeNode(r, x, y, "int_to_float", "coerce hide4", step(s, d));
    pill(447, 250, 2, 0.3); tag(440, 196, "decimal", 2, 1, "fade4");
    pill(226, 168, 3, 0.3); tag(320, 111, "decimal", 3, 1, "fade4"); tag(392, 37, "✓ decimal fits", 3, 1.6, "fade4");
}

/* ---------- 4 · Why an IR: 20 wires collapse into 9 ---------- */
{
    const r = $("#ir-svg"), L = ["Rill", "C", "Java", "Pascal", "ML"], M = ["x86", "ARM", "MIPS", "SPARC"];
    const ly = (i) => 40 + i * 70, my = (i) => 55 + i * 83, wires = [];
    L.forEach((_, i) => M.forEach((_, j) => wires.push([svg("path", { class: "ir-wire" }, r), ly(i), my(j)])));
    const hub = group(r, "ir-hub", step(1, 0.5)); svg("circle", { cx: 290, cy: 180, r: 40 }, hub); svg("text", { x: 290, y: 181 }, hub, "IR");
    const box = (x, y, t, me) => { const g = group(r, "ir-box" + (me ? " me" : "")); svg("rect", { x: x - 48, y: y - 20, width: 96, height: 40, rx: 8 }, g); svg("text", { x, y: y + 1 }, g, t); };
    L.forEach((t, i) => box(60, ly(i), t, i === 0)); M.forEach((t, i) => box(510, my(i), t));
    const draw = (p) => wires.forEach(([path, y1, y2]) => {
        const my0 = (y1 + y2) / 2, cx = 285 + 5 * p, cy = my0 + (180 - my0) * p;
        path.setAttribute("d", `M108,${y1} L${cx},${cy} L462,${y2}`);
    });
    let current = 0;
    hooks["why-ir"] = (s, instant) => {
        const from = current, to = s ? 1 : 0, start = performance.now();
        if (instant || REDUCED || from === to) { current = to; return draw(to); }
        const frame = (now) => {
            const t = Math.min(1, (now - start) / 900);
            current = from + (to - from) * (1 - Math.pow(1 - t, 3));
            draw(current);
            if (t < 1) timers.push(setTimeout(() => requestAnimationFrame(frame), 0));
        };
        requestAnimationFrame(frame);
    };
    draw(0);
}

/* ---------- 4 · Tree -> three-address code ---------- */
{
    const r = $("#tac-svg");
    treeEdge(r, 190, 28, 190, 100); treeEdge(r, 190, 100, 90, 170); treeEdge(r, 190, 100, 285, 170);
    treeEdge(r, 90, 170, 90, 235); treeEdge(r, 285, 170, 215, 235); treeEdge(r, 285, 170, 335, 235); treeEdge(r, 335, 235, 335, 298);
    treeNode(r, 190, 28, "make decimal total", "root"); treeNode(r, 190, 100, "+", "op"); treeNode(r, 285, 170, "*", "op");
    treeNode(r, 90, 170, "int_to_float"); treeNode(r, 90, 235, "count"); treeNode(r, 215, 235, "rate"); treeNode(r, 335, 235, "int_to_float"); treeNode(r, 335, 298, "60");
    const badge = (x, y, t, d) => { const g = group(r, "t-badge", step(1, d)); svg("rect", { x: x - 15, y: y - 11, width: 30, height: 22, rx: 6 }, g); svg("text", { x, y: y + 1 }, g, t); };
    badge(380, 208, "t1", 0.2); badge(325, 160, "t2", 1.4); badge(90, 142, "t3", 2.6); badge(230, 90, "t4", 3.8);
    [["t1 = int_to_float(60)", "int_to_float", "60", "", "t1"], ["t2 = rate * t1", "*", "rate", "t1", "t2"], ["t3 = int_to_float(count)", "int_to_float", "count", "", "t3"],
     ["t4 = t3 + t2", "+", "t3", "t2", "t4"], ["total = t4", "=", "t4", "", "total"]].forEach(([code, ...q], i) => {
        const tr = document.createElement("tr");
        tr.innerHTML = `<td><span data-at="1" style="--d:${i * 1.2 + 0.3}s;display:inline-block">${code}</span></td>` + q.map((c) => `<td data-at="2" style="--d:${i * 0.12}s">${c}</td>`).join("");
        $("#quads").append(tr);
    });
}

/* ---------- 4 · Jumps ---------- */
{
    const r = $("#jump-svg");
    arrowHead(r, "ahc", "#22d3ee");
    const code = ["score = 75", "t1 = score >= 50", "ifFalse t1 goto L2", 'print "Pass"', "goto L1", "L2:", 'print "Fail"', "L1:"];
    const y = (i) => 24 + i * 43;
    const lines = code.map((t, i) => {
        const g = group(r, "j-line" + (t.endsWith(":") ? " lab" : ""));
        svg("rect", { x: 4, y: y(i) - 19, width: 300, height: 38, rx: 7 }, g);
        svg("text", { x: t.endsWith(":") ? 20 : 50, y: y(i) }, g, t);
        return g;
    });
    const arc = (a, b, w) => svg("path", { class: "j-arc", d: `M310,${y(a)} C${310 + w},${y(a)} ${310 + w},${y(b)} 312,${y(b)}`, "marker-end": "url(#ahc)" }, r);
    const toL2 = arc(2, 5, 90), toL1 = arc(4, 7, 150);
    const paths = { 1: [0, 1, 2, 3, 4, 7], 2: [0, 1, 2, 5, 6, 7] };
    hooks.jumps = (s, instant) => {
        $("text", lines[0]).textContent = s === 2 ? "score = 30" : "score = 75";
        $("#jumps pre .cl").innerHTML = colour(`make number score = ${s === 2 ? 30 : 75}:`, "rill");
        toL1.classList.remove("hot"); toL2.classList.remove("hot");
        lines.forEach((l) => l.classList.remove("here", "not"));
        const path = paths[s];
        if (!path) return;
        const go = (k) => {
            lines.forEach((l, i) => { l.classList.toggle("here", i === path[k]); l.classList.toggle("not", path[k] > i && !path.includes(i)); });
            if (path[k] === 4) toL1.classList.add("hot");
            if (path[k] === 2 && s === 2) toL2.classList.add("hot");
        };
        if (instant) path.forEach((_, k) => go(k));
        else path.forEach((_, k) => later(300 + k * 750, () => go(k)));
    };
}

/* ---------- 5 · Optimiser: lines that change or disappear ----------
   Each line is { step: text }; null means the line is removed at that step. */

function drawLines(root, lines, s) {
    let left = 0;
    lines.forEach((versions, i) => {
        const steps = Object.keys(versions).map(Number).filter((k) => k <= s), last = Math.max(...steps);
        const row = root.children[i], text = versions[last];
        row.classList.toggle("gone", text === null);
        row.classList.toggle("changed", text !== null && last === s && s > 0);
        if (text !== null) { row.firstChild.textContent = text; left++; }
        else row.firstChild.textContent = versions[steps.filter((k) => versions[k] !== null).pop()];
    });
    return left;
}
const makeLines = (root, lines) => lines.forEach(() => { const d = document.createElement("div"); d.append(document.createElement("span")); root.append(d); });
{
    const root = $("#peep-lines"), lens = $(".lens");
    const lines = [
        { 0: "t1 = int_to_float(60)", 1: "t1 = 60.0", 2: null }, { 0: "t2 = rate * t1", 2: "t2 = rate * 60.0" },
        { 0: "t3 = int_to_float(count)" }, { 0: "t4 = t3 + t2", 3: null }, { 0: "total = t4", 3: "total = t3 + t2" },
    ];
    const window_ = { 1: [0, 1], 2: [0, 2], 3: [3, 2] };   // first line, how many lines
    makeLines(root, lines);
    hooks.peep = (s) => {
        drawLines(root, lines, s);
        const w = window_[s];
        lens.style.opacity = w ? 1 : 0;
        if (w) { lens.style.top = w[0] * 5 + "rem"; lens.style.height = w[1] * 5 + "rem"; }
    };
}
{
    const root = $("#shrink-lines"), count = $("#shrink-count"), bar = $(".meter-bar i");
    const lines = [
        { 0: "t1 = 60 * 60", 1: null }, { 0: "per_hour = t1", 1: "per_hour = 3600" }, { 0: "hours = 5" },
        { 0: "t2 = hours * per_hour", 2: null }, { 0: "t3 = t2 + 0", 2: null }, { 0: "seconds = t3", 2: "seconds = hours * per_hour" },
        { 0: "t4 = seconds * 1", 2: null }, { 0: "same = t4", 2: "same = seconds" },
        { 0: "t5 = same * 2", 3: null }, { 0: "twice = t5", 3: "twice = same + same" },
        { 0: "t6 = 10 > 5", 1: null }, { 0: "ifFalse t6 goto L2", 1: "ifFalse true goto L2", 4: null },
        { 0: 't7 = "Seconds in 5 hours: " + seconds' }, { 0: "print t7" }, { 0: "goto L1", 5: null }, { 0: "L2:", 5: null },
        { 0: 'print "This can never be printed"', 4: null }, { 0: "L1:", 5: null }, { 0: "L3:", 5: null }, { 0: "ifFalse true goto L4", 4: null },
        { 0: 't8 = "Twice that: " + twice' }, { 0: "print t8" }, { 0: "goto L4", 5: null },
        { 0: 'print "This comes after break, so it can never run"', 4: null }, { 0: "goto L3", 4: null }, { 0: "L4:", 5: null },
    ];
    makeLines(root, lines);
    hooks.shrink = (s, instant) => {
        const target = drawLines(root, lines, s);
        bar.style.width = (target / 26) * 100 + "%";
        const from = Number(count.textContent);
        if (instant || REDUCED) { count.textContent = target; return; }
        for (let k = 1; k <= Math.abs(from - target); k++) later(600 + k * 110, () => (count.textContent = from + Math.sign(target - from) * k));
    };
}

/* ---------- 6 · Rill beside C ---------- */
{
    const rill = [["make number price = 2 * 50:", 1], ["make decimal total = price + 0.5:", 1], ["", 0], ["when (total > 100) {", 2], ['    show ("Expensive: " + total):', 2], ["} otherwise {", 2],
                  ['    show ("Cheap: " + total):', 2], ["}:", 2], ["", 0], ["repeat (3 as day) {", 3], ['    show ("Day " + day):', 3], ["}:", 3]];
    const c = [["long long price = 2LL * 50LL;", 1], ["double total = price + 0.5;", 1], ["", 0], ["if (total > 100) {", 2], ['    printf("Expensive: %s\\n", rill_decimal_to_text(total));', 2], ["} else {", 2],
               ['    printf("Cheap: %s\\n", rill_decimal_to_text(total));', 2], ["}", 2], ["", 0], ["for (long long day = 1; day <= 3; day++) {", 3], ['    printf("Day %lld\\n", day);', 3], ["}", 3]];
    const fill = (id, rows, lang) => rows.map(([t, s]) => { const d = document.createElement("div"); d.innerHTML = colour(t, lang); d.dataset.pair = s; $(id).append(d); return d; });
    const all = [...fill("#pair-rill", rill, "rill"), ...fill("#pair-c", c, "c")];
    hooks.toc = (s) => {
        $$("#toc .pairs").forEach((p) => p.classList.toggle("focus", s > 0));
        all.forEach((d) => d.classList.toggle("hot", s > 0 && Number(d.dataset.pair) === s));
    };
}

/* ---------- 6 · Registers ---------- */
{
    const r = $("#cpu-svg");
    const ins = ["LDF  R2, rate", "MULF R2, R2, #60.0", "LDF  R1, t3", "ADDF R1, R1, R2", "STF  total, R1"];
    const rows = ins.map((t, i) => {
        const g = group(r, "c-ins");
        svg("rect", { x: 0, y: 48 + i * 50, width: 262, height: 42, rx: 8 }, g);
        svg("text", { x: 16, y: 70 + i * 50, style: "white-space:pre" }, g, t);
        return g;
    });
    svg("text", { class: "c-title", x: 16, y: 26 }, r, "Instructions");
    svg("text", { class: "c-title", x: 320, y: 26 }, r, "Registers: tiny and fast");
    svg("text", { class: "c-title", x: 640, y: 26 }, r, "Memory: big and slow");
    svg("rect", { class: "c-frame", x: 305, y: 42, width: 225, height: 250, rx: 14 }, r);
    svg("rect", { class: "c-frame", x: 625, y: 42, width: 225, height: 250, rx: 14 }, r);
    const box = (x, y, h, name, v) => {
        const g = group(r, "c-box");
        svg("rect", { x, y, width: 185, height: h, rx: 9 }, g);
        svg("text", { class: "n", x: x + 14, y: y + 24 }, g, name);
        const val = svg("text", { class: "v", x: x + 115, y: y + (h > 80 ? 42 : h / 2 + 1) }, g, v);
        const holds = h > 80 ? svg("text", { class: "d", x: x + 92, y: y + h - 13 }, g, "") : null;
        return { g, val, holds, x: x + 115, y: y + h / 2 };
    };
    const B = { R1: box(325, 60, 100, "R1", "–"), R2: box(325, 176, 100, "R2", "–"), rate: box(645, 58, 66, "rate", "2.5"), t3: box(645, 134, 66, "t3", "10.0"), total: box(645, 210, 66, "total", "?") };
    const dot = svg("circle", { class: "c-dot", r: 9 }, r);
    const say = svg("text", { class: "c-say", x: 430, y: 334 }, r, "");
    // after instruction n: [R1, R1 holds, R2, R2 holds, total, box that changed, box it came from, explanation]
    const states = [
        ["–", "free", "–", "free", "?", null, null, "t3 is count, already converted to 10.0"],
        ["–", "free", "2.5", "holds rate", "?", "R2", "rate", "Load rate from memory into R2"],
        ["–", "free", "150.0", "holds t2", "?", "R2", null, "Multiply inside the register: 2.5 × 60 = 150"],
        ["10.0", "holds t3", "150.0", "holds t2", "?", "R1", "t3", "Load t3 from memory into R1"],
        ["160.0", "holds total", "150.0", "holds t2", "?", "R1", "R2", "Add the two registers: 10 + 150 = 160"],
        ["160.0", "holds total", "150.0", "holds t2", "160.0", "total", "R1", "Store the answer back in memory"],
    ];
    const show = (n, animate) => {
        const [a, ah, b, bh, t, hot, from, text] = states[n];
        rows.forEach((g, i) => { g.classList.toggle("here", i === n - 1); g.classList.toggle("not", i >= n && n > 0); });
        const apply = () => {
            B.R1.val.textContent = a; B.R1.holds.textContent = ah; B.R2.val.textContent = b; B.R2.holds.textContent = bh; B.total.val.textContent = t;
            Object.entries(B).forEach(([k, v]) => v.g.classList.toggle("hot", k === hot));
        };
        say.textContent = text;
        if (animate && from) {
            dot.style.transition = "none"; dot.style.transform = `translate(${B[from].x}px, ${B[from].y}px)`; dot.style.opacity = 1;
            dot.getBoundingClientRect();
            dot.style.transition = "transform 0.6s ease-in-out, opacity 0.3s"; dot.style.transform = `translate(${B[hot].x}px, ${B[hot].y}px)`;
            later(620, () => { dot.style.opacity = 0; apply(); });
        } else apply();
    };
    hooks.cpu = (s, instant) => {
        dot.style.opacity = 0;
        if (instant || s === 0) return show([0, 2, 5][s], false);
        const run = s === 1 ? [1, 2] : [3, 4, 5];
        show(run[0] - 1, false);
        run.forEach((n, k) => later(200 + k * 1900, () => show(n, true)));
    };
}

/* ---------- Recap: two small trees ---------- */
[["#rc-tree", false], ["#rc-typed", true]].forEach(([id, typed]) => {
    const r = $(id);
    treeEdge(r, 110, 22, 55, typed ? 98 : 75); treeEdge(r, 110, 22, 165, 65); treeEdge(r, 165, 65, 115, 112); treeEdge(r, 165, 65, 212, 112);
    const n = (x, y, t, op) => { const g = treeNode(r, x, y, t, op ? "op" : ""), b = $("rect", g), w = op ? 28 : t.length * 7 + 12; b.setAttribute("width", w); b.setAttribute("x", x - w / 2); b.setAttribute("height", op ? 28 : 22); b.setAttribute("y", y - (op ? 14 : 11)); $("text", g).style.fontSize = op ? "15px" : "11.5px"; return g; };
    n(110, 22, "+", true); n(165, 65, "*", true); n(55, typed ? 98 : 75, "count"); n(115, 112, "rate"); n(212, 112, "60");
    if (!typed) return;
    const pill = (x, y) => { const g = n(x, y, "int_to_float"); g.classList.add("coerce"); $("text", g).style.cssText = "font-size:9px !important"; const b = $("rect", g); b.setAttribute("width", 72); b.setAttribute("x", x - 36); b.setAttribute("height", 17); b.setAttribute("y", y - 8.5); };
    pill(80, 62); pill(198, 89);
    svg("text", { class: "ty-tag", x: 130, y: 20, style: "font-size:11px !important" }, r, "decimal"); svg("text", { class: "ty-tag", x: 185, y: 62, style: "font-size:11px !important" }, r, "decimal");
});

/* ---------- The deck ---------- */

const slides = $$(".slide"), tabs = $$(".sections a"), clicks = $(".clicks");
let here = 0, at = 0;

const list = (v) => v.split(",").map(Number);
function render(instant) {
    stopTimers();
    const slide = slides[here], steps = Number(slide.dataset.steps);
    // A slide that is just appearing is put in its state first, then faded in.
    const still = instant || !slide.classList.contains("active");
    document.body.classList.toggle("instant", still);
    slide.dataset.step = at;
    $$("[data-at]", slide).forEach((e) => e.classList.toggle("on", at >= e.dataset.at));
    $$("[data-until]", slide).forEach((e) => e.classList.toggle("on", at < e.dataset.until));
    $$("[data-only]", slide).forEach((e) => e.classList.toggle("on", at === Number(e.dataset.only)));
    $$("[data-now]", slide).forEach((e) => e.classList.toggle("now", list(e.dataset.now).includes(at)));
    $$("[data-done]", slide).forEach((e) => e.classList.toggle("done", at > e.dataset.done));
    $$("[data-lit]", slide).forEach((e) => e.classList.toggle("lit", at >= e.dataset.lit));
    hooks[slide.id]?.(at, still);
    if (still && !instant) { document.body.getBoundingClientRect(); document.body.classList.remove("instant"); }
    slides.forEach((s) => s.classList.toggle("active", s === slide));

    const part = Number(slide.dataset.part), mine = slides.filter((s) => s.dataset.part === slide.dataset.part);
    tabs.forEach((t, i) => {
        t.classList.toggle("active", i + 1 === part); t.classList.toggle("done", i + 1 < part);
        $(".bar", t).style.width = i + 1 < part ? "100%" : i + 1 > part ? "0" : ((mine.indexOf(slide) + 1) / mine.length) * 100 + "%";
    });
    $(".counter").innerHTML = `<b>${String(here + 1).padStart(2, "0")}</b> / ${slides.length}`;
    clicks.innerHTML = Array.from({ length: steps }, (_, i) => `<i class="${i < at ? "on" : ""}"></i>`).join("");
    history.replaceState(null, "", `#${here + 1}.${at}`);
    if (instant) { document.body.getBoundingClientRect(); document.body.classList.remove("instant"); }
}

const go = (slide, stepNo = 0, instant = false) => { here = Math.max(0, Math.min(slides.length - 1, slide)); at = Math.min(stepNo, Number(slides[here].dataset.steps)); render(instant); };
const next = () => (at < Number(slides[here].dataset.steps) ? go(here, at + 1) : here < slides.length - 1 && go(here + 1));
// Back always shows finished pictures, with no animation to wait for.
const back = () => (at > 0 ? go(here, at - 1, true) : here > 0 && go(here - 1, 99, true));
const replay = () => { const s = at; go(here, Math.max(0, s - 1), true); if (s) go(here, s); };
const jump = (part) => go(slides.findIndex((s) => Number(s.dataset.part) === part));

addEventListener("keydown", (e) => {
    if (e.ctrlKey || e.metaKey || e.altKey) return;
    const k = e.key;
    if (k === "Escape") return togglePanel(false);
    if (k === "s" || k === "S") return togglePanel();
    if (e.target.closest?.(".settings, .gear")) return;   // let the sliders and buttons use their own keys
    if (["ArrowRight", "ArrowDown", "PageDown", " ", "Enter"].includes(k)) next();
    else if (["ArrowLeft", "ArrowUp", "PageUp", "Backspace"].includes(k)) back();
    else if (k >= "1" && k <= "6") jump(Number(k));
    else if (k === "Home") go(0);
    else if (k === "End") go(slides.length - 1);
    else if (k === "r" || k === "R") replay();
    else if (k === "f" || k === "F") document.fullscreenElement ? document.exitFullscreen() : document.documentElement.requestFullscreen();
    else return;
    e.preventDefault();
});

/* ---------- Scrolling ----------
   Scroll down = next step, scroll up = back. Movement is added up until it
   reaches settings.distance. A touchpad keeps sending smaller and smaller
   movements after the fingers lift, so after a step we ignore the rest of the
   gesture unless it is still as strong as before (a wheel that keeps turning). */

const settings = { ...SCROLL_DEFAULTS };
try { Object.assign(settings, JSON.parse(localStorage.getItem("rill-scroll") || "{}")); } catch { /* storage is blocked: use the defaults */ }

const QUIET = 160;   // ms without movement that ends a gesture
let moved = 0, strongest = 0, lastWheel = 0, lastStep = 0, waiting = false;

function showMoved() {
    const part = Math.max(-1, Math.min(1, moved / settings.distance));
    $(".meter-scroll i").style.cssText = `width:${Math.abs(part) * 100}%;${part < 0 ? "right" : "left"}:0`;
}

addEventListener("wheel", (e) => {
    if (e.ctrlKey) return;   // Ctrl + wheel is the browser's zoom
    e.preventDefault();
    // Some browsers count in lines or pages instead of pixels.
    const d = e.deltaY * [1, 40, innerHeight][e.deltaMode], now = performance.now(), size = Math.abs(d);
    if (!d) return;
    const gap = now - lastWheel;
    lastWheel = now;
    if (gap > QUIET) { strongest = 0; waiting = false; }
    strongest = Math.max(strongest, size);
    if (now - lastStep < settings.pause) { waiting = true; return; }
    if (waiting && size < strongest * 0.9) return;
    waiting = false;
    if (gap > 700 || Math.sign(d) !== Math.sign(moved)) moved = 0;
    moved += d;
    if (Math.abs(moved) >= settings.distance) {
        (d > 0 ? next : back)();
        moved = 0; lastStep = now; waiting = true;
    }
    showMoved();
}, { passive: false });
// Forget a half-finished scroll, so it cannot add up with one made much later.
setInterval(() => { if (moved && performance.now() - lastWheel > 700) { moved = 0; showMoved(); } }, 200);

/* ---------- Scroll settings panel ---------- */

const panel = $(".settings"), gear = $(".gear");
function showSettings() {
    for (const name of ["distance", "pause"]) $(`#set-${name}`).value = settings[name];
    $("#out-distance").textContent = `≈ ${(settings.distance / 100).toFixed(1)} wheel notches`;
    $("#out-pause").textContent = `${(settings.pause / 1000).toFixed(1)} s`;
}
const save = () => { showSettings(); try { localStorage.setItem("rill-scroll", JSON.stringify(settings)); } catch { /* not saved */ } };
const togglePanel = (open = panel.hidden) => { panel.hidden = !open; gear.setAttribute("aria-expanded", open); document.activeElement?.blur(); };
for (const name of ["distance", "pause"]) $(`#set-${name}`).addEventListener("input", (e) => { settings[name] = Number(e.target.value); moved = 0; save(); });
$("#set-reset").addEventListener("click", () => { Object.assign(settings, SCROLL_DEFAULTS); save(); });
$("#set-close").addEventListener("click", () => togglePanel(false));
gear.addEventListener("click", () => togglePanel());
showSettings();

tabs.forEach((t) => t.addEventListener("click", (e) => { e.preventDefault(); t.blur(); jump(Number(t.dataset.part)); }));
$(".brand").addEventListener("click", (e) => { e.preventDefault(); go(0); });

const [s0, st0] = location.hash.slice(1).split(".").map(Number);
go((s0 || 1) - 1, st0 || 0, true);
