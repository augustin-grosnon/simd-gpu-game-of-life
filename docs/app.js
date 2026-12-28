"use strict";

const $ = (q, r = document) => r.querySelector(q);
const $$ = (q, r = document) => Array.from(r.querySelectorAll(q));
const reduce = matchMedia("(prefers-reduced-motion: reduce)").matches;
const css = (name) => getComputedStyle(document.documentElement).getPropertyValue(name).trim();

function make(ns, tag, props, kids) {
    const e = ns ? document.createElementNS(ns, tag) : document.createElement(tag);
    for (const k in props || {}) {
        const v = props[k];
        if (k === "text") e.textContent = v;
        else if (k === "class" && !ns) e.className = v;
        else if (k.startsWith("on")) e.addEventListener(k.slice(2), v);
        else e.setAttribute(k, v);
    }
    for (const c of [kids].flat(Infinity)) if (c != null) e.append(c);
    return e;
}
const h = (tag, props, ...kids) => make(null, tag, props, kids);
const s = (tag, props, ...kids) => make("http://www.w3.org/2000/svg", tag, props, kids);

const visible = new Set();
const watcher = new IntersectionObserver(
    (entries) => entries.forEach((e) => (e.isIntersecting ? visible.add(e.target) : visible.delete(e.target))),
    { rootMargin: "80px" }
);
function every(el, ms, fn) {
    watcher.observe(el);
    setInterval(() => {
        if (visible.has(el) && !document.hidden) fn();
    }, ms);
}

function seg(host, options, value, on) {
    host.classList.add("seg");
    const buttons = options.map((o) => h("button", { type: "button", onclick: () => set(o.v, true) }, o.t));
    host.replaceChildren(...buttons);
    function set(v, fire) {
        value = v;
        buttons.forEach((b, i) => b.setAttribute("aria-pressed", String(options[i].v === v)));
        if (fire) on(v);
    }
    set(value, false);
    return set;
}

function dropdown(host, options, value, on) {
    host.replaceChildren(...options.map((o) => h("option", { value: o.v }, o.t)));
    host.onchange = () => on(options[host.selectedIndex].v);
    const set = (v) => (host.selectedIndex = options.findIndex((o) => o.v === v));
    set(value);
    return set;
}

function toggle(btn, playing, labels, on) {
    const apply = () => {
        btn.setAttribute("aria-pressed", String(playing));
        btn.textContent = playing ? labels[1] : labels[0];
    };
    btn.addEventListener("click", () => {
        playing = !playing;
        apply();
        on(playing);
    });
    apply();
    return {
        get playing() {
            return playing;
        },
        set(v) {
            playing = v;
            apply();
        },
    };
}

const fmt = (n) => Math.round(n).toLocaleString("en-US");

const DEVICES = window.DEVICES || [];
let current = DEVICES.find((d) => d.benchmark && d.optimizations) || DEVICES.find((d) => d.benchmark) || DEVICES[0];
let side = 16384;
const dataListeners = [];
const onData = (fn) => {
    dataListeners.push(fn);
    fn();
};
const update = () => dataListeners.forEach((f) => f());
function setSide(size) {
    side = size;
    update();
}
const sizeOptions = (sizes) => sizes.map((n) => ({ v: n, t: `${n}x${n}` }));
function devicePicker() {
    $("#device-picker").hidden = DEVICES.length < 2;
    dropdown($("#device"), DEVICES.map((d) => ({ v: d, t: d.name })), current, (device) => {
        current = device;
        update();
    });
}
const clean = (name) => name.replace(/\(R\)|\(TM\)/g, "");

const nearest = (sizes, size) => sizes.reduce((a, b) => (Math.abs(b - size) < Math.abs(a - size) ? b : a));

function bench(device = current) {
    if (!device || !device.benchmark) return null;
    const { settings, results } = device.benchmark;
    const sys = device.system;
    const sizes = [...new Set(results.map((r) => r.width))].sort((a, b) => a - b);
    const series = [];
    const add = (id, name, short, engine) => {
        const rows = results.filter((r) => r.engine === engine);
        if (rows.length) series.push({ id, name, short, v: sizes.map((n) => (rows.find((r) => r.width === n) || {}).median) });
    };
    const threads = `${sys.physicalCores} threads`;
    const cells = (r) => r.median * r.width * r.height;
    const gpuRows = results.filter((r) => r.engine.startsWith("GPU "));
    const gpuEngine = gpuRows.length ? gpuRows.reduce((a, b) => (cells(b) > cells(a) ? b : a)).engine : null;
    const gpu = gpuEngine && clean(gpuEngine.slice(4));
    add("avx512", `AVX-512, ${threads}`, "AVX-512", "CPU AVX-512");
    add("avx2", `AVX2, ${threads}`, "AVX2", "CPU AVX2");
    if (gpu) add("gpu", `GPU, ${gpu.replace(/^Intel /, "").replace(" Graphics", "")}`, "GPU", gpuEngine);
    add("t4", `64-bit, ${threads}`, "64-bit", "CPU 64-bit");
    add("t1", "64-bit, 1 thread", "1 thread", "CPU 64-bit, 1 thread");
    const at = (id, size) => {
        const sr = series.find((x) => x.id === id);
        return sr ? sr.v[sizes.indexOf(size)] : undefined;
    };
    const fastest = (size, ids = series.map((x) => x.id)) =>
        ids
            .filter((id) => at(id, size))
            .sort((a, b) => at(b, size) - at(a, size))[0];
    const gpus = [...new Set(gpuRows.map((r) => r.engine))].map((engine) => ({ name: clean(engine.slice(4)), at: (size) => (gpuRows.find((r) => r.engine === engine && r.width === size) || {}).median }));
    return { sys, sizes, series, gpu, gpus, at, nearest: (size) => nearest(sizes, size), fastest, runs: settings.runs, name: device.name };
}
const coresText = ({ physicalCores: all, efficiencyCores: slow }) => (slow ? `${all - slow} performance and ${slow} efficiency cores` : `${all} cores`);
const bytesText = (b) => (b >= 1048576 ? `${+(b / 1048576).toFixed(2)} MB` : `${Math.round(b / 1024)} KB`);
const setText = (id, text) => {
    const e = $("#" + id);
    if (e) e.textContent = text;
};

function intro() {
    onData(() => {
        const d = bench();
        $$("[data-needs=benchmark]").forEach((e) => (e.hidden = !d));
        $$("[data-missing=benchmark]").forEach((e) => (e.hidden = !current || Boolean(d)));
        $$("[data-needs=device]").forEach((e) => (e.hidden = !current));
        if (current) {
            $$(".n-cores").forEach((e) => (e.textContent = current.system.physicalCores));
            $$(".device-cores").forEach((e) => (e.textContent = coresText(current.system)));
            $$(".device-name").forEach((e) => (e.textContent = current.name));
        }
        if (!d) return;

        const size = d.nearest(4096);
        const fast = d.fastest(size);
        const slow = d.at("t1", size);
        const fastValue = d.at(fast, size);
        const parts = clean(d.sys.cpu) + (d.gpu ? ` and ${d.gpu}` : "");
        setText("hero-size", `${size}x${size}`);
        setText("hero-slow", fmt(slow));
        setText("hero-fast", fmt(fastValue));
        setText("hero-fast-name", d.series.find((x) => x.id === fast).name);
        setText("hero-hw", parts);
        $("#hero-slow-bar").style.width = `${Math.max(1, (slow / fastValue) * 100)}%`;
        setText("hero-ratio", `${(fastValue / slow).toFixed(0)}x`);
        setText("res-hw", `${parts}, on ${d.sys.os}`);
        setText("res-runs", d.runs);
        const eight = d.nearest(8192);
        setText("t-size", `${eight}x${eight}`);
        setText("t-one", fmt(d.at("t1", eight)));
        setText("t-many", fmt(d.at("t4", eight)));
        setText("t-ratio", `${(d.at("t4", eight) / d.at("t1", eight)).toFixed(1)}x`);
    });
}

function life(a, b, w, hgt) {
    for (let y = 0; y < hgt; y++) {
        for (let x = 0; x < w; x++) {
            let n = 0;
            for (let dy = -1; dy <= 1; dy++) {
                for (let dx = -1; dx <= 1; dx++) {
                    if ((dx || dy) && x + dx >= 0 && x + dx < w && y + dy >= 0 && y + dy < hgt) n += a[(y + dy) * w + x + dx];
                }
            }
            const i = y * w + x;
            b[i] = n === 3 || (n === 2 && a[i]) ? 1 : 0;
        }
    }
}

function hero() {
    const cv = $("#hero-canvas");
    const W = 96,
        H = 40;
    const ctx = cv.getContext("2d");
    let a = new Uint8Array(W * H),
        b = new Uint8Array(W * H),
        gen = 0,
        hover = -1;
    const paper = css("--paper"),
        ink = css("--ink"),
        accent = css("--accent"),
        line = "rgba(23,24,28,0.3)";
    function resize() {
        const dpr = window.devicePixelRatio || 1;
        const w = Math.max(W * 3, Math.round(cv.clientWidth * dpr));
        cv.width = w;
        cv.height = Math.round((w * H) / W);
        draw();
    }
    function draw() {
        const ex = (x) => Math.round((x * cv.width) / W),
            ey = (y) => Math.round((y * cv.height) / H);
        ctx.fillStyle = line;
        ctx.fillRect(0, 0, cv.width, cv.height);
        for (let y = 0; y < H; y++) {
            for (let x = 0; x < W; x++) {
                const i = y * W + x;
                ctx.fillStyle = a[i] ? ink : paper;
                ctx.fillRect(ex(x), ey(y), ex(x + 1) - ex(x) - 1, ey(y + 1) - ey(y) - 1);
            }
        }
        if (hover >= 0) {
            const x = hover % W,
                y = Math.floor(hover / W);
            ctx.strokeStyle = accent;
            ctx.lineWidth = Math.max(2, cv.width / 400);
            const k = ctx.lineWidth / 2;
            ctx.strokeRect(ex(x) + k, ey(y) + k, ex(x + 1) - ex(x) - 1 - 2 * k, ey(y + 1) - ey(y) - 1 - 2 * k);
        }
        $("#hero-gen").textContent = fmt(gen);
    }
    new ResizeObserver(resize).observe(cv);
    function random() {
        for (let i = 0; i < a.length; i++) a[i] = Math.random() < 0.27 ? 1 : 0;
        gen = 0;
        draw();
    }
    const play = toggle($("#hero-play"), !reduce, ["Play", "Pause"], () => {});
    $("#hero-random").onclick = random;
    $("#hero-clear").onclick = () => {
        a.fill(0);
        gen = 0;
        draw();
    };
    let paint = null;
    const at = (e) => {
        const r = cv.getBoundingClientRect();
        const x = Math.floor(((e.clientX - r.left) / r.width) * W),
            y = Math.floor(((e.clientY - r.top) / r.height) * H);
        return x >= 0 && x < W && y >= 0 && y < H ? y * W + x : -1;
    };
    cv.addEventListener("pointerdown", (e) => {
        const i = at(e);
        if (i < 0) return;
        cv.setPointerCapture(e.pointerId);
        paint = a[i] ? 0 : 1;
        a[i] = paint;
        draw();
    });
    cv.addEventListener("pointermove", (e) => {
        const i = at(e);
        if (i !== hover) {
            hover = i;
            draw();
        }
        if (paint === null) return;
        if (i >= 0 && a[i] !== paint) {
            a[i] = paint;
            draw();
        }
    });
    cv.addEventListener("pointerup", () => (paint = null));
    cv.addEventListener("pointerleave", () => {
        hover = -1;
        draw();
    });
    random();
    resize();
    every(cv, 90, () => {
        if (!play.playing) return;
        life(a, b, W, H);
        [a, b] = [b, a];
        gen++;
        draw();
    });
}

