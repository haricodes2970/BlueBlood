# Blue Blood — Phase 4 Documentary: CSS Cascade, Box & Flexbox Layout, Bounded Media Cache & GPU Canvas Paint

*Written for Hari — a plain-English engineering guide to how web browsers turn CSS stylesheets into computed styles, hide ads cosmetically, solve Block & Flexbox geometry, cap image/SVG RAM at 48 MiB, cull offscreen pixels before the GPU ever sees them, and scale pages with Zoom.*

---

## 1. What We Built in Phase 4 (And Real Live Numbers on Fedora 44)

At the end of Phase 3, Blue Blood could parse any website into a flat `u32` Arena DOM and display clean structured text + clickable links. What it did *not* yet understand was **CSS styling**, **2D box geometry (width, height, margins, padding, borders, Flexbox rows/columns)**, **decoded images/SVGs**, **GPU canvas painting**, or **page zoom (`Ctrl+=` / `Ctrl+-` / `Ctrl+0`)**.

In **Phase 4**, we built the entire **CSS -> Cascade -> Layout -> Media Cache -> DisplayList -> GPU Canvas Paint** pipeline in pure Zero-GC Blood `0.0.27`.

Here is what we measured live on your Fedora 44 laptop at the end of Phase 4:

| Metric on Fedora 44 (Live Verified) | Result | Why It Matters |
|---|---:|---|
| Compiled Native GPU Binary (`./blue_blood`) | **`4.8 MiB`** (`5,000,208 B`) | Includes HTML5, CSS, Flexbox, PNG/JPEG/WebP/GIF/BMP/ICO, SVG, Font & GPU UI — still **70x smaller** than Brave's `338.1 MiB` binary |
| Automated Test Suite (`blood test`) | **`46 / 46` passing** | Covers CSS specificity, cosmetic ad-hiding, Flexbox, zero-alloc hit-testing, 48 MiB cache, viewport culling & headless `1280x820` GPU canvas |
| Static Analysis (`blood lint`) | **`0` findings** | Clean zero-warning Blood codebase |
| Live `https://blood-lang.org/` Layout | **`531` boxes** (`8,411 px` tall) | Computed from `5,712` flat DOM nodes in milliseconds |
| **Live Viewport Culling (`0..720px`)** | **`405` boxes culled -> `52` GPU cmds** | Skips **76%** of the page before a single GPU triangle is emitted! |
| **Live Wayland GPU Window (`VmRSS`)** | **`170.6 MiB`** (`170,688 kB`) | Full Mesa/Vulkan GPU driver + live `blood-lang.org` rendered — **4x–5x smaller** than Brave's 700–800 MB |

> **Honest Engineering Note:** Right now, Blue Blood parses all inline `<style>` blocks and `style="..."` element attributes embedded inside HTML documents. Websites like `https://blood-lang.org/` load their main stylesheet from an external `<link rel="stylesheet" href="...">` URL (so `--fetch https://blood-lang.org/` currently reports `css_rules=0` while still computing `531` default HTML box-model rectangles). External subresource stylesheet fetching will wire naturally on top of our existing non-blocking `NetBus` worker channel!

---

## 2. How CSS Parsing & Specificity Actually Work (`src/css/parser.blood`)

When a website writes CSS, three different rules might all try to color the exact same heading:

```css
h1 { color: #94a3b8; }       /* Tag selector:   specificity = (0, 0, 1) -> score 1 */
.title { color: #38bdf8; }   /* Class selector: specificity = (0, 1, 0) -> score 100 */
#hero { color: #f8fafc; }    /* ID selector:    specificity = (1, 0, 0) -> score 10,000 */
```

How does a browser decide who wins? **W3C Selector Specificity!**
1. Our streaming parser (`src/css/parser.blood`) strips `/* comments */`, safely skips `@media` / `@keyframes` nested blocks without crashing, and splits rules into `CssSelector` + `Vec<CssProp>`.
2. It assigns every selector a numeric weight:
   - **`#id`** = `+10,000`
   - **`.class`** = `+100`
   - **`tag`** (like `h1`, `div`, `p`) = `+1`
   - **`*`** (universal) = `0`
   - **Inline `style="..."`** on an element beats all stylesheet rules (`specificity = 1,000,000`).
3. Instead of reinventing a color parser, we reused Blood's official **`pkg/svg` `svg.parse_color()`**, which automatically supports `#rgb`, `#rrggbb`, `#rrggbbaa`, `rgb(...)`, and all 148 CSS named colors (`crimson`, `steelblue`, `rebeccapurple`, etc.)!

