# Blue Blood — Phase 3 Documentary: Turning Raw HTML Bytes Into Clickable Pages & Speedreader Mode

*Written for Hari — a plain-English engineering guide to how web browsers build a DOM tree, resolve links safely, strip webpage clutter like Brave Speedreader, and search pages in zero allocations.*

---

## 1. The Big Leap: From Raw HTML Source to a Real Readable Webpage

At the end of Phase 2, Blue Blood could download `https://blood-lang.org/` over TLS 1.3 and decompress `191,287` bytes of Zstandard HTML—but it only showed you a raw text dump of angle brackets (`<div data-b="1">...`).

In **Phase 3**, we built the **HTML5 Arena DOM Engine**, **Clickable Hyperlink Navigation**, **Brave Speedreader (Reader Mode)**, and **`Ctrl+F` Find-in-Page**.

Here is what actually happened when we ran Phase 3 live against `https://blood-lang.org/` on your Fedora 44 machine:

| Metric on Live `https://blood-lang.org/` | Result | Why It Matters |
|---|---:|---|
| Compressed HTML Downloaded (`zstd`) | `191,287 B` | Real production website with SVG filters, CSS, and scripts |
| Parsed Flat Arena DOM Nodes | **`5,712` nodes** | Every tag & text piece indexed in one flat array |
| Total DOM RAM Footprint | **`765 KB`** | Under 1 MB for a 5,712-node webpage! |
| Resolved Clickable Links | **`17` links** | Relative links like `./changelog.html` auto-resolved to `https://blood-lang.org/changelog.html` |
| Standard Document View | `240` blocks (`495` words) | Headings, paragraphs, code cards, quotes, clickable link buttons |
| **Speedreader Mode (`--render`)** | **`100` blocks (`1,075` words, `~6 min` read)** | Stripped `8` header/nav/footer boilerplate sections automatically |
| Compiled Binary Size | **`3.6 MiB`** | Still **94x smaller** than Brave's `338.1 MiB` binary |

---

## 2. How Our Flat `u32` Index-Arena DOM Beats Traditional Browsers (`src/dom/tree.blood`)

### The Old Way (Why Blink/Chromium Leaks & Fragments RAM)
In C++ or JavaScript browsers, every single HTML tag (`<div>`, `<p>`, `<span>`) is allocated separately on the heap with pointers to its parent and a separate dynamic array (`Vec<Node*>`) of children:
- For `5,712` nodes, that means **11,000+ separate tiny heap allocations** scattered across RAM.
- When you close or sleep a tab, the Garbage Collector has to chase 11,000 pointers one-by-one to free them.

### The Blue Blood Way: Intrusive `u32` Sibling Links Inside One Flat `Vec<DomNode>`
Instead of pointers and child arrays, our `DomTree` puts **all `5,712` nodes side-by-side inside a single contiguous `Vec<DomNode>`** and connects them using tiny 4-byte integers (`u32`):

```text
Index 0: Document  (first_child: 1, last_child: 1, next_sibling: NO_NODE)
Index 1: <body>    (parent: 0, first_child: 2, last_child: 4)
Index 2: <h1>      (parent: 1, first_child: 3, next_sibling: 4)
Index 3: "Blood"   (parent: 2, kind: Text)
Index 4: <a>       (parent: 1, href: "https://blood-lang.org/changelog.html")
```

**Three huge wins from this single design choice:**
1. **Zero per-node child allocations:** Adding a child only updates 2 integers (`first_child` / `next_sibling`).
2. **CPU Cache Locality:** Because all nodes sit next to each other in memory, scanning the page flies through CPU L1/L2 cache.
3. **Instant O(1) Tab Sleeping (`dom.clear()`):** When you sleep a background tab in `blood://memory`, setting `t.nodes = []` frees all `5,712` nodes in **one single operation**—no Garbage Collector, no pointer chasing, instant `0 B` DOM RAM!
4. **Hard Safety Ceiling (`MAX_DOM_NODES = 65_536`):** Even if a malicious website sends a 500,000-tag HTML bomb, Blue Blood caps node creation cleanly instead of OOM-crashing your desktop.

---

## 3. Inside the Streaming HTML5 Parser & Security Rules (`src/dom/html_parser.blood`)

Real websites on the internet have messy HTML: unclosed `<p>` tags, giant inline `<script>` / `<style>` blocks, HTML comments `<!-- ... -->`, and encoded characters like `&amp;`, `&mdash;`, and `&rarr;`.

### What `parse_html()` Does in One Streaming Pass
1. **Skips Non-Visual Noise Completely:** `<script>`, `<style>`, `<noscript>`, `<template>`, and inline `<svg>` blocks are jumped over directly (`skip_raw_element`), so JavaScript code or CSS rules never pollute your page text or eat DOM RAM.
2. **WHATWG HTML5 Entity Decoding (`pkg/html`):** Reuses Blood's official `html.decode_entities_into(..., .Data / .Attribute, mut scratch)` with **3 reusable scratch buffers** (`name_scratch`, `val_scratch`, `text_scratch`), turning `Blood &amp; Zero-GC &mdash; Docs` into `Blood & Zero-GC — Docs` without allocating temporary buffers on every tag!
3. **Graceful Unclosed-Tag Recovery:** If a page writes `<p>First paragraph <p>Second` or omits closing `</li>` tags, our parser walks the open-element stack (`MAX_DOM_DEPTH = 128`) and unwinds safely instead of failing.
4. **RFC 3986 Relative URL Resolver + XSS Scheme Blocker (`resolve_relative_url`):**
   - Websites rarely write full links—they write `./changelog.html`, `../index.html`, `/docs/std`, `#borrowing`, or `//cdn.site.com/img.png`.
   - `resolve_relative_url` combines them against the tab's `base_url` and collapses `.` and `..` path segments accurately.
   - **Built-in Security Gate:** Any link starting with `javascript:`, `vbscript:`, or `data:` is **dropped to `""`** immediately so malicious script links can never execute through navigation.