function cellGrid(host, w, hgt, opts = {}) {
    host.classList.add("cells");
    host.style.gridTemplateColumns = `repeat(${w}, 1fr)`;
    const nodes = [];
    for (let i = 0; i < w * hgt; i++) {
        const n = h("button", { type: "button", class: "c" + (opts.edit ? " edit" : ""), tabindex: "-1", "aria-label": `Cell ${i % w},${Math.floor(i / w)}` });
        nodes.push(n);
        host.append(n);
    }
    return nodes;
}

function rules() {
    const W = 14,
        H = 9;
    const start = () => {
        const a = new Uint8Array(W * H);
        for (const [x, y] of [[2, 1], [3, 2], [1, 3], [2, 3], [3, 3], [9, 5], [10, 5], [11, 5], [11, 1], [12, 1], [11, 2], [12, 2]]) a[y * W + x] = 1;
        return a;
    };
    let a = start();
    const nodes = cellGrid($("#r-grid"), W, H, { edit: true });
    let hover = -1,
        counts = false;
    const count = (i) => {
        const x = i % W,
            y = Math.floor(i / W);
        let n = 0;
        for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) if ((dx || dy) && x + dx >= 0 && x + dx < W && y + dy >= 0 && y + dy < H) n += a[(y + dy) * W + x + dx];
        return n;
    };
    function render() {
        nodes.forEach((n, i) => {
            n.classList.toggle("on", !!a[i]);
            n.classList.remove("nb", "me");
            n.textContent = counts ? count(i) : "";
        });
        const read = $("#r-read");
        if (hover < 0) {
            read.textContent = "Hover a cell to outline its 8 neighbors. Click it to flip it.";
            return;
        }
        const x = hover % W,
            y = Math.floor(hover / W);
        nodes[hover].classList.add("me");
        for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) if ((dx || dy) && x + dx >= 0 && x + dx < W && y + dy >= 0 && y + dy < H) nodes[(y + dy) * W + x + dx].classList.add("nb");
        const n = count(hover);
        const next = n === 3 || (n === 2 && a[hover]);
        read.textContent = `${n} live neighbors - ${a[hover] ? (next ? "survives" : "dies") : next ? "born" : "stays empty"}`;
    }
    function step() {
        const b = new Uint8Array(W * H);
        life(a, b, W, H);
        a = b;
        render();
    }
    nodes.forEach((n, i) => {
        n.addEventListener("pointerenter", () => ((hover = i), render()));
        n.addEventListener("click", () => ((a[i] ^= 1), render()));
    });
    $("#r-grid").addEventListener("pointerleave", () => ((hover = -1), render()));
    $("#r-step").onclick = step;
    $("#r-reset").onclick = () => ((a = start()), render());
    $("#r-counts").onclick = (e) => {
        counts = !counts;
        e.currentTarget.setAttribute("aria-pressed", String(counts));
        render();
    };
    const play = toggle($("#r-play"), false, ["Play", "Pause"], () => {});
    every($("#r-grid"), 500, () => play.playing && step());
    $("#r-total").textContent = fmt(W * H * 8);
    render();
}

function packing() {
    const MASK = (1n << 64n) - 1n;
    let v = 0x0000_1c00_0000_0000n | 0b0100_0000_0000_0000_0000_0000_0000_0000n | 0xf0f0n;
    const host = $("#p-bits");
    const nodes = [];
    for (let r = 0; r < 2; r++) {
        const grid = h("div");
        nodes.push(...cellGrid(grid, 32, 1, { edit: true }));
        const row = h("div", { class: "bitrow" }, h("span", { class: "lab", text: `bit ${r * 32}` }), grid);
        host.append(row);
    }
    nodes.forEach((n, i) => {
        n.title = `bit ${i}`;
        n.addEventListener("click", () => set(v ^ (1n << BigInt(i))));
    });
    function set(next) {
        const old = v;
        v = next & MASK;
        nodes.forEach((n, i) => {
            const on = (v >> BigInt(i)) & 1n;
            n.classList.toggle("on", on === 1n);
            if (((old ^ v) >> BigInt(i)) & 1n) {
                n.classList.remove("flash");
                void n.offsetWidth;
                n.classList.add("flash");
            }
        });
        const hex = v.toString(16).padStart(16, "0").match(/.{4}/g).join(" ");
        $("#p-hex").textContent = "0x" + hex;
    }
    $("#p-shl").onclick = () => set(v << 1n);
    $("#p-shr").onclick = () => set(v >> 1n);
    $("#p-not").onclick = () => set(~v);
    $("#p-clear").onclick = () => set(0n);
    $("#p-rand").onclick = () => set(BigInt.asUintN(64, (BigInt(Math.floor(Math.random() * 2 ** 32)) << 32n) | BigInt(Math.floor(Math.random() * 2 ** 32))));
    set(v);

    const sizes = [512, 1024, 2048, 4096, 8192, 16384, 32768, 65536];
    const svg = $("#m-svg");
    const lo = 5,
        hi = 10.2;
    let X0 = 20,
        X1 = 800;
    const px = (bytes) => X0 + ((Math.log10(bytes) - lo) / (hi - lo)) * (X1 - X0);
    function mem() {
        const width = Math.round(svg.clientWidth) || 820;
        const narrow = width < 560;
        svg.setAttribute("viewBox", `0 0 ${narrow ? width : 820} 150`);
        X0 = narrow ? 8 : 20;
        X1 = narrow ? width - 24 : 800;
        const n = sizes[+$("#m-size").value];
        $("#m-out").textContent = `${n}x${n}`;
        const bytes = n * n,
            bits = bytes / 8;
        const label = (b) => (b >= 1e9 ? (b / 1e9).toFixed(1) + " GB" : b >= 1e6 ? (b / 1e6).toFixed(b >= 1e8 ? 0 : 1) + " MB" : (b / 1e3).toFixed(0) + " KB");
        svg.replaceChildren(s("defs", {}, s("pattern", { id: "hatch", width: 6, height: 6, patternUnits: "userSpaceOnUse" }, s("path", { d: "M0 6L6 0", stroke: "#17181c", "stroke-opacity": 0.3 }))));
        svg.append(s("line", { x1: X0, x2: X1, y1: 112, y2: 112, stroke: css("--ink") }));
        for (let d = 5; d <= 10; d++) {
            for (let m = 1; m < 10; m++) {
                const v = m * 10 ** d;
                if (m > 1 && (v < 10 ** lo || v > 10 ** hi)) continue;
                if (v < 1e5 || v > 1.6e10) continue;
                svg.append(s("line", { x1: px(v), x2: px(v), y1: 112, y2: m === 1 ? 120 : 116, stroke: css("--ink") }));
            }
        }
        for (const [b, t] of [[1e6, "1 MB"], [1e7, "10 MB"], [1e8, "100 MB"], [1e9, "1 GB"], [1e10, "10 GB"]]) {
            svg.append(s("line", { x1: px(b), x2: px(b), y1: 30, y2: 112, stroke: css("--hair") }), s("text", { x: px(b), y: 136, "text-anchor": "middle", "font-size": 12, class: "dim", text: t }));
        }
        const { l2Bytes = 0, l3Bytes = 0 } = current ? current.system : {};
        for (const [b, t] of [[l2Bytes, `L2 ${bytesText(l2Bytes)}`], [l3Bytes, `L3 ${bytesText(l3Bytes)}`]].filter(([b]) => b > 0)) {
            svg.append(s("line", { x1: px(b), x2: px(b), y1: 20, y2: 112, stroke: css("--accent"), "stroke-width": 2, "stroke-dasharray": "4 3" }), s("text", { x: px(b) + 5, y: 16, "font-size": 12, fill: css("--accent"), style: "fill:var(--accent)", text: t }));
        }
        svg.append(
            s("rect", { x: X0, y: 38, width: px(bytes) - X0, height: 26, fill: css("--paper-deep"), stroke: css("--ink") }),
            s("rect", { x: X0, y: 38, width: px(bytes) - X0, height: 26, fill: "url(#hatch)" }),
            s("text", { x: px(bytes) - 8, y: 56, "text-anchor": "end", "font-size": 13, class: "mono", text: label(bytes) }),
            s("rect", { x: X0, y: 74, width: px(bits) - X0, height: 26, fill: css("--ink") }),
            s("text", { x: px(bits) + 8, y: 92, "font-size": 13, class: "mono", text: label(bits) }),
            s("text", { x: X0 + 8, y: 56, "font-size": 12, style: "fill:var(--ink)", text: "bytes" }),
            s("text", { x: X0 + 8, y: 92, "font-size": 12, style: "fill:var(--paper)", text: "bits" })
        );
    }
    $("#m-size").addEventListener("input", mem);
    new ResizeObserver(mem).observe(svg);
    dataListeners.push(mem);
    mem();

    const padHint = "Hover a cell. Click it to flip it.";
    $("#pad-read").textContent = padHint;
    const PW = 10,
        PH = 7;
    const g = cellGrid($("#pad-grid"), PW, PH);
    const pa = new Uint8Array(PW * PH);
    const isPad = (i) => {
        const x = i % PW,
            y = Math.floor(i / PW);
        return x === 0 || y === 0 || x === PW - 1 || y === PH - 1;
    };
    g.forEach((n, i) => {
        if (isPad(i)) n.classList.add("pad");
        else {
            n.classList.add("edit");
            if (Math.random() < 0.35) pa[i] = 1;
            n.classList.toggle("on", !!pa[i]);
            n.addEventListener("click", () => (pa[i] ^= 1, n.classList.toggle("on", !!pa[i])));
            n.addEventListener("pointerenter", () => over(i));
        }
    });
    function over(i) {
        g.forEach((n) => n.classList.remove("nb", "me"));
        g[i].classList.add("me");
        const x = i % PW,
            y = Math.floor(i / PW);
        let p = 0;
        for (let dy = -1; dy <= 1; dy++)
            for (let dx = -1; dx <= 1; dx++)
                if (dx || dy) {
                    const j = (y + dy) * PW + x + dx;
                    g[j].classList.add("nb");
                    if (isPad(j)) p++;
                }
        $("#pad-read").textContent = p ? `${p} of its 8 neighbors are padding, read as dead` : "None of its 8 neighbors is padding";
    }
    $("#pad-grid").addEventListener("pointerleave", () => (g.forEach((n) => n.classList.remove("nb", "me")), ($("#pad-read").textContent = padHint)));
}

