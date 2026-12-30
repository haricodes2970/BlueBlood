# Pure-Blood Web Rendering Engine Spec (v2.0)

How to replace v0.7's flat vertical `-> Link` text-dump with a genuine **styled, image-capable, interactive 100% Pure-Blood webpage renderer** on Fedora 44 Linux `wgpu`.

---

## 1. Architectural Shift #1: Unlock GPU Textures via `ui.Window`
In v0.7, `main.blood` calls `ui.app.run(...)`, which encapsulates `ui.Window` so app code cannot call `Window.upload_image(...)`.
- **Upgrade:** Replace `ui.app.run` with a clean `ui.Window.open(...)` + `ui.Scene` loop in `src/app_host.blood` (using the exact `ui.Window` APIs from `pkg/ui/window/shell.blood`).
- **Result:** Maintain a bounded `GpuTextureLedger` (`url -> ui.ImageId`, max 64 live GPU textures, LRU eviction calling `win.release_image(id)`!). Whenever `MediaCache` decodes a PNG, JPEG, WebP, GIF, ICO, or rasterized SVG, the host uploads it once to Vulkan/wgpu and passes `ui.ImageId` straight into `draw()`!

---

## 2. Architectural Shift #2: Async Subresource Pipeline (`NetBus`)
Right now, `NetBus` only fetches the top-level HTML document (`FetchJob { tab_id, url }`).
- **Upgrade:** Add `ResourceKind { Document, Stylesheet, Image, Favicon }` to `FetchJob` / `FetchOutcome`:
  1. `html_parser.blood` extracts:
     - `<link rel="stylesheet" href="...">` (capped at 6 stylesheets/page, resolved via RFC 3986)
     - `<link rel="icon" href="...">` (or fallback `/favicon.ico`)
     - `<img src="...">` (capped at 24 visible images/page, pre-checked against **Shields Blocker** before socket!)
  2. When HTML arrives, `shell.blood` immediately renders the initial DOM (zero wait!) AND enqueues subresource jobs onto the background `PoolTasks` worker pool.
  3. As each `.Stylesheet` arrives: append to `tab.dom.style_sheets`, re-run `css.parser` -> `css.cascade` -> `layout.box_tree` -> page smoothly upgrades to full CSS styling!
  4. As each `.Image` / `.Favicon` arrives: decode into `48 MiB MediaCache` (auto-downscaled `<= 1024px`) -> `GpuTextureLedger` uploads `ui.ImageId` -> image appears live inline in the webpage!

---

## 3. Architectural Shift #3: Render Directly From Styled `DomTree` + `StyleTree` (Not Flat `RenderBlock`s!)
Why GitHub looked terrible in v0.7:
- Every `<nav>` menu item (`Skip to content`, `Products`, `Copilot`, `Actions`, `Codespaces`...) was dumped as a giant vertical list of `-> Link` buttons at the top of the page inside a gray widget card.

**Pure-Blood Styled Renderer (`src/render/page_view.blood`):**
1. **Full-Bleed Page Surface:** Viewport fills `100%` width with the page's computed `<body>` background color (falling back to dark/light comfortable reading surface). No gray `card_titled` box around websites!
2. **Smart Header / Nav Rendering:** `<header>` and `<nav>` elements render horizontally (`v.row` with compact links) instead of eating 2 screens vertically, and hidden accessibility skip-links (`sr-only`, `visually-hidden`, `skip-to-content`) are respected via CSS!
3. **True Recursive/Iterative Styled Container Mapping (Bounded Depth <= 24):**
   - `display: none` (including Shields cosmetic ads!) -> skipped completely.
   - `display: flex` + `flex-direction: row` -> `v.row` with computed `gap`, `pad`, `bg`, `border`, `radius`!
   - `display: block` / `flex-direction: column` -> `v.col` with computed `bg`, `border`, `radius`, `pad`, `max_w`!
   - `<table>` / `<tr>` / `<th>` / `<td>` -> structured `v.grid` / aligned rows with subtle cell borders!
   - `<img>` -> `v.image_styled(key, fitted_size, gpu_img_id, rounded_style)` when texture loaded (with crisp alt-caption skeleton while loading)!
   - `<a href>` -> clean blue underlined text-styled link (not a bulky gray button with `-> ` prefix!) with hover underline/color + right-click context menu ("Open in New Tab", "Copy Link")!
   - `<form>` + `<input>` + `<button type="submit">` -> **live interactive `View.field` + cobalt submit button** that builds RFC-encoded query strings (`action?name=value`) and navigates! (Makes Google, DuckDuckGo, Brave Search, Wikipedia, and GitHub search forms actually work in 100% Pure Blood!)
   - `<details>` / `<summary>` -> interactive expand/collapse toggle!
4. **Expanded CSS Parser (`src/css/parser.blood`):**
   - Add support for `max-width`, `min-width`, `text-align` (`left|center|right`), `line-height`, `margin`/`padding` 2-value & 4-value shorthands (`padding: 12px 24px`), `justify-content`, `align-items`, `flex-wrap`, `opacity`, `visibility: hidden`, `rgb()`/`rgba()`, CSS custom properties (`var(--name)` basic resolution!), and `em`/`rem`/`%`/`vh`/`vw` lengths!
5. **Speedreader Mode Preserved:** Clicking the Reader icon in the omnibox cleanly switches between **Full Styled Webpage Mode** and distraction-free **Centered Editorial Speedreader Mode** (`max_w: 740pt`).