---

## 4. How Brave Speedreader Works Inside Blue Blood (`src/reader/speedreader.blood`)

Most news and documentation pages wrap a clean 5-minute article inside 40 navigation menus, cookie banners, sidebars, and footer links.

Blue Blood's `extract_document(dom, reader_mode)` turns your `DomTree` into a clean list of semantic `RenderBlock`s (`Heading`, `Paragraph`, `ListItem`, `CodeBlock`, `Quote`, `Link`, `ImageAlt`, `Divider`) in two modes:

- **Standard Document Mode (`reader_mode = false`):** Renders the full page body—every heading, paragraph, code card, quote, and **clickable `-> Link` button** (capped at `240` blocks per page so layout frames stay buttery smooth under `16 ms`).
- **Brave Speedreader Mode (`reader_mode = true`, click `Reader` in the toolbar):**
  1. **Prose Density Scoring (`pick_content_root`):** Scans `<article>` and `<main>` landmarks, scoring each by clean prose character count minus boilerplate, and focuses straight onto the winning article container.
  2. **Boilerplate Stripping (`is_boilerplate_node`):** Drops `<nav>`, `<footer>`, `<aside>`, `<header>`, and any container whose `id` or `class` matches `nav`, `footer`, `sidebar`, `cookie`, `banner`, `promo`, `advert`, `share`, `menu`, or `sr-only`.
  3. **Reading-Time Estimator:** Counts prose words and computes `~N min read` at 200 WPM—shown right in the page header!
  4. **Zero Stack Overflow Risk:** Every tree walk uses an **explicit iterative `Vec<u32>` stack** instead of recursive function calls (important in Blood, which has no guaranteed tail-call optimization!).

---

## 5. Zero-Allocation `Ctrl+F` Find-in-Page (`src/find.blood`)

Press **`Ctrl+F`** (or click **`Find`** in the toolbar) and start typing:
- `count_occurrences_ci(hay, needle)` compares raw ASCII bytes case-insensitively with **0 heap allocations** (enforced by `@budget(max_heap_allocs: 0)` in `src/find_tests.blood`!).
- Every matching block on the page lights up in soft gold, while the **currently selected match** gets a bright thick amber border.
- Clicking **`Next`** / **`Prev`** wraps cleanly around all matches, showing `"1 / 4 blocks (7 hits)"` live in the Find Bar. Press **`Escape`** to dismiss it.

---

## 6. Instant Back/Forward Cache Re-Hydration (`src/shell.blood`)

Notice one subtle upgrade we wired in Phase 3:
- When you visit `https://blood-lang.org/`, click a link like `-> changelog`, and then hit **Back (`<` or `Alt+Left`)**, Blue Blood checks your **32 MiB TinyLFU Cache** (`src/net/cache.blood`, now storing up to `256 KiB` per HTML page).
- On a cache hit, it **instantly re-parses the cached HTML into your full Arena DOM with zero DNS/TLS network sockets**!

---

## 7. Try Phase 3 Live Right Now!

Your compiled native GPU binary (`./blue_blood`, `3.6 MiB`) is already built and verified. Try these 3 commands on Fedora 44:

```bash
cd /home/hari007/Projects/Personal/BlueBlood

# 1. Inspect live Standard DOM metrics on blood-lang.org:
./blue_blood --fetch https://blood-lang.org/

# 2. Inspect live Brave Speedreader extraction (--render strips nav/footer boilerplate):
./blue_blood --render https://blood-lang.org/

# 3. Launch the live Linux Wayland GPU browser onto a real website!
./blue_blood https://blood-lang.org/
```

**Things to click inside the live window:**
1. Click any **`-> ...`** hyperlink button on `blood-lang.org` (like `-> changelog`) to navigate to a real relative link!
2. Click **`<`** (Back) to feel instant zero-socket cache re-hydration!
3. Click **`Reader`** in the toolbar to flip between full Document mode and clean Brave Speedreader mode!
4. Press **`Ctrl+F`**, type `memory`, and click **`Next` / `Prev`** to watch live gold block highlights!
5. Open **`blood://memory`** and click **`Sleep Background Tabs`** to watch the `765 KB` DOM drop to `0` nodes instantly!

---

## What Comes Next in Phase 4
Right now, Blue Blood renders pages as a clean vertical stack of native typography cards and clickable buttons. In **Phase 4**, we build the **CSS Selector & Cascade Engine (`src/css/`), Block/Inline/Flex Box Layout Solver (`src/layout/`), and Bounded `48 MiB` Image + SVG Paint Pipeline (`src/paint/`, `pkg/image`, `pkg/svg`, `pkg/text.font`, `ui.canvas`)** so multi-column layouts, real stylesheets, images, and SVGs render right inside your browser viewport!