function counting() {
    const N = 16;
    const lanes = Array.from({ length: N }, (_, i) => i + 1);
    const rnd = () => Array.from({ length: N + 2 }, () => (Math.random() < 0.45 ? 1 : 0));
    let A = rnd(),
        M = rnd(),
        B = rnd();
    let stage = 0,
        lane = 4;
    const L = (x) => lanes.map((i) => x[i - 1]),
        R = (x) => lanes.map((i) => x[i + 1]),
        C = (x) => lanes.map((i) => x[i]);
    const xor = (...v) => v[0].map((_, i) => v.reduce((t, a) => t ^ a[i], 0));
    const and = (a, b) => a.map((x, i) => x & b[i]);
    const or = (a, b) => a.map((x, i) => x | b[i]);
    const not = (a) => a.map((x) => x ^ 1);

    const CODE = [
        ["h", "// nextLane(current, stride)"],
        ["c2", "const auto above = sumRow(current - stride);"],
        ["c3", "const auto below = sumRow(current + stride);"],
        ["c4", "const auto sides = Sum{left(current) ^ right(current),\n                       left(current) & right(current)};"],
        ["c5", "const auto total = add(above.ones, sides.ones, below.ones);"],
        ["c6", "const auto outer = above.twos ^ below.twos;"],
        ["c7", "const auto inner = sides.twos ^ total.twos;"],
        ["c8", "const auto twoOrThree = (outer ^ inner)\n    & ~(above.twos & below.twos)\n    & ~(sides.twos & total.twos);"],
        ["c9", "return twoOrThree & (total.ones | load(current));"],
        ["", ""],
        ["h", "// sumRow(middle)"],
        ["c12", "return add(left(middle), load(middle), right(middle));"],
        ["", ""],
        ["h", "// add(first, second, third)"],
        ["c14", "const auto half = first ^ second;"],
        ["c15", "return {half ^ third,                  // ones\n        (first & second) | (half & third)}; // twos"],
        ["", ""],
        ["h", "// left(p) and right(p), portable version"],
        ["c16", "left:  (load(p) << 1) | (load(p - 1) >> 63)"],
        ["c17", "right: (load(p) >> 1) | (load(p + 1) << 63)"],
    ];

    function steps() {
        const aL = L(A),
            aR = R(A),
            bL = L(B),
            bR = R(B),
            mL = L(M),
            mR = R(M);
        const aH = xor(aL, C(A)),
            a1 = xor(aH, aR),
            a2 = or(and(aL, C(A)), and(aH, aR));
        const bH = xor(bL, C(B)),
            b1 = xor(bH, bR),
            b2 = or(and(bL, C(B)), and(bH, bR));
        const s1 = xor(mL, mR),
            s2 = and(mL, mR);
        const tH = xor(a1, s1),
            t1 = xor(tH, b1),
            t2 = or(and(a1, s1), and(tH, b1));
        const outer = xor(a2, b2),
            inner = xor(s2, t2);
        const odd = xor(outer, inner);
        const two3 = and(and(odd, not(and(a2, b2))), not(and(s2, t2)));
        const next = and(two3, or(t1, C(M)));
        const r = (name, note, val, halo) => ({ name, note, val, halo });
        const u = (name, from, val, halo) => ({ name, note: from, val, halo });
        const Ac = C(A),
            Bc = C(B),
            Mc = C(M);
        return [
            { code: ["c2", "c3"], text: "Three rows of blocks are read, starting at the row above the one being updated. Each column is one cell, so every operation below runs on all the cells of the block at once. The dashed cells come from the neighboring blocks.", uses: [], rows: [r("current - stride", "row above", A, true), r("current", "row being updated", M, true), r("current + stride", "row below", B, true)] },
            { code: ["c2", "c12", "c16", "c17"], text: "sumRow(above) starts by shifting the row sideways. left() gives each cell the value of its left neighbor and right() the one on its right. The edge bit comes from the previous or next block.", uses: [u("current - stride", "step 1", A, true)], rows: [r("left(middle)", "above row, left cells", aL), r("right(middle)", "above row, right cells", aR)] },
            { code: ["c14"], text: "add() sums three bits per column. XOR adds two bits without the carry, so half is 1 when exactly one of the first two cells is alive.", uses: [u("left(middle)", "step 2", aL), u("middle", "step 1", Ac)], rows: [r("half", "left ^ middle", aH)] },
            { code: ["c15"], text: "The first returned row, ones, is the lowest bit of the sum. It is 1 when an odd number of the three cells are alive.", uses: [u("half", "step 3", aH), u("right(middle)", "step 2", aR)], rows: [r("above.ones", "half ^ right", a1)] },
            { code: ["c15"], text: "The second one, twos, is the carry. It is 1 when at least two of the three cells are alive. The number of live cells is ones + 2 * twos, so a sum from 0 to 3 fits in two rows.", uses: [u("left(middle)", "step 2", aL), u("middle", "step 1", Ac), u("half", "step 3", aH), u("right(middle)", "step 2", aR)], rows: [r("above.twos", "(left & middle) | (half & right)", a2)] },
            { code: ["c3", "c12", "c16", "c17"], text: "sumRow(below) does the same for the row below, starting with the shifts.", uses: [u("current + stride", "step 1", B, true)], rows: [r("left(middle)", "below row, left cells", bL), r("right(middle)", "below row, right cells", bR)] },
            { code: ["c14", "c15"], text: "The same add() gives the sum of the three cells below as below.ones and below.twos.", uses: [u("left(middle)", "step 6", bL), u("middle", "step 1", Bc), u("right(middle)", "step 6", bR)], rows: [r("half", "left ^ middle", bH), r("below.ones", "half ^ right", b1), r("below.twos", "(left & middle) | (half & right)", b2)] },
            { code: ["c4", "c16", "c17"], text: "The two side neighbors in the current row are added on their own, because the cell itself is not a neighbor. Two bits need no carry chain. ones is left ^ right and twos is left & right.", uses: [u("current", "step 1", M, true)], rows: [r("left(current)", "current row, left cells", mL), r("right(current)", "current row, right cells", mR), r("sides.ones", "left ^ right", s1), r("sides.twos", "left & right", s2)] },
            { code: ["c5", "c14", "c15"], text: "The three ones rows are added with add() again. That gives total.ones, the lowest bit of the neighbor count. Its carry, total.twos, is worth 2 like the other twos rows.", uses: [u("above.ones", "step 4", a1), u("sides.ones", "step 8", s1), u("below.ones", "step 7", b1)], rows: [r("half", "above.ones ^ sides.ones", tH), r("total.ones", "half ^ below.ones", t1), r("total.twos", "carry of the three ones", t2)] },
            { code: ["c6"], text: "The neighbor count is now total.ones + 2 * (above.twos + below.twos + sides.twos + total.twos). The four twos bits still have to be added. outer takes the first two, with XOR.", uses: [u("above.twos", "step 5", a2), u("below.twos", "step 7", b2)], rows: [r("outer", "above.twos ^ below.twos", outer)] },
            { code: ["c7"], text: "inner does the same for the other two twos bits.", uses: [u("sides.twos", "step 8", s2), u("total.twos", "step 9", t2)], rows: [r("inner", "sides.twos ^ total.twos", inner)] },
            { code: ["c8"], text: "outer ^ inner is 1 when an odd number of the four twos bits are set, which means one or three. Each twos bit is worth 2, so one bit set means a count of 2 or 3. Three bits set would mean 6 or 7.", uses: [u("outer", "step 10", outer), u("inner", "step 11", inner)], rows: [r("outer ^ inner", "odd number of twos bits", odd)] },
            { code: ["c8"], text: "The two & ~(...) terms remove the case of three bits set. Three bits always include both bits of one pair, above.twos and below.twos, or sides.twos and total.twos. What is left is exactly the cells with 2 or 3 neighbors.", uses: [u("outer ^ inner", "step 12", odd), u("above.twos", "step 5", a2), u("below.twos", "step 7", b2), u("sides.twos", "step 8", s2), u("total.twos", "step 9", t2)], rows: [r("twoOrThree", "odd & ~(a & b) & ~(c & d)", two3)] },
            { code: ["c9"], text: "A cell with 3 neighbors is alive in the next generation. A cell with 2 neighbors keeps its current state. total.ones tells them apart, since it is 1 for 3 and 0 for 2. This row is the new block, computed without any if/else.", uses: [u("twoOrThree", "step 13", two3), u("total.ones", "step 9", t1), u("current", "step 1", Mc)], rows: [r("next", "twoOrThree & (total.ones | current)", next)] },
        ];
    }
    const truth = () =>
        lanes.map((i) => {
            const n = A[i - 1] + A[i] + A[i + 1] + M[i - 1] + M[i + 1] + B[i - 1] + B[i] + B[i + 1];
            return n === 3 || (n === 2 && M[i]) ? 1 : 0;
        });

    const host = $("#c-slices");
    const dots = $("#c-dots");
    const code = $("#c-code");
    let all = steps();
    all.forEach((_, i) => dots.append(h("i", { title: `Step ${i + 1}`, onclick: () => ((stage = i), render()) })));

    function render() {
        const last = all[all.length - 1].rows[0].val;
        console.assert(JSON.stringify(last) === JSON.stringify(truth()), "bit-sliced result differs");
        const cur = all[stage];
        code.replaceChildren(...CODE.map(([id, text]) => h("div", { class: "ln" + (id === "h" ? " cm" : "") + (cur.code.includes(id) ? " cur" : ""), text: text || " " })));
        host.replaceChildren();
        host.append(h("span"));
        for (let c = 0; c < N + 2; c++) {
            host.append(c === 0 || c === N + 1 ? h("span") : h("span", { class: "head" + (c === lane ? " lane" : ""), text: c - 1, onclick: () => ((lane = c), render()) }));
        }
        const block = (title, rows, fresh) => {
            host.append(h("div", { class: "sub", text: title }));
            rows.forEach((r) => {
                host.append(h("div", { class: "rl" + (fresh ? " fresh" : "") }, r.name, h("small", { text: r.note })));
                for (let c = 0; c < N + 2; c++) {
                    let cls = "bit";
                    let on = 0;
                    const edge = c === 0 || c === N + 1;
                    if (r.halo) {
                        on = r.val[c];
                        if (edge) cls += " halo";
                    } else if (edge) cls += " void";
                    else on = r.val[c - 1];
                    if (on) cls += " on";
                    if (c === lane) cls += " lane";
                    host.append(h("button", { type: "button", class: cls, tabindex: "-1", onclick: () => c > 0 && c <= N && ((lane = c), render()) }));
                }
            });
        };
        if (cur.uses.length) {
            block("Used by this step", cur.uses, false);
            host.append(h("div", { class: "rule" }));
        }
        block(cur.uses.length ? "Computed" : "Read", cur.rows, true);
        dots.childNodes.forEach((d, i) => (d.className = i < stage ? "done" : i === stage ? "now" : ""));
        $("#c-stage").textContent = `Step ${stage + 1} of ${all.length}. ${cur.text}`;
        trace(cur);
    }
    function trace(cur) {
        const i = lane;
        const cells = [A[i - 1], A[i], A[i + 1], M[i - 1], M[i], M[i + 1], B[i - 1], B[i], B[i + 1]];
        const n = cells.reduce((t, v) => t + v, 0) - cells[4];
        const next = n === 3 || (n === 2 && cells[4]);
        const mini = h("div", { class: "mini" }, cells.map((v, k) => h("i", { class: (v ? "on " : "") + (k === 4 ? "mid" : "") })));
        const verdict = cells[4] ? (next ? "survives" : "dies") : next ? "born" : "stays empty";
        const v = (list) => list.filter((r) => !r.halo).map((r) => `${r.name} = ${r.val[i - 1]}`).join(", ");
        const values = cur.uses.length ? `${v(cur.uses)} gives ${v(cur.rows)}` : "";
        $("#c-trace").replaceChildren(
            mini,
            h("div", {}, h("div", { text: `Column ${i - 1}, ${n} live neighbors, ${verdict}` }), values ? h("div", { class: "mono dim", text: `In this column, ${values}` }) : null)
        );
    }
    $("#c-next").onclick = () => ((stage = Math.min(all.length - 1, stage + 1)), render());
    $("#c-back").onclick = () => ((stage = Math.max(0, stage - 1)), render());
    $("#c-rand").onclick = () => ((A = rnd()), (M = rnd()), (B = rnd()), (all = steps()), render());
    const play = toggle($("#c-play"), false, ["Play", "Pause"], () => {});
    every(host, 1800, () => {
        if (!play.playing) return;
        stage = stage >= all.length - 1 ? 0 : stage + 1;
        render();
    });
    render();
}