---

## 3. The O(N) Style Cascade & Brave Shields Cosmetic Ad-Hiding (`src/css/cascade.blood`)

Traditional browsers allocate a heap-allocated `ComputedStyle` object per DOM element and attach pointers everywhere. Blue Blood does the exact opposite:
- **`ComputedStyle` is a flat `@derive(Copy)` struct** containing `display`, `flex_dir`, `color`, `bg`, `border_color`, `font_size_px`, `font_bold`, `margin_px`, `padding_px`, `border_px`, `radius_px`, `gap_px`, `width_px`, and `height_px`.
- **`StyleTree.styles`** is a single contiguous `Vec<ComputedStyle>` with **exact 1-to-1 parallel indexing** to `DomTree.nodes` (`styles[node_id]` belongs to `dom.nodes[node_id]`).
- Because `DomTree` stores parents before children, **CSS inheritance (`color`, `font-size`, `font-weight`) runs in a single flat `0..N` forward loop**—zero recursion and zero pointer chasing!

### Built-In Brave Shields Cosmetic Ad-Hiding
Even when a network ad blocker stops ad *scripts*, websites often leave ugly empty boxes (`<div class="ad-banner">`, `<aside id="sponsored-slot">`, `<div class="cookie-banner">`).
When **Shields are UP** on a tab, our cascade engine inspects each element's `id` and `class` tokens for ad/tracker/popup markers (`ad-banner`, `ad-slot`, `sponsored`, `promoted`, `doubleclick`, `outbrain`, `taboola`, `cookie-banner`, `newsletter-popup`, etc.) and forces **`display: none`** before layout even begins—incrementing the tab's live **Shields Blocked** counter automatically!

---

## 4. Solving 2D Box & Flexbox Layout + Zero-Allocation Hit-Testing (`src/layout/box_tree.blood`)

Once every DOM node knows its `ComputedStyle`, `compute_layout(dom, styles, viewport_w, zoom)` turns the styled tree into flat 2D screen coordinates (`x, y, w, h`) stored in `LayoutTree.boxes: Vec<LayoutBox>`:

1. **CSS Box Model:** Every visible box calculates `margin` (outside spacing), `border` (frame thickness), `padding` (inside cushion), and `content_rect` (where text lives), all multiplied cleanly by the active `zoom` factor (clamped safely to `50%..250%`).
2. **Block Layout (`display: block`):** Stacks child boxes vertically (`cursor_y += child_height`), wrapping text line heights automatically based on available width and font size.
3. **Flexbox Layout (`display: flex`):**
   - **`flex-direction: row`:** Splits available container width evenly across visible flex items minus `(n - 1) * gap`, placing them side-by-side horizontally and sizing the container to the tallest item (`max_h`).
   - **`flex-direction: column`:** Stacks flex items vertically with `gap` spacing between each item.
4. **Painter's Algorithm & Zero-Alloc Hit-Testing:**
   - Parents are pushed into `boxes` *before* their children (so backgrounds paint underneath text).
   - When you click at pixel `(px, py)`, `LayoutTree.hit_test(px, py)` scans `boxes` **in reverse order** (topmost painted element first) with **`@budget(max_heap_allocs: 0)`** — literally **zero heap allocations per mouse move or click!**
   - `hit_test_link(dom, px, py)` walks up the hit node's DOM ancestors to find any enclosing `<a href="...">` link.

---

## 5. Why Brave Eats 700 MB on Image-Heavy Pages — And Our 48 MiB `MediaCache` (`src/paint/media_cache.blood`)

One of the biggest hidden RAM hogs in Chromium/Brave is **unbounded decoded image bitmaps**. A single `4000 x 3000` JPEG photo might only be `400 KB` on the wire, but once decoded to raw RGBA pixels (`4000 * 3000 * 4` bytes), it explodes into **`48 MB` of RAM for ONE image!**

Blue Blood prevents this completely in `src/paint/media_cache.blood`:
1. **Hard `48 MiB` Total Ceiling (`MAX_MEDIA_CACHE_BYTES = 50,331,648`):** Backed by Blood's **`pkg/cache` TinyLFU** eviction engine—when the cache approaches `48 MiB`, cold images are evicted automatically so image RAM can **never** spiral out of control.
2. **Automatic `1024 px` Dimension Cap (`pkg/image` `resize`):** Any decoded raster image wider or taller than `1024 px` is automatically downscaled with proportional aspect ratio before entering the cache (capping a single bitmap to `<= 4 MiB` instead of `48 MiB`!).
3. **Native Vector Rasterization (`pkg/svg` `render`):** SVG graphics are rasterized natively into RGBA buffers using Blood's `pkg/svg` engine (no Chromium Skia or librsvg C++ dependencies).
4. **Strict Container Isolation:** Every cache key is prefixed with `Personal |`, `Work |`, or `Private |` so a decoded image in a Work tab can never leak timing or existence to a Private tab.
5. **One-Click Memory Purge:** Wired directly into `blood://memory` (`Purge Media` button) so you can inspect exact media bytes, hits/misses, and wipe all decoded bitmaps in one click.

