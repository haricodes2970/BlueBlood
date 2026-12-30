# Blue Blood — Phase 10 Documentary: Styled Pure-Blood Webpage Engine (CSS2/Flex, Live HTML Forms, Tables, Details & Right-Click Link Menus)

*Written for Hari — the milestone where BlueBlood stops showing websites as flat text dumps and starts rendering them directly from the live DOM and CSS style tree, complete with horizontal navigation bars, real tables, interactive accordions, working HTML search forms, and right-click link menus.*

---

## 1. The Big Rendering Shift (Before vs. After)

In earlier phases, even though BlueBlood parsed HTML5 and CSS into a `DomTree` and `StyleTree`, the main viewport still projected pages into a flat vertical list of blocks. That caused three big visual problems on real sites like GitHub:
1. Invisible accessibility skip-links (`sr-only` / `Skip to content`) showed up at the top of every page.
2. Navigation menus (`<header>` / `<nav>`) dumped dozens of links vertically down the screen.
3. Interactive HTML `<form>` search boxes, `<table>` grids, and `<details>` accordions were invisible or flattened.

In **Phase 10 (`v0.10.0`)**, BlueBlood's standard Document view renders **directly from the live DOM + computed CSS StyleTree + live GPU textures** (`src/render/page_view.blood`), while keeping **Speedreader** one click away whenever you want distraction-free article reading!

| Metric on Fedora 44 (Live Verified) | BlueBlood v0.10.0 | Brave Browser (Measured Phase 0) |
|---|---:|---:|
| Release Binary (`--lto thin --opt 3`) | **`12 MiB`** | `338.1 MiB` (**28x larger**) |
| Live Wayland GPU Window (`github.com/haricodes2970/BlueBlood`, `VmRSS`) | **`178.3 MiB`** (`182,564 kB` incl. Mesa/Vulkan) | `700–800+ MiB` (**4x–5x heavier**) |
| Automated Test Suite (`blood test`) | **`77 / 77` passing** (`0` lint findings) | — |
| Live GitHub Subresources Extracted | **`6` external CSS sheets + `8` images + `1,261` DOM nodes** | — |
| Live `blood-lang.org` `sr-only` Noise Stripped | **Boxes trimmed `531` -> `416`** | — |

---

## 2. Expanded CSS Parser & Cascade (`src/css/parser.blood`, `src/css/cascade.blood`)

Modern websites rely on CSS variables, translucent colors, and flex alignment. Phase 10 teaches BlueBlood's native CSS engine to parse and cascade:
- **`rgb(r, g, b)` and `rgba(r, g, b, a)` colors:** Handles both `0..1` decimal alpha and `0..255` integer channels alongside hex and named colors.
- **CSS Custom Properties (`:root { --accent: #5ca8ff; }` & `var(--name, fallback)`):** Extracts up to 128 stylesheet variables and resolves `var(...)` across both stylesheet rules and inline `style=""` attributes.
- **Layout & Box Properties:** `max-width`, `min-width`, `text-align` (`left`/`center`/`right`), `justify-content`, `align-items`, `opacity`, `visibility: hidden`, and 2-value `padding: 12px 24px` shorthands.
- **Accessibility Noise Filtering (`sr-only` / `visually-hidden` / `skip-to-content`):** Automatically respects screen-reader-only CSS classes so hidden skip-menus stop cluttering the top of modern pages (without inflating your Shields ad-block count!).

---

## 3. Interactive HTML5 Arena DOM (`src/dom/tree.blood`, `src/dom/html_parser.blood`)

We extended BlueBlood's flat `u32` Arena DOM with **14 semantic & interactive HTML5 tags**:
- **Forms:** `<form action="...">` (RFC 3986 resolved), `<input type="..." name="..." value="..." placeholder="...">`, `<button>`, `<label>`
- **Tables:** `<table>`, `<thead>`, `<tbody>`, `<tr>`, `<th>`, `<td>`
- **Disclosure & Figures:** `<details>`, `<summary>`, `<figure>`, `<figcaption>`

---

## 4. Direct Styled DOM Webpage Renderer (`src/render/page_view.blood`)

`draw_styled_page(...)` walks the live DOM + computed `StyleTree` (strictly bounded to depth `12` and `180` widgets so even 5,700-node pages stay `< 8ms`/frame):
- **Horizontal `<header>` & `<nav>` Strip:** Gathers navigation links into a clean horizontal Warm Blue bar instead of eating two screens vertically.
- **Styled Flex Rows & Surface Cards:** Honors computed `display: flex; flex-direction: row`, `justify-content`, `align-items`, `gap`, `background`, `border`, `border-radius`, and `padding`.
- **Real `<table>` Grids:** Renders `<th>` headers on a subtle twilight header strip and `<td>` rows in aligned columns with crisp hairlines.
- **Interactive `<details>` / `<summary>` Accordions:** Click any `<summary>` row to toggle (`▸` / `▾`) its body open or closed live (`ToggleDetailsNode`).
- **Live Interactive HTML `<form>` Submission:** Type directly into webpage `<input>` search fields (`FormInputEdited`) and click `<button type="submit">` (`SubmitPageForm`) — BlueBlood collects every named input (including hidden fields like `lang=en`), percent-encodes the query string (`blue+blood+%26+fast`), runs Shields, and navigates natively!
- **Inline GPU `<img>` + Speedreader Toggle:** Displays live uploaded GPU images inline (`View.image_styled`) with clean alt badges while loading, and clicking **Reader** switches instantaneously to distraction-free Speedreader mode.

---

## 5. Native Right-Click Link Context Menu (`src/chrome.blood`, `src/shell.blood`)

Right-clicking any link inside a webpage (`v.on_right_click`) now opens a floating Warm Blue **Link Context Menu** (`Style.overlay: true`) with:
- **Open Link in New Tab** (Personal container)
- **Open in Work Container**
- **Open in Private (MemFs) Tab** (zero-disk isolated tab!)
- **Open in Current Tab**

---

## 6. Phase 10 Granular Commit Ledger

1. `ce996c2` — `feat(css): expand CSS parser and cascade with rgb/rgba, var(--*), max-width, text-align, multi-padding, and sr-only hiding`
2. `89689fe` — `feat(dom): add interactive HTML5 form, input, button, table, and details tags to Arena DOM`
3. `62dd91f` — `feat(render): add direct styled DOM webpage renderer with horizontal nav, tables, details, live HTML forms, and link menus`
4. `38ad405` — `test(phase10): bump to v0.10.0 and add HTML form GET, details, table, flex, and Link context menu tests`
5. *(this commit)* — `docs(phase10): write human-readable Phase 10 Styled Pure-Blood Webpage Engine documentary`

---

## 7. Try BlueBlood v0.10.0 Right Now

```bash
cd /home/hari007/Projects/Personal/BlueBlood
./blue_blood https://github.com/haricodes2970/BlueBlood
```

Try **right-clicking any link** on GitHub to open it in a new **Private** or **Work** container tab, toggle **Reader** in the top bar to compare the new styled DOM view against Speedreader, or test searching right inside a webpage's HTML `<form>`!

*(Next up: **Phase 11** — Complete Browser Persistence & Brave Parity Backends: `blood://settings` persisted in SQLite, `blood://passwords` AES-GCM Vault UI, persisted per-site Shields prefs + custom EasyList rules, History live search + time-range clear, Bookmark folders, color-coded collapsible Tab Groups, and real binary downloads!)*