function ternary() {
    const steps = [
        ["aboveOnes", "logic<0x96>(aboveRight, above, aboveLeft)", 0x96, "Sum bit of the three cells above: 1 when an odd number are alive.", "adder"],
        ["aboveTwos", "logic<0xe8>(aboveRight, above, aboveLeft)", 0xe8, "Carry of the three cells above: 1 when at least two are alive.", "adder"],
        ["belowOnes", "logic<0x96>(belowRight, below, belowLeft)", 0x96, "Sum bit of the three cells below.", "adder"],
        ["belowTwos", "logic<0xe8>(belowRight, below, belowLeft)", 0xe8, "Carry of the three cells below.", "adder"],
        ["sidesOnes", "logic<0x96>(aboveOnes, sideRight, sideLeft)", 0x96, "Sum bit of the two side cells and aboveOnes.", "adder"],
        ["sidesTwos", "logic<0xe8>(aboveOnes, sideRight, sideLeft)", 0xe8, "Carry of that same sum.", "adder"],
        ["first", "logic<0x3e>(belowOnes, sidesOnes, middle)", 0x3e, "Finishing step 1 of 4.", "finish"],
        ["second", "logic<0x5b>(first, middle, sidesTwos)", 0x5b, "Finishing step 2 of 4.", "finish"],
        ["third", "logic<0x91>(second, belowTwos, aboveTwos)", 0x91, "Finishing step 3 of 4.", "finish"],
        ["result", "logic<0x58>(third, first, second)", 0x58, "Finishing step 4 of 4. This is the next state of all 512 cells.", "finish"],
    ];
    let sel = 0;
    const list = $("#t3-list");
    const table = $("#t3-table");
    function render() {
        list.replaceChildren(...steps.map(([name, code], i) => h("button", { type: "button", class: "t3item", "aria-pressed": String(i === sel), onclick: () => ((sel = i), render()) }, h("span", { class: "mono", text: `${name} = ${code}` }))));
        const [name, , lut, text, kind] = steps[sel];
        const rows = [];
        rows.push(h("div", { class: "t3h", text: "a" }), h("div", { class: "t3h", text: "b" }), h("div", { class: "t3h", text: "c" }), h("div", { class: "t3h", text: "result" }));
        for (let index = 7; index >= 0; index--) {
            const a = (index >> 2) & 1,
                b = (index >> 1) & 1,
                c = index & 1,
                out = (lut >> index) & 1;
            [a, b, c, out].forEach((v, k) => rows.push(h("div", { class: "t3c" + (v ? " on" : "") + (k === 3 ? " res" : "") })));
        }
        table.replaceChildren(
            h("div", { class: "mono", text: `${name}, table 0x${lut.toString(16)}` }),
            h("p", { class: "note", style: "margin:4px 0 10px", text: text + (kind === "finish" ? " The article's authors found these four with a SAT solver and do not explain them. The sequence gives the right next state for all 512 combinations of a cell and its 8 neighbors." : "") }),
            h("div", { class: "t3grid" }, rows),
            h("p", { class: "note", style: "margin:10px 0 0", text: "Each row is one combination of the three input bits. The result column is the 8 bits of the table, read from the bottom row up." })
        );
    }
    render();
}

function simd() {
    let width = 8;
    const row = $("#s-row");
    const nodes = cellGrid(row, 16, 1);
    nodes.forEach((n) => (n.style.aspectRatio = "1.6"));
    const gainText = (w) => {
        const d = bench();
        if (!d) return "";
        const size = d.nearest(4096);
        const id = w === 4 ? "avx2" : "avx512";
        if (w === 1 || !d.at(id, size)) return "";
        return `Measured on a ${size}x${size} grid, ${(d.at(id, size) / d.at("t4", size)).toFixed(1)}x as fast as 64-bit`;
    };
    let tick = 0;
    const play = toggle($("#s-play"), !reduce, ["Play", "Pause"], () => {});
    function draw() {
        const ticks = 16 / width;
        nodes.forEach((n, i) => {
            const t = Math.floor(i / width);
            n.classList.toggle("on", t < tick);
            n.classList.toggle("me", t === tick);
            n.textContent = "";
        });
        $("#s-ticks").textContent = ticks;
        $("#s-cells").textContent = width * 64;
        $("#s-gain").textContent = gainText(width);
    }
    seg($("#s-kind"), [{ v: 1, t: "64-bit, 1 block" }, { v: 4, t: "AVX2, 4 blocks" }, { v: 8, t: "AVX-512, 8 blocks" }], 8, (v) => ((width = v), (tick = 0), draw()));
    every(row, 450, () => {
        if (!play.playing) return;
        tick = (tick + 1) % (16 / width + 1);
        if (tick === 16 / width) {
            nodes.forEach((n) => n.classList.remove("me"));
            nodes.forEach((n) => n.classList.add("on"));
            return;
        }
        draw();
    });
    draw();

    const svg = $("#sh-svg");
    let mode = "two";
    const prev = [1, 0, 1, 1, 0, 1, 0, 1],
        cur = [0, 1, 1, 0, 1, 1, 1, 0];
    const CW = 30;
    function bits(x, y, arr, label, hl = {}) {
        const g = s("g");
        g.append(s("text", { x: 0, y: y + 20, "font-size": 13, class: "mono dim", text: label }));
        arr.forEach((v, i) => {
            const on = v === 1;
            g.append(
                s("rect", { x: x + i * CW, y, width: CW - 2, height: CW - 2, fill: on ? css("--ink") : css("--paper"), stroke: hl[i] ? css("--accent") : css("--line"), "stroke-width": hl[i] ? 3 : 1 })
            );
        });
        return g;
    }
    function shift() {
        svg.replaceChildren();
        const X = 150;
        svg.append(bits(X, 10, prev, "prev block", { 7: 1 }), bits(X, 50, cur, "this block"));
        svg.append(s("text", { x: X + 8 * CW + 14, y: 30, "font-size": 12, class: "dim", text: "8 of 64 bits" }));
        const shl = [0, ...cur.slice(0, 7)];
        const edge = [prev[7], 0, 0, 0, 0, 0, 0, 0];
        const out = [prev[7], ...cur.slice(0, 7)];
        if (mode === "two") {
            svg.append(bits(X, 100, shl, "this << 1"), bits(X, 140, edge, "prev >> 7", { 0: 1 }), bits(X, 190, out, "or", { 0: 1 }));
            svg.append(s("line", { x1: X, x2: X + 8 * CW, y1: 182, y2: 182, stroke: css("--ink"), "stroke-width": 2 }));
        } else {
            svg.append(bits(X, 120, out, "shld", { 0: 1 }));
        }
        const toY = mode === "two" ? 190 : 120;
        const lx = X - 14;
        svg.append(
            s("path", { d: `M${X + 7 * CW + 13} 40 L${X + 7 * CW + 13} 46 L${lx} 46 L${lx} ${toY + 14} L${X - 2} ${toY + 14}`, fill: "none", stroke: css("--accent"), "stroke-width": 2 }),
            s("path", { d: `M${X - 8} ${toY + 8} L${X - 2} ${toY + 14} L${X - 8} ${toY + 20}`, fill: "none", stroke: css("--accent"), "stroke-width": 2 })
        );
        $("#sh-count").textContent = mode === "two" ? 3 : 1;
        $("#sh-text").textContent = mode === "two" ? "Shift this block, shift the previous block the other way, then combine them with OR" : "One instruction (shld) shifts across the two blocks";
    }
    seg($("#sh-mode"), [{ v: "two", t: "Without VBMI2" }, { v: "one", t: "With VBMI2" }], "two", (v) => ((mode = v), shift()));
    shift();

    const ids = ["d-avx2", "d-f", "d-vbmi"];
    function dispatch() {
        const [avx2, f, vbmi] = ids.map((i) => $("#" + i).checked);
        const pick = f && vbmi ? 2 : avx2 ? 1 : 0;
        const list = [
            ["64-bit", "1 block per instruction. Works on any x86-64 processor."],
            ["AVX2", "4 blocks per instruction. Needs AVX2."],
            ["AVX-512", "8 blocks per instruction. Needs AVX-512F and VBMI2."],
        ];
        $("#d-kernels").replaceChildren(...list.map(([t, d], i) => h("div", { class: "kernel" + (i === pick ? " pick" : "") }, h("b", { text: t }), d)));
    }
    ids.forEach((i) => $("#" + i).addEventListener("change", dispatch));
    dispatch();
}