---

## 6. Viewport Culling, Zero-Alloc `ui.canvas` GPU Painting & Zoom (`src/paint/display_list.blood`)

On an `8,411 px` tall webpage (like `https://blood-lang.org/`), your laptop monitor can only see about `720 px` at a time. Painting the other `7,691 px` offscreen wastes CPU and GPU time.

1. **Viewport Culling (`build_display_list`):** Before sending anything to the GPU, Blue Blood checks every `LayoutBox` against `[viewport_y, viewport_y + viewport_h]`. Anything above or below your visible window is skipped (`culled_count += 1`). On `blood-lang.org`, this instantly dropped **`405` offscreen boxes** and emitted just **`52` paint commands** (`FillRect`, `StrokeRect`, `TextBar`)!
2. **Zero-Allocation GPU Submission (`paint_to_canvas`):**
   - `ui.canvas.Ctx` lives entirely on the stack (~30.5 KB, **0 heap allocations**).
   - Filled CSS backgrounds are emitted as GPU triangles (`ctx.tri_solid`); CSS borders and link/text baselines are emitted as crisp anti-aliased strokes (`ctx.line`), clipped to the canvas rectangle (`ctx.set_clip`).
   - Built-in primitive budgets (`124` tris / `252` strokes) guarantee `ctx.dropped() == 0`.
3. **Interactive Zoom (`Ctrl+=` / `Ctrl+-` / `Ctrl+0`):**
   - Works both via keyboard shortcuts and the `-` / `100%` / `+` buttons right inside the viewport bar.
   - Re-solves `LayoutTree` at the new zoom factor *and* scales every rendered heading/paragraph/code font live!
4. **Instant Tab Sleeping:** Just like Phase 3, sleeping a background tab now frees **all three** heavy trees (`dom.clear()`, `styles.clear()`, `layout.clear()`) in O(1) with zero GC pauses.

---

## 7. Try Phase 4 Live on Your Fedora 44 Desktop!

Your new `4.8 MiB` binary (`./blue_blood`) is already compiled and verified. Try these commands:

```bash
cd /home/hari007/Projects/Personal/BlueBlood

# 1. Inspect Phase 4 live CSS, Layout & Viewport Culling telemetry on blood-lang.org:
./blue_blood --fetch https://blood-lang.org/

# 2. Launch the native Linux Wayland GPU browser onto a live website:
./blue_blood https://blood-lang.org/
```

**Things to try inside the live window:**
1. Click **`CSS Canvas`** in the webpage header bar to toggle the live GPU `ui.canvas` Box/Flex Layout preview (`960x360` with live culled-box count!).
2. Press **`Ctrl+=`** (Zoom In), **`Ctrl+-`** (Zoom Out), and **`Ctrl+0`** (Reset to `100%`), or click the **`-` / `100%` / `+`** buttons!
3. Open **`blood://shortcuts`** to see the updated keyboard cheat sheet.
4. Open **`blood://memory`** to see the new **Media Cache (`48 MiB` cap)** telemetry badge and **`Purge Media`** button alongside HTTP Cache and Tab Sleeping.

---

## What Comes Next in Phase 5
Now that Blue Blood can fetch, block trackers, parse HTML5, compute CSS & Flexbox layout, cache media safely, and paint on the GPU, **Phase 5** focuses on **Brave-class power-user productivity & automatic anti-bloat**:
- **Automatic Idle Tab Discarder** (`std.sys.Clock` idle timer automatically sleeping forgotten background tabs to `< 1 KB` without you having to click a button!)
- **Full Multi-Account Containers** (color-coded `Personal`, `Work`, `Banking`, `Shopping`, and zero-disk `Private (MemFs)` isolation)
- **Side-by-Side Split View** (view two tabs simultaneously inside one window, just like Brave's `BraveMultiContentsView`)
- **Collapsible Side Panel** (quick toggle for Bookmarks, History, Reading List, and Shields)