function threads() {
    const svg = $("#t-svg");
    const rows = 32,
        RH = 9;
    let T = 4,
        hot = -1,
        phase = 0;
    const allCores = () => (current ? current.system.physicalCores : 4);
    const shownCores = () => Math.min(allCores(), 8);
    function draw() {
        const cores = shownCores();
        const height = Math.max(rows * RH + 40, cores * 76 + 30);
        const width = Math.round(svg.clientWidth) || 700;
        const narrow = width < 560;
        const VW = narrow ? width : 700;
        const X = narrow ? 0 : 20,
            W = narrow ? Math.round(VW * 0.42) : 300,
            CX = narrow ? W + 34 : 420,
            CW = VW - CX - (narrow ? 1 : 30),
            BW = narrow ? Math.floor((CW - 24) / 2) : 100;
        svg.setAttribute("viewBox", `0 0 ${VW} ${height}`);
        svg.replaceChildren();
        const bands = Array.from({ length: T }, (_, k) => [Math.floor((rows * k) / T), Math.floor((rows * (k + 1)) / T)]);
        const tones = ["rgba(0,0,0,0.07)", "rgba(0,0,0,0.15)"];
        bands.forEach(([a, b], k) => {
            const on = k === hot;
            svg.append(s("rect", { x: X, y: 20 + a * RH, width: W, height: (b - a) * RH, fill: tones[k % 2], stroke: on ? css("--accent") : css("--ink"), "stroke-width": on ? 3 : 1, onpointerenter: () => ((hot = k), draw()), onpointerleave: () => ((hot = -1), draw()) }));
            const y = a * RH + ((phase * 2) % ((b - a) * RH));
            svg.append(s("rect", { x: X, y: 20 + y, width: W, height: 4, fill: css("--accent"), "pointer-events": "none" }));
            svg.append(s("text", { x: X + W - 10, y: 20 + ((a + b) / 2) * RH + 5, "text-anchor": "end", "font-size": narrow ? 12 : 13, "font-weight": 700, "pointer-events": "none", stroke: "var(--paper)", "stroke-width": 4, "paint-order": "stroke", text: `Rows ${Math.round(a * 128)} to ${Math.round(b * 128) - 1}${narrow ? "" : " of 4096"}` }));
        });
        svg.append(s("text", { x: X, y: 12, "font-size": 12, class: "dim", text: narrow ? "Rows of a 4096-row grid" : "Rows of the grid, split into bands" }));
        if (allCores() > cores) svg.append(s("text", { x: CX, y: 12, "font-size": 12, class: "dim", text: `First ${cores} of ${allCores()} cores` }));
        for (let c = 0; c < cores; c++) {
            const y = 20 + c * 76,
                used = c < T,
                on = c === hot;
            svg.append(s("rect", { x: CX, y, width: CW, height: 62, fill: "none", stroke: on ? css("--accent") : used ? css("--ink") : css("--line"), "stroke-width": on ? 3 : 1, onpointerenter: () => ((hot = c < T ? c : -1), draw()), onpointerleave: () => ((hot = -1), draw()) }));
            svg.append(s("text", { x: CX + 10, y: y + 22, "font-size": 14, "font-weight": 700, "pointer-events": "none", text: `Core ${c}` }));
            svg.append(
                s("rect", { x: CX + 10, y: y + 32, width: BW, height: 22, fill: used ? css("--ink") : "none", stroke: css("--ink") }),
                s("text", { x: CX + 10 + BW / 2, y: y + 48, "text-anchor": "middle", "font-size": 12, style: used ? "fill:var(--paper)" : "fill:var(--dim)", text: used ? `Thread ${c}` : "Not used" }),
                s("rect", { x: CX + 14 + BW, y: y + 32, width: BW, height: 22, fill: "var(--paper-deep)", stroke: css("--line"), "stroke-dasharray": "3 3" }),
                s("text", { x: CX + 14 + BW * 1.5, y: y + 48, "text-anchor": "middle", "font-size": 12, class: "dim", text: narrow ? "Idle" : "Idle thread" })
            );
            if (used) {
                const [a, b] = bands[c];
                const my = 20 + ((a + b) / 2) * RH;
                svg.append(s("path", { d: `M${X + W} ${my} L${X + W + (CX - X - W) / 2} ${my} L${X + W + (CX - X - W) / 2} ${y + 31} L${CX} ${y + 31}`, fill: "none", stroke: on ? css("--accent") : css("--ink"), "stroke-width": on ? 3 : 1.5, "pointer-events": "none" }));
            }
        }
    }
    $("#t-n").addEventListener("input", (e) => {
        T = +e.target.value;
        $("#t-out").textContent = T;
        draw();
    });
    onData(() => {
        T = shownCores();
        $("#t-n").max = T;
        $("#t-n").value = T;
        $("#t-out").textContent = T;
        draw();
    });
    new ResizeObserver(() => draw()).observe(svg);
    every(svg, 80, () => {
        if (reduce) return;
        phase = (phase + 1) % 1000;
        draw();
    });
}

function passes() {
    const svg = $("#g-svg");
    const H = 128,
        SEAM = 64,
        PX = 5.4,
        GY = 8,
        X0 = 60,
        BASE = 300;
    let G = 12,
        tile = 0;
    const play = toggle($("#g-play"), !reduce, ["Play", "Pause"], () => {});
    function draw() {
        const top = BASE - G * GY - 24;
        svg.setAttribute("viewBox", `0 ${top} 760 ${BASE + 40 - top}`);
        svg.replaceChildren();
        svg.append(s("defs", {}, s("pattern", { id: "hatch2", width: 6, height: 6, patternUnits: "userSpaceOnUse" }, s("path", { d: "M0 6L6 0", stroke: "#17181c", "stroke-opacity": 0.4 }))));
        const rx = (r) => X0 + r * PX,
            gy = (g) => BASE - (g + 1) * GY;
        const rect = (a, b, g, fill, extra = {}) => b > a && svg.append(s("rect", { x: rx(a), y: gy(g), width: (b - a) * PX, height: GY - 1, fill, ...extra }));
        for (let g = 0; g < G; g++) {
            rect(0, SEAM - g, g, "rgba(23,24,28,0.16)");
            rect(SEAM + g, H, g, "rgba(23,24,28,0.16)");
            if (g > 0) {
                rect(SEAM - g, SEAM + g, g, css("--paper-deep"));
                rect(SEAM - g, SEAM + g, g, "url(#hatch2)");
            }
        }
        const T = 16;
        for (const [first, last, above, below] of [[0, SEAM, false, true], [SEAM, H, true, false]]) {
            const y = first + (tile % (last - first + G + T)) - T + 2;
            for (let g = 0; g < G; g++) {
                const lo = Math.max(y - g, above ? first + g : first),
                    hi = Math.min(y + T - g, below ? last - g : last);
                rect(lo, hi, g, css("--accent"));
            }
        }
        svg.append(s("line", { x1: rx(SEAM), x2: rx(SEAM), y1: gy(Math.max(G, 1) - 1) - 6, y2: BASE + 8, stroke: css("--ink"), "stroke-dasharray": "3 3" }));
        svg.append(s("line", { x1: X0, x2: rx(H), y1: BASE, y2: BASE, stroke: css("--ink") }));
        svg.append(
            s("text", { x: rx(SEAM / 2), y: BASE + 26, "text-anchor": "middle", "font-size": 13, "font-weight": 700, text: "Band of thread 0" }),
            s("text", { x: rx(SEAM + SEAM / 2), y: BASE + 26, "text-anchor": "middle", "font-size": 13, "font-weight": 700, text: "Band of thread 1" }),
            s("text", { x: X0 - 8, y: BASE - 2, "text-anchor": "end", "font-size": 12, class: "dim", text: "gen 0" }),
            s("text", { x: X0 - 8, y: gy(G - 1) + 8, "text-anchor": "end", "font-size": 12, class: "dim", text: `gen ${G - 1}` })
        );
        $("#g-gens").textContent = G;
        $("#g-g").textContent = G;
        $("#g-wait").textContent = G > 1 ? 2 : 1;
        $("#g-cache").textContent = T + G;
        $("#g-out").textContent = G;
    }
    $("#g-n").addEventListener("input", (e) => ((G = +e.target.value), (tile = 0), draw()));
    every(svg, 70, () => {
        if (!play.playing) return;
        tile += 2;
        draw();
    });
    draw();
}

function gpu() {
    const svg = $("#u-svg");
    const SC = 1,
        CW = 1.6,
        X0 = 20,
        Y0 = 14;
    let g = 0;
    const play = toggle($("#u-play"), !reduce, ["Play", "Pause"], () => {});
    function draw() {
        svg.replaceChildren();
        const x = (c) => X0 + c * CW,
            y = (r) => Y0 + r * SC;
        svg.append(s("rect", { x: x(0), y: y(0), width: 128 * CW, height: 512, fill: css("--red-soft"), stroke: css("--red") }));
        svg.append(s("rect", { x: x(g), y: y(g), width: (128 - 2 * g) * CW, height: 512 - 2 * g, fill: css("--paper") }));
        for (let i = 0; i < 64; i++) svg.append(s("line", { x1: x(0), x2: x(128), y1: y(i * 8), y2: y(i * 8), stroke: css("--hair") }));
        svg.append(s("rect", { x: x(32), y: y(32), width: 64 * CW, height: 448, fill: "none", stroke: css("--accent"), "stroke-width": 2.5, "stroke-dasharray": "6 4" }));
        svg.append(
            s("rect", { x: x(g), y: y(g), width: (128 - 2 * g) * CW, height: 512 - 2 * g, fill: "none", stroke: css("--ink"), "stroke-width": 1 }),
            s("text", { x: x(64), y: 10, "text-anchor": "middle", "font-size": 12, class: "dim", text: "128 cells wide" }),
            s("text", { x: x(0) - 6, y: y(256), "text-anchor": "middle", "font-size": 12, class: "dim", transform: `rotate(-90 ${x(0) - 6} ${y(256)})`, text: "512 rows tall" })
        );
        const rows = 512 - 2 * g,
            cols = 128 - 2 * g;
        $("#u-valid").textContent = `${rows}x${cols}`;
        $("#u-out").textContent = g;
        $("#u-g").value = g;
    }
    $("#u-g").addEventListener("input", (e) => ((g = +e.target.value), draw()));
    every(svg, 160, () => {
        if (!play.playing) return;
        g = g >= 32 ? 0 : g + 1;
        draw();
    });
    draw();

    const w = $("#w-svg");
    const phases = ["Each work-item copies its top and bottom row to local memory.", "All work-items wait here until everyone has written.", "Each work-item reads the edge rows of its two neighbors.", "Each work-item computes its 8 rows for one generation."];
    let ph = 0;
    const IH = 14,
        ITEM = 8 * IH,
        GAP = 22,
        TOP = 64,
        IX = 20;
    function items() {
        w.replaceChildren();
        const iy = (i) => TOP + i * (ITEM + GAP);
        const hot = css("--accent"),
            ink = css("--ink");
        w.append(s("text", { x: IX, y: 14, "font-size": 12, class: "dim", text: "Work-items (8 rows each)" }), s("text", { x: 200, y: 14, "font-size": 12, class: "dim", text: "Local memory" }));
        for (let i = 0; i < 3; i++) {
            for (let r = 0; r < 8; r++) {
                const edge = r === 0 || r === 7;
                const writing = ph === 0 && edge,
                    computing = ph === 3;
                w.append(s("rect", { x: IX, y: iy(i) + r * IH, width: 90, height: IH - 1, fill: computing ? hot : writing ? hot : edge ? "rgba(23,24,28,0.3)" : "rgba(23,24,28,0.13)" }));
            }
            w.append(s("text", { x: IX + 100, y: iy(i) + 4 * IH + 4, "font-size": 12, text: `Work-item ${i}` }));
        }
        const slot = (x, yy, filled) => {
            w.append(s("rect", { x, y: yy, width: 70, height: 14, fill: filled ? ink : "none", stroke: ink }));
        };
        w.append(s("text", { x: 200, y: 32, "font-size": 11, class: "mono dim", text: "last_rows" }), s("text", { x: 290, y: 32, "font-size": 11, class: "mono dim", text: "first_rows" }));
        for (let i = 0; i < 3; i++) {
            slot(200, iy(i) + ITEM - 4, ph !== 3);
            slot(290, iy(i) - 4, ph !== 3);
        }
        slot(200, iy(0) - 22, false);
        w.append(s("text", { x: 274, y: iy(0) - 11, "text-anchor": "end", "font-size": 10, class: "dim", text: "0" }));
        slot(290, iy(2) + ITEM + 8, false);
        w.append(s("text", { x: 284, y: iy(2) + ITEM + 19, "text-anchor": "end", "font-size": 10, class: "dim", text: "0" }));
        if (ph === 1) {
            w.append(s("line", { x1: 0, x2: 400, y1: iy(1) - GAP / 2 + 0, y2: iy(1) - GAP / 2, stroke: css("--red"), "stroke-width": 2, "stroke-dasharray": "5 4" }));
            w.append(s("line", { x1: 0, x2: 400, y1: iy(2) - GAP / 2, y2: iy(2) - GAP / 2, stroke: css("--red"), "stroke-width": 2, "stroke-dasharray": "5 4" }));
        }
        if (ph === 2) {
            for (let i = 0; i < 3; i++) {
                w.append(s("path", { d: `M200 ${iy(i) - 2} L${IX + 110} ${iy(i) - 2}`, stroke: hot, "stroke-width": 2, fill: "none" }));
                w.append(s("path", { d: `M290 ${iy(i) + ITEM + 3} L${IX + 110} ${iy(i) + ITEM + 3}`, stroke: hot, "stroke-width": 2, fill: "none" }));
            }
        }
        $("#w-read").textContent = `Step ${ph + 1} of 4, repeated every generation. ${phases[ph]}`;
    }
    every(w, 1000, () => {
        if (reduce) return;
        ph = (ph + 1) % 4;
        items();
    });
    w.addEventListener("click", () => ((ph = (ph + 1) % 4), items()));
    items();
}

const icon = (...parts) => s("svg", { viewBox: "0 0 28 28", fill: "none", stroke: "#17181c", "stroke-width": 1.6, "aria-hidden": "true" }, ...parts);
const sq = (x, y, w = 6, fill = "#17181c") => s("rect", { x, y, width: w, height: w, fill });
const ICONS = {
    pattern: () => icon(sq(11, 3), sq(17, 9), sq(5, 15), sq(11, 15), sq(17, 15)),
    grid: () => icon(s("rect", { x: 2, y: 4, width: 24, height: 20, "stroke-dasharray": "3 2" }), s("rect", { x: 8, y: 9, width: 12, height: 10 }), s("path", { d: "M14 9V19M8 14H20" })),
    engine: () => icon(s("path", { d: "M14 3V13M14 13L5 24M14 13L23 24" }), sq(11, 1, 6), sq(2, 22, 6), sq(20, 22, 6)),
    bands: () => icon(s("rect", { x: 3, y: 3, width: 22, height: 6 }), s("rect", { x: 3, y: 11, width: 22, height: 6, fill: "#17181c" }), s("rect", { x: 3, y: 19, width: 22, height: 6 })),
    tiles: () => icon(s("path", { d: "M12 4H24L20 12H8Z" }), s("path", { d: "M8 12H20L16 20H4Z", fill: "#17181c" }), s("path", { d: "M4 20H16L12 26H2Z" })),
    kernel: () => icon(s("path", { d: "M5 3V25M11 3V25M17 3V25M23 3V25" }), s("path", { d: "M2 10H26M2 18H26", stroke: "#0b6b3f", "stroke-width": 2.4 })),
    groups: () => icon(s("rect", { x: 3, y: 3, width: 10, height: 10 }), s("rect", { x: 15, y: 3, width: 10, height: 10 }), s("rect", { x: 3, y: 15, width: 10, height: 10, fill: "#17181c" }), s("rect", { x: 15, y: 15, width: 10, height: 10 })),
    memory: () => icon(s("rect", { x: 2, y: 4, width: 24, height: 20 }), s("rect", { x: 7, y: 9, width: 14, height: 10, fill: "#17181c" })),
    swap: () => icon(s("rect", { x: 2, y: 3, width: 10, height: 10 }), s("rect", { x: 16, y: 15, width: 10, height: 10, fill: "#17181c" }), s("path", { d: "M14 8H24V13M14 20H4V15" })),
    texture: () => icon(sq(3, 3, 6), sq(11, 3, 6, "none"), sq(19, 3, 6), sq(3, 11, 6, "none"), sq(11, 11, 6), sq(19, 11, 6, "none"), sq(3, 19, 6), sq(11, 19, 6, "none"), sq(19, 19, 6)),
    shader: () => icon(s("rect", { x: 3, y: 3, width: 22, height: 22 }), s("path", { d: "M14 3V25M3 14H25" }), sq(11, 11, 6)),
};

function pipeline() {
    const top = [
        { id: "pattern", t: "Pattern", d: "File or random fill", icon: "pattern", text: "The starting grid comes from a pattern file in RLE format, or from a random fill. It only sets the first generation. Speed does not depend on it.", file: "src/Pattern.cpp", link: null },
        { id: "grid", t: "Packed grid", d: "1 bit per cell, padded", icon: "grid", text: "The cells are packed 64 to a block and surrounded by dead padding. Each row starts on a cache line, so wide loads never straddle two of them.", file: "src/Grid.cpp", link: "#packing" },
        { id: "engine", t: "Engine", d: "CPU kernel or GPU", icon: "engine", text: "An engine is one way of computing generations. The viewer lists the ones this device supports, which are the CPU kernels up to the widest SIMD one and each GPU. Tab switches engine and keeps the same grid.", file: "src/Engine.cpp", link: "#simd" },
    ];
    const cpu = [
        { id: "bands", t: "Bands", d: "Rows split between cores", icon: "bands", text: "The rows are split into one band per physical core. Each thread is pinned to its core and owns its band. Slower efficiency cores get fewer rows.", file: "src/Cpu/CpuEngine.cpp", link: "#threads", lane: "cpu" },
        { id: "tiles", t: "Tiles", d: "Several generations at once", icon: "tiles", text: "A tile of 16 rows is advanced through up to 32 generations while it is still in cache. The seams between bands are finished in a second phase.", file: "src/Cpu/CpuEngine.cpp", link: "#passes", lane: "cpu" },
        { id: "kernel", t: "SIMD kernel", d: "Next state, 1 to 8 blocks", icon: "kernel", text: "Shifts and adders turn three rows into the next row, 64 to 512 cells per instruction.", file: "src/Cpu/StepRowsKernel.hpp", link: "#counting", lane: "cpu" },
    ];
    const gpuNodes = [
        { id: "groups", t: "Work-groups", d: "Grid cut in pieces", icon: "groups", text: "The grid is cut into work-groups of 64 work-items. Each loads 512 rows and 32 extra cells on each side.", file: "src/Gpu/GpuEngine.cpp", link: "#gpu", lane: "gpu" },
        { id: "local", t: "Local memory", d: "Edge rows shared", icon: "memory", text: "Each work-item keeps 8 rows in registers. Only the top and bottom rows go through local memory, with a barrier between generations.", file: "src/Gpu/Step.cl", link: "#gpu", lane: "gpu" },
        { id: "gkernel", t: "OpenCL kernel", d: "Next state, 128 bits", icon: "kernel", text: "The same adders run on 128 bits per work-item. After 32 generations only the middle, where results are still correct, is stored.", file: "src/Gpu/Step.cl", link: "#counting", lane: "gpu" },
    ];
    const end = [
        { id: "swap", t: "Swap buffers", d: "Old and new grid swap", icon: "swap", text: "Two grids take turns as source and target, so a pass never reads what it is writing. The result of a pass is the grid that was just written.", file: "src/Cpu/CpuEngine.cpp", link: null },
        { id: "texture", t: "Texture", d: "Uploaded as it is", icon: "texture", text: "The packed blocks are uploaded unchanged as an OpenGL texture, 32 cells per texel. With the GPU engine, the grid is first copied back from GPU memory.", file: "viewer/Renderer.cpp", link: null },
        { id: "shader", t: "Shader", d: "Draws each cell", icon: "shader", text: "The fragment shader finds the block under each pixel and tests its bit. Zooming and panning cost nothing extra.", file: "viewer/Grid.frag", link: null },
    ];
    const all = { cpu: [...top, ...cpu, ...end], gpu: [...top, ...gpuNodes, ...end] };
    const loopStart = top.length;
    let lane = "cpu",
        sel = 0;
    const nodes = {};
    const box = $("#pipe");
    const svg = $("#pp-svg");
    const mk = (n) => {
        const b = h("button", { type: "button", class: "node", onclick: () => ((lane = n.lane || lane), (sel = all[lane].findIndex((x) => x.id === n.id)), stop(), render()) }, ICONS[n.icon](), h("span", {}, h("b", { text: n.t }), h("small", { text: n.d })));
        nodes[n.id] = b;
        return b;
    };
    $("#pp-top").append(...top.map(mk));
    const lanes = $("#pp-lanes");
    for (const [list, name] of [[cpu, "CPU"], [gpuNodes, "GPU"]]) lanes.append(h("div", { class: "pp-lane" }, h("div", { class: "name", text: name }), ...list.map(mk)));
    $("#pp-end").append(...end.map(mk));

    const pairs = [];
    for (const k of ["cpu", "gpu"]) for (let i = 0; i < 8; i++) if (!pairs.some((p) => p[0] === all[k][i].id && p[1] === all[k][i + 1].id)) pairs.push([all[k][i].id, all[k][i + 1].id]);

    function draw() {
        const o = box.getBoundingClientRect();
        svg.setAttribute("viewBox", `0 0 ${o.width} ${o.height}`);
        svg.replaceChildren();
        const R = (id) => {
            const r = nodes[id].getBoundingClientRect();
            return { t: r.top - o.top, b: r.bottom - o.top, cx: (r.left + r.right) / 2 - o.left };
        };
        const onPath = new Set(all[lane].slice(0, sel).map((n, k) => n.id + ">" + all[lane][k + 1].id));
        const edge = (a, b, on) => {
            const A = R(a),
                B = R(b);
            const mid = Math.abs(A.cx - B.cx) < 2 ? null : A.b + (B.t - A.b) * (cpu.some((n) => n.id === b) || gpuNodes.some((n) => n.id === b) ? 0.3 : 0.6);
            const d = mid === null ? `M${A.cx} ${A.b} V${B.t - 2}` : `M${A.cx} ${A.b} V${mid} H${B.cx} V${B.t - 2}`;
            const c = on ? css("--accent") : css("--ink");
            svg.append(s("path", { d, fill: "none", stroke: c, "stroke-width": on ? 3 : 1.6 }), s("path", { d: `M${B.cx - 6} ${B.t - 11} L${B.cx} ${B.t - 1} L${B.cx + 6} ${B.t - 11}Z`, fill: c }));
        };
        pairs.filter(([a, b]) => !onPath.has(a + ">" + b)).forEach(([a, b]) => edge(a, b, false));
        pairs.filter(([a, b]) => onPath.has(a + ">" + b)).forEach(([a, b]) => edge(a, b, true));
        const y1 = Math.min(R("bands").t, R("groups").t) - 6,
            y2 = R("shader").b;
        svg.append(
            s("path", { d: `M26 ${y1} H18 V${y2} H26`, fill: "none", stroke: css("--dim"), "stroke-width": 1.5 }),
            s("text", { x: 0, y: 0, transform: `translate(12 ${(y1 + y2) / 2}) rotate(-90)`, "text-anchor": "middle", "font-size": 12, class: "dim", text: "Repeated for every frame" })
        );
    }
    function render() {
        const cur = all[lane][sel];
        for (const id in nodes) nodes[id].setAttribute("aria-pressed", String(id === cur.id));
        setLane(lane);
        $("#pp-detail").replaceChildren(
            h("div", { class: "step", text: `Stage ${sel + 1} of ${all[lane].length}, ${sel < loopStart ? "runs once at startup" : "repeats for every frame"}` }),
            h("h3", { text: cur.t }),
            h("p", { text: cur.text }),
            h("p", { class: "src", style: "margin:0" }, h("a", { href: "https://github.com/augustin-grosnon/simd-gpu-game-of-life/blob/main/" + cur.file }, cur.file), cur.link ? h("span", {}, "   ") : null, cur.link ? h("a", { href: cur.link }, "Read the section") : null)
        );
        draw();
    }
    const setLane = seg($("#pp-lane"), [{ v: "cpu", t: "CPU path" }, { v: "gpu", t: "GPU path" }], lane, (v) => ((lane = v), render()));
    const play = toggle($("#pp-play"), false, ["Play", "Pause"], () => {});
    function stop() {
        play.set(false);
    }
    const forward = () => {
        sel = sel + 1 >= all[lane].length ? loopStart : sel + 1;
        render();
    };
    $("#pp-next").onclick = () => {
        stop();
        forward();
    };
    $("#pp-back").onclick = () => {
        stop();
        sel = Math.max(0, sel - 1);
        render();
    };
    every(box, 2200, () => {
        if (play.playing) forward();
    });
    new ResizeObserver(draw).observe(box);
    render();
}

function results() {
    let size,
        unit = "gen",
        hot = null;
    let d;
    const val = (sr, i) => (unit === "gen" ? sr.v[i] : sr.v[i] * d.sizes[i] ** 2);
    const unitText = () => (unit === "gen" ? "generations per second" : "cells per second");
    const short = (x) => (x >= 1e12 ? (x / 1e12).toFixed(2) + " T" : x >= 1e9 ? (x / 1e9).toFixed(1) + " G" : x >= 1e6 ? (x / 1e6).toFixed(1) + " M" : x >= 1e3 ? (x / 1e3).toFixed(1) + " k" : x.toFixed(0));
    const fmtVal = (x) => (unit === "gen" ? fmt(x) : short(x));

    function bars() {
        const order = ["t1", "t4", "avx2", "avx512", "gpu"];
        const items = order.map((id) => d.series.find((x) => x.id === id)).filter((x) => x && x.v[size]);
        const base = d.at("t1", d.sizes[size]) && val(d.series.find((x) => x.id === "t1"), size);
        const max = Math.max(...items.map((x) => val(x, size)));
        const host = $("#r-bars");
        host.replaceChildren();
        items.forEach((sr) => {
            const v = val(sr, size);
            const over = () => ((hot = sr.id), chart());
            const out = () => ((hot = null), chart());
            const label = h("span", { text: sr.name, onpointerenter: over, onpointerleave: out });
            const track = h("div", { class: "track", onpointerenter: over, onpointerleave: out }, h("div", { class: "fill" + (v === max ? " best" : ""), style: `width:${(v / max) * 100}%` }));
            const value = h("span", { class: "val", onpointerenter: over, onpointerleave: out }, fmtVal(v) + " ", h("em", { text: !base || v === base ? "" : `${(v / base).toFixed(1)}x` }));
            host.append(label, track, value);
        });
    }

    const cpuVersions = { avx512: "AVX-512", avx2: "AVX2", t4: "64-bit", t1: "64-bit, 1 thread" };
    const versions = { cpu: "Fastest on CPU", ...cpuVersions, gpu: "GPU" };
    let cmpVersion = "cpu";
    let compare = () => {};
    function setUpComparison() {
        const all = DEVICES.filter((device) => device.benchmark).map((device) => bench(device));
        const cpuSpeed = (b, version, side) => {
            const id = version === "cpu" ? b.fastest(side, Object.keys(cpuVersions)) : version;
            const spec = `${coresText(b.sys)}, ${bytesText(b.sys.l3Bytes)} L3`;
            return { name: b.name, spec: version === "cpu" ? `${cpuVersions[id]}, ${spec}` : spec, v: b.at(id, side) };
        };
        const speedsOf = (version, side) =>
            all
                .flatMap((b) => (version === "gpu" ? b.gpus.map((gpu) => ({ name: gpu.name, spec: `with ${b.name}`, v: gpu.at(side) })) : cpuSpeed(b, version, side)))
                .filter((x) => x.v)
                .sort((x, y) => y.v - x.v);
        const sides = [...new Set(all.flatMap((b) => b.sizes))].sort((x, y) => x - y).filter((n) => Object.keys(versions).some((id) => speedsOf(id, n).length > 1));
        $("#r-compare-fig").hidden = !sides.length;
        if (!sides.length) return;
        const ids = Object.keys(versions).filter((id) => sides.some((n) => speedsOf(id, n).length > 1));
        if (!ids.includes(cmpVersion)) cmpVersion = ids[0];

        const setCompared = dropdown($("#cmp-size"), sizeOptions(sides), side, setSide);
        dropdown($("#cmp-version"), ids.map((id) => ({ v: id, t: versions[id] })), cmpVersion, (v) => ((cmpVersion = v), compare()));
        compare = () => {
            const shown = nearest(sides, side);
            setCompared(shown);
            const rows = speedsOf(cmpVersion, shown);
            const [first, last] = [rows[0], rows[rows.length - 1]];
            $("#cmp-lead").hidden = rows.length < 2;
            if (rows.length > 1) {
                setText("cmp-first", first.name);
                setText("cmp-last", last.name);
                setText("cmp-x", timesText(first.v / last.v));
            }
            $("#r-cmp").replaceChildren(
                ...rows.flatMap((x) => [
                    h("span", {}, x.name, h("br"), h("span", { class: "dim", text: x.spec })),
                    h("div", { class: "track" }, h("div", { class: "fill" + (x === first ? " best" : ""), style: `width:${(x.v / first.v) * 100}%` })),
                    h("span", { class: "val" }, speedText(x.v) + " ", h("em", { text: x === last ? "" : timesText(x.v / last.v) })),
                ])
            );
        };
    }

    const svg = $("#r-chart");
    const M = { l: 70, r: 140, t: 18, b: 52 },
        W = 820,
        H = 440;
    function chart() {
        svg.replaceChildren();
        const known = (sr) => d.sizes.map((_, i) => i).filter((i) => sr.v[i]);
        const all = d.series.flatMap((sr) => known(sr).map((i) => val(sr, i)));
        const lo = Math.floor(Math.log10(Math.min(...all))),
            hi = Math.ceil(Math.log10(Math.max(...all)));
        const x = (i) => M.l + (i / (d.sizes.length - 1)) * (W - M.l - M.r),
            y = (v) => M.t + (1 - (Math.log10(v) - lo) / (hi - lo)) * (H - M.t - M.b);
        for (let e = lo; e < hi; e++) for (let m = 2; m < 10; m++) svg.append(s("line", { x1: M.l - 5, x2: M.l, y1: y(m * 10 ** e), y2: y(m * 10 ** e), stroke: css("--ink") }));
        svg.append(s("line", { x1: M.l, x2: M.l, y1: M.t, y2: H - M.b, stroke: css("--ink") }));
        for (let e = lo; e <= hi; e++) {
            svg.append(s("line", { x1: M.l, x2: W - M.r, y1: y(10 ** e), y2: y(10 ** e), stroke: css("--hair") }), s("text", { x: M.l - 8, y: y(10 ** e) + 4, "text-anchor": "end", "font-size": 12, class: "dim mono", text: e >= 9 ? `1e${e}` : short(10 ** e).replace(".0", "") }));
        }
        svg.append(s("rect", { x: x(size) - 14, y: M.t, width: 28, height: H - M.t - M.b, fill: css("--accent-soft") }));
        d.sizes.forEach((n, i) => {
            svg.append(s("text", { x: x(i), y: H - M.b + 20, "text-anchor": "middle", "font-size": 12, class: "dim mono", text: n }), s("rect", { x: x(i) - 20, y: M.t, width: 40, height: H - M.t - M.b, fill: "transparent", style: "cursor:pointer", onclick: () => setSide(n) }));
        });
        svg.append(s("text", { x: (M.l + W - M.r) / 2, y: H - 8, "text-anchor": "middle", "font-size": 12, class: "dim", text: "Grid side in cells" }), s("text", { x: M.l, y: 10, "font-size": 12, class: "dim", text: unitText() }));
        const marks = {
            avx512: (cx, cy, c) => s("rect", { x: cx - 4, y: cy - 4, width: 8, height: 8, fill: c }),
            avx2: (cx, cy, c) => s("path", { d: `M${cx} ${cy - 5} L${cx + 5} ${cy + 4} L${cx - 5} ${cy + 4}Z`, fill: c }),
            gpu: (cx, cy, c) => s("circle", { cx, cy, r: 4.5, fill: c }),
            t4: (cx, cy, c) => s("path", { d: `M${cx - 5} ${cy - 5} L${cx + 5} ${cy + 5} M${cx + 5} ${cy - 5} L${cx - 5} ${cy + 5}`, stroke: c, "stroke-width": 2 }),
            t1: (cx, cy, c) => s("path", { d: `M${cx} ${cy - 5} L${cx + 5} ${cy} L${cx} ${cy + 5} L${cx - 5} ${cy}Z`, fill: "none", stroke: c, "stroke-width": 1.8 }),
        };
        const dash = { avx512: "", avx2: "", gpu: "2 0", t4: "6 3", t1: "2 3" };
        const ordered = [...d.series].sort((a, b) => (a.id === hot) - (b.id === hot));
        const labelY = d.series.map((sr) => ({ sr, y: y(val(sr, known(sr).at(-1))) })).sort((a, b) => a.y - b.y);
        for (let i = 1; i < labelY.length; i++) labelY[i].y = Math.max(labelY[i].y, labelY[i - 1].y + 15);
        for (const sr of ordered) {
            const on = sr.id === hot;
            const c = on ? css("--accent") : css("--ink");
            const pts = known(sr).map((i) => `${x(i)},${y(val(sr, i))}`).join(" ");
            svg.append(s("polyline", { points: pts, fill: "none", stroke: c, "stroke-width": on ? 3.2 : 1.6, "stroke-dasharray": dash[sr.id], opacity: hot && !on ? 0.4 : 1 }));
            known(sr).forEach((i) => svg.append(marks[sr.id](x(i), y(val(sr, i)), c)));
        }
        for (const { sr, y: ly } of labelY) {
            svg.append(s("text", { x: W - M.r + 14, y: ly + 4, "font-size": 13, "font-weight": sr.id === hot ? 700 : 400, style: sr.id === hot ? "fill:var(--accent)" : "", text: sr.short }));
        }
    }
    function draw() {
        if (d) {
            const shown = d.nearest(side);
            size = d.sizes.indexOf(shown);
            dropdown($("#r-size"), sizeOptions(d.sizes), shown, setSide);
            bars();
            chart();
        }
        compare();
    }
    seg($("#r-unit"), [{ v: "gen", t: "Generations per second" }, { v: "cells", t: "Cells per second" }], unit, (v) => ((unit = v), draw()));
    setUpComparison();
    onData(() => {
        d = bench();
        draw();
    });
}

const speedText = (v) => (v < 10 ? v.toFixed(1) : fmt(v));
const timesText = (v) => `${v < 10 ? v.toFixed(v < 2 ? 2 : 1) : fmt(v)}x`;
const gridText = (size) => `${size}x${size} grid`;

function findStudy(device, key) {
    const [engine, name] = key.split("/");
    return device && device.optimizations && device.optimizations.studies.find((x) => x.engine === engine && x.name === name);
}

const deviceWithStudy = (key) => [current, ...DEVICES].find((d) => findStudy(d, key));

const otherDevice = (device) => (device === current ? null : `Measured on the ${device.name}, not on the ${current.name}`);

function gainChart(gains, shown) {
    const [W, H, top, base] = [400, 150, 30, 118];
    const step = W / gains.length;
    const highest = Math.max(1, ...gains.map((g) => g.gain));
    const x = (i) => step * (i + 0.5),
        y = (gain) => base - (gain / highest) * (base - top);
    const svg = s("svg", { viewBox: `0 0 ${W} ${H}`, width: "100%", class: "gains", role: "img", "aria-label": gains.map((g) => `${g.size}: ${timesText(g.gain)}`).join(", ") });
    svg.append(s("line", { x1: 0, x2: W, y1: base, y2: base, stroke: css("--line") }), s("line", { x1: 0, x2: W, y1: y(1), y2: y(1), stroke: css("--line"), "stroke-dasharray": "3 3" }));
    gains.forEach(({ size, gain }, i) => {
        const on = size === shown;
        svg.append(
            s("g", { class: "column" + (on ? " on" : ""), onclick: () => setSide(size) },
                s("rect", { x: i * step + 2, y: 0, width: step - 4, height: H }),
                s("text", { x: x(i), y: y(gain) - 10, "text-anchor": "middle", "font-size": 13, "font-weight": on ? 700 : 400, class: "mono", text: timesText(gain) }),
                s("text", { x: x(i), y: base + 20, "text-anchor": "middle", "font-size": 12, class: "dim mono", text: size })
            )
        );
    });
    svg.append(s("polyline", { points: gains.map((g, i) => `${x(i)},${y(g.gain)}`).join(" "), fill: "none", stroke: css("--ink"), "stroke-width": 1.6, "pointer-events": "none" }));
    gains.forEach((g, i) => svg.append(s("circle", { cx: x(i), cy: y(g.gain), r: 4.5, fill: css(g.size === shown ? "--accent" : "--ink"), "pointer-events": "none" })));
    return svg;
}

const compared = (speeds, from, to) => {
    const gain = speeds[to] / speeds[from];
    return { times: timesText(gain < 1 ? 1 / gain : gain), word: gain < 1 ? "slower" : "faster" };
};

function drawSpread(host, device, [before, after], names, phrase) {
    const sizes = after.speeds.map((row, i) => ({ size: row.width, runs: [before.speeds[i], row], gain: row.median / before.speeds[i].median }));
    const top = Math.max(...sizes.flatMap(({ runs }) => runs.map((run) => run.maximum / runs[1].median)));
    const best = sizes.reduce((a, b) => (b.gain > a.gain ? b : a));
    const typical = compared([1, best.gain], 0, 1);
    const slowest = compared(best.runs.map((run) => run.minimum), 0, 1);

    const rows = sizes.flatMap(({ size, runs, gain }) =>
        runs.map((run, i) => {
            const at = (v) => (v / runs[1].median / top) * 100;
            const range = `Slowest ${speedText(run.minimum)}, median ${speedText(run.median)}, fastest ${speedText(run.maximum)}`;
            return [
                h("span", { class: "size", text: i ? "" : `${size}x${size}` }),
                h("span", { class: i ? "used" : "", text: names[i] }),
                h("div", { class: "track", title: range }, h("div", { class: "range" + (i ? " best" : ""), style: `left:${at(run.minimum)}%;width:${at(run.maximum - run.minimum)}%` }), h("div", { class: "median" + (i ? " best" : ""), style: `left:${at(run.median)}%` })),
                h("span", { class: "val" }, speedText(run.median) + " ", h("em", { text: i ? timesText(gain) : "" })),
            ];
        })
    );
    host.replaceChildren(
        h("div", { class: "facts" }, h("span", { class: "lead" }, h("b", { text: typical.times }), ` ${typical.word} ${phrase} in the median run, on a ${gridText(best.size)}`), h("span", {}, h("b", { text: slowest.times }), ` ${slowest.word} in the slowest run`)),
        h("div", { class: "bars spread" }, rows),
        h("div", { class: "legend" }, h("span", {}, h("i", { class: "mark" }), "Median run, in generations per second"), h("span", {}, h("i", { style: "background:var(--paper-deep)" }), `Slowest to fastest of ${device.optimizations.settings.runs} runs`), device === current ? null : h("b", { text: otherDevice(device) }))
    );
}

function impact() {
    function draw(host) {
        const { study: key, pick, labels, text } = host.dataset;
        const device = deviceWithStudy(key);
        const study = findStudy(device, key);
        const picked = pick && pick.split("|");
        const variants = study ? study.variants.filter((v) => !picked || picked.includes(v.name)) : [];
        host.hidden = variants.length < 2;
        const fig = host.closest(".fig");
        if ([...fig.children].every((e) => e.matches("h3, .note, .impact"))) fig.hidden = host.hidden;
        if (host.hidden) return void host.replaceChildren();

        const names = variants.map((v, i) => (labels ? labels.split("|")[i] : v.name));
        if ("spread" in host.dataset) return drawSpread(host, device, variants, names, text);
        const used = picked ? variants.length - 1 : variants.findIndex((v) => v.isUsed);
        const from = used === 0 ? variants.length - 1 : 0;
        const phrase = text.replace("{to}", names[used]).replace("{from}", names[from]);
        const sizes = variants[0].speeds.map((row) => row.width);
        const shown = nearest(sizes, side);
        const speedsAt = (size) => variants.map((v) => v.speeds[sizes.indexOf(size)].maximum);
        const speeds = speedsAt(shown);
        const lead = compared(speeds, from, used);
        const facts = h("div", { class: "facts" }, h("span", { class: "lead" }, h("b", { text: lead.times }), ` ${lead.word} ${phrase}, on a ${gridText(shown)}`));

        const picker = h("select", { autocomplete: "off", "aria-label": "Grid size" });
        dropdown(picker, sizeOptions(sizes), shown, setSide);
        const top = Math.max(...speeds);
        const rows = variants.map((_, i) => [
            h("span", { class: i === used ? "used" : "", text: names[i] }),
            h("div", { class: "track" }, h("div", { class: "fill" + (i === used ? " best" : ""), style: `width:${(speeds[i] / top) * 100}%` })),
            h("span", { class: "val" }, speedText(speeds[i]) + " ", h("em", { text: i === from ? "" : timesText(speeds[i] / speeds[from]) })),
        ]);
        const gains = sizes.map((size) => ({ size, gain: speedsAt(size)[used] / speedsAt(size)[from] }));
        const charts = [
            h("div", {}, h("div", { class: "controls" }, h("label", { class: "group" }, h("span", { text: "Grid size" }), picker)), h("div", { class: "bars" }, rows)),
            h("div", {}, h("h4", { text: "Gain by grid size" }), gainChart(gains, shown)),
        ];
        const legend = h("div", { class: "legend" }, picked ? null : h("span", {}, h("i", { style: "background:var(--accent)" }), "Used by the program"), h("span", { text: "Generations per second" }), device === current ? null : h("b", { text: otherDevice(device) }));
        const hadFocus = host.contains(document.activeElement);
        host.replaceChildren(facts, h("div", { class: "impact-sizes" }, charts), legend);
        if (hadFocus) picker.focus({ preventScroll: true });
    }
    onData(() => $$(".impact[data-study]").forEach(draw));
}

const TUNED = {
    CPU: [
        ["Threads", (o) => o.threadCount],
        ["Generations per pass", (o) => o.generationsPerPass],
        ["Rows per tile", (o) => o.rowsPerTile],
    ],
    GPU: [
        ["Generations per pass", (o) => o.generationsPerPass],
        ["Rows per work-group", (o) => o.itemsPerGroup * o.rowsPerItem],
        ["Rows per work-item", (o) => o.rowsPerItem],
    ],
};

function tuning() {
    const tuningOf = (device) => (device && device.optimizations && device.optimizations.tuning) || [];
    function draw() {
        const device = [current, ...DEVICES].find((d) => tuningOf(d).length);
        $("#tuning").hidden = $("nav.rail a[href='#tuning']").hidden = !device;
        if (!device) return;

        setText("tune-command", `./scripts/run.sh --profile benchmarks/results/${device.id}/profile.txt`);
        for (const [engine, columns] of Object.entries(TUNED)) {
            const fig = $(`#tune-${engine.toLowerCase()}`);
            const host = $(".impact", fig);
            const found = tuningOf(device).find((x) => x.engine === engine);
            fig.hidden = !found;
            if (!found) continue;

            const isChanged = (row, value) => value(row.settings) !== value(found.defaults);
            const speeds = (key) => ({ speeds: found.sizes.map((row) => ({ width: row.width, ...row[key] })) });
            if (found.sizes.some((row) => columns.some(([, value]) => isChanged(row, value)))) drawSpread(host, device, [speeds("default"), speeds("tuned")], ["Default", "Tuned"], "with the tuned settings");
            else host.replaceChildren(h("p", { class: "note" }, "The default settings are the fastest for every grid size. ", h("b", { text: otherDevice(device) || "" })));

            host.append(
                h("table", { class: "settings" },
                    h("thead", {}, h("tr", {}, h("th", { text: "Grid size" }), columns.map(([name]) => h("th", { text: name })))),
                    h("tbody", {}, found.sizes.map((row) => h("tr", {}, h("td", { text: `${row.width}x${row.width}` }), columns.map(([, value]) => h("td", { class: isChanged(row, value) ? "changed" : "", text: value(row.settings) })))))
                ),
                h("div", { class: "legend" }, h("span", {}, h("i", { style: "background:var(--accent-soft)" }), "Different from the default"))
            );
        }
    }
    onData(draw);
}

function steps() {
    function draw() {
        const device = deviceWithStudy("CPU/Steps");
        $("#st-fig").hidden = !device;
        if (!device) return;

        const { variants } = findStudy(device, "CPU/Steps");
        const sizes = variants[0].speeds.map((row) => row.width);
        const size = nearest(sizes, side);
        dropdown($("#st-size"), sizeOptions(sizes), size, setSide);

        const speeds = variants.map((v) => v.speeds[sizes.indexOf(size)].maximum);
        const lo = Math.log(Math.min(...speeds)),
            hi = Math.log(Math.max(...speeds));
        const at = (v) => ((Math.log(v) - lo) / (hi - lo)) * 100;

        $("#st-bars").replaceChildren(
            ...variants.flatMap((v, i) => {
                const start = at(speeds[Math.max(0, i - 1)]),
                    end = at(speeds[i]);
                const left = Math.min(start, end);
                const bar = h("div", { class: "fill", style: `margin-left:min(${left}%, 100% - 2px);width:${Math.abs(end - start)}%` });
                return [
                    h("span", { text: v.name }),
                    h("div", { class: "track" }, bar),
                    h("span", { class: "val" }, h("b", { text: i ? `${timesText(speeds[i] / speeds[i - 1])} ` : "" }), h("em", { text: speedText(speeds[i]) })),
                ];
            })
        );
        setText("st-total", timesText(speeds[speeds.length - 1] / speeds[0]));
        setText("st-note", `Speeds are the fastest of ${device.optimizations.settings.runs} runs, in generations per second.`);
        setText("st-other", otherDevice(device));
    }
    onData(draw);
}

function rail() {
    const links = $$("nav.rail a");
    const secs = links.map((a) => $(a.getAttribute("href")));
    const io = new IntersectionObserver(
        (entries) => {
            for (const e of entries) {
                if (e.isIntersecting) {
                    const link = links.find((a) => a.getAttribute("href") === "#" + e.target.id);
                    links.forEach((a) => a.classList.toggle("current", a === link));
                    link.parentElement.scrollLeft = link.offsetLeft - link.parentElement.offsetLeft;
                }
            }
        },
        { rootMargin: "-40% 0px -55% 0px" }
    );
    secs.forEach((x) => io.observe(x));
}

devicePicker();
intro();
ternary();
hero();
rules();
packing();
counting();
simd();
threads();
passes();
gpu();
pipeline();
results();
impact();
tuning();
steps();
rail();
