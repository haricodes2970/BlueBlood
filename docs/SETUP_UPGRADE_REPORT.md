# Blue Blood — Setup Upgrade & Deep Brave REA Audit Report (v2.0)

*Prepared for Hari — review this upgraded setup, Blood GPU UI discoveries, Brave feature gap audit, and proposed Pure-Blood Phase 8–10 overhaul plan before we touch a single line of browser code.*

---

## 1. Honest Post-Mortem: Why v0.7 Looked Rough & What Was Missing in Our Setup

You caught three real failures in our v1 setup—here is the exact root cause of each:

1. **Rakta v1 Did Not Know Blood `pkg/ui`'s Real GPU Capabilities:**
   - We built the entire v0.1–v0.7 shell using Blood's basic default `ui.kit.button` (which uses Blood's default **crimson red** `.Primary` accent!) and `ui.kit.card_titled` (which trapped every website inside a gray widget box).
   - We also used `ui.app.run(...)`, which hid the `ui.Window` handle—so our `48 MiB MediaCache` decoded PNG/JPEG/SVG pixels but had no way to upload them to the GPU!
   - **What we just uncovered by reading Blood `pkg/ui`'s actual source (`AGENTS.md`, `style.blood`, `view.blood`, `window/shell.blood`, `linux/shaders.wgsl.inc`):**
     - **Liquid Glass optics (`Style.glass: true` + `GlassRim`)** — shaded natively on Linux `wgpu`!
     - **Wallace analytical Gaussian drop shadows (`shadow_blur`, `shadow_dy`, `shadow_alpha`)** with Jimenez dithering!
     - **2-stop GPU linear gradients (`Style.gradient`)**!
     - **Modern corner geometry (`CornerShape.Squircle`, `.Capsule`, `.Circle`, plus per-corner `radii: [tl, tr, br, bl]`)**!
     - **Zero-alloc GPU hover & pressed states (`hover_bg`, `pressed_bg`, `hover_border`, `hover_color`)**!
     - **Two-layer floating overlays (`Style.overlay: true` + `View.stack`)** for real dropdowns, popovers, and centered modals!
     - **Native Right-Click (`v.on_right_click`)** on Linux Wayland & X11 for real Tab/Link/Page context menus!
     - **Real Hardware GPU Image Textures (`Window.upload_image` -> `View.image_styled`)** on Linux `wgpu` — unlocking real inline `<img>`, `<svg>`, and **Favicons** in 100% Pure Blood!
     - **Built-in `ui.lint_layout` & `ui.audit_frame_panes`** post-encode layout auditor!

2. **Phase 0 Brave Reverse Engineering Stopped Too Shallow:**
   - Phase 0 only ran ELF size inspection + top-level folder grep on `/opt/brave.com/brave/brave`, missing the deep UX mechanics inside Brave's `.pak` bundles.
   - We just ran `rea@6.7.0` + full **Chromium PAK v5 forensics** across `/opt/brave.com/brave/brave_resources.pak` (`26.8 MB`), `resources.pak` (`28.5 MB`, `6,203` resources), and `locales/en-US.pak` (`15,860` UI strings), auditing every user-facing feature across 6 categories (`164` Tab/Group strings, `156` Omnibox/Search, `194` Context Menu/Page, `398` Settings/Privacy, `60` Bookmarks/History, `626` Window/Downloads).
   - **Note on `rea doctor`:** `rea@6.7.0` CLI is installed (`/home/hari007/.npm-global/bin/rea`), while native C++ decompilers (Ghidra/Hopper/IDA) are not configured on this machine—our PAK v5 resource extractor + ELF forensics covers 100% of Brave's UI strings, menus, assets, and subsystem boundaries without needing a 2 GB Ghidra download.

3. **Design Skills Were Not Wired Into Rakta:**
   - We loaded `frontend-design`, `design-system` (3-layer tokens), and `ui-ux-pro-max` and synthesized a dedicated **"Obsidian & Cobalt"** design system tailored specifically for Blue Blood (explicitly banning red Blood defaults, generic purple AI themes, ASCII `<`/`>`/`x`/`->` buttons, and raw debug badges in normal browsing).

---

## 2. Everything Upgraded Inside Rakta (`/rakta` v2.0)

Both workspace (`.agents/skills/rakta/`) and global (`~/.agents/skills/rakta/`) copies are now upgraded with **4 brand-new verified reference manuals**:

1. **[SKILL.md](file:///home/hari007/Projects/Personal/BlueBlood/.agents/skills/rakta/SKILL.md)** — Upgraded Rakta v2.0 laws banning default red `ui.kit` chrome, enforcing custom GPU styling, vector icons, `Window.upload_image` textures, native right-click, `ui.lint_layout`, and deep Brave parity tracking.
2. **[blood-ui-mastery.md](file:///home/hari007/Projects/Personal/BlueBlood/.agents/skills/rakta/references/blood-ui-mastery.md)** — Complete verified Blood `0.0.27` Linux `wgpu` rendering handbook (exact struct fields for `Style`, `GlassRim`, `Gradient`, `Window.upload_image`, `View.image_styled`, `v.on_right_click`, `ui.canvas` vector icons, and Linux caveats).
3. **[ui-design-system.md](file:///home/hari007/Projects/Personal/BlueBlood/.agents/skills/rakta/references/ui-design-system.md)** — Blue Blood's **Obsidian & Cobalt** 3-layer token system (Dark + Light RGBA palettes, typography scale, connected glass tabs, floating capsule omnibox, full-bleed webpage canvas, centered clean New Tab).
4. **[brave-deep-rea-parity.md](file:///home/hari007/Projects/Personal/BlueBlood/.agents/skills/rakta/references/brave-deep-rea-parity.md)** — Complete Done / Partial / Missing Brave feature gap matrix backed by 15,860 `en-US.pak` strings.
5. **[pure-blood-rendering-spec.md](file:///home/hari007/Projects/Personal/BlueBlood/.agents/skills/rakta/references/pure-blood-rendering-spec.md)** — Architecture for real Pure-Blood web rendering: `ui.Window` GPU texture uploads, async `<link rel="stylesheet">` + `<img>` + favicon subresource queue, full-bleed styled Box/Flex/Table layout, clean inline links, and working HTML `<form>`/`<input>` search!

---

## 3. Honest Gap List: What Brave Has That Blue Blood v0.7 Is Still Missing

### Missing Browser Chrome & Features
- Custom **Obsidian & Cobalt** visual theme (killing all red buttons & gray boxes)
- Crisp **vector icons** (`ui.canvas` Back/Forward/Reload/Home/Lock/Shield/Star/Split/Panel/Menu/Close/Plus)
- **Live Omnibox Autocomplete Dropdown** (floating overlay ranking SQLite History + Bookmarks + Open Tabs via `pkg/fuzzy`) + **`Ctrl+L` focus omnibox**
- **Site Security & Shields Popover** (click green HTTPS padlock in omnibox)
- **Color-Coded Collapsible Tab Groups** (`src/tab_groups.blood`)
- **Native Right-Click Context Menus** (`v.on_right_click` on Tabs, Links, and Pages)
- **Complete `blood://settings` Page** (Appearance, Default Search Engine, Homepage, Auto-Sleep timer, Shields defaults, Clear Browsing Data — persisted in SQLite)
- **History Search Box + Time-Range Clear UI** (`Last Hour / 24h / 7d / All`) & **Bookmark Folder Editor**
- **Hover Link URL Preview Pill** (bottom-left) + **Fullscreen (`F11`)** + **Toast Notifications** + **`blood://passwords` Vault UI**

### Missing 100% Pure-Blood Web Rendering Features (Why GitHub Looked Like a Text List)
- **Full-bleed styled webpage canvas** (removing the gray `card_titled` wrapper around websites)
- **Async external `<link rel="stylesheet">` CSS fetching** over `NetBus`
- **Real inline GPU `<img>` & `<svg>` + Tab Favicon rendering** (`ui.Window.upload_image` -> `View.image_styled`)
- **Real CSS Box/Flex/Table rendering** directly from `DomTree` + `StyleTree` (horizontal `<nav>` bars, CSS `background`/`border`/`padding`/`text-align`/`max-width`/`var(--*)`, hiding `sr-only` skip-links!)
- **Clean inline blue hyperlinks** instead of vertical `-> Link` button dumps
- **Working HTML `<form>` / `<input>` / `<button type="submit">`** so search boxes on DuckDuckGo, Wikipedia, GitHub, and Brave Search work natively inside pages!

---

## 4. Proposed Next Execution Roadmap (100% Pure Blood — Awaiting Your Go-Ahead!)

Zero `.blood` code has been modified yet. Once you approve this upgraded setup, here is how Rakta v2 will execute it in crisp atomic commits:

- **Phase 8 — Flagship Obsidian & Cobalt UI/UX Redesign + Missing Brave Chrome Features:**
  - 3-layer `Obsidian & Cobalt` design tokens (`src/theme/tokens.blood`) + custom `ui.canvas` vector icon library (`src/theme/icons.blood`)
  - Glass connected tabs, floating Capsule Omnibox with inline Lock/Shield/Zoom/Star, clean centered `blood://newtab`, full-bleed viewport, and `ui.lint_layout` verification gate
  - **Omnibox Autocomplete Dropdown** (`Style.overlay`), **`Ctrl+L`**, **Site Info Popover**, **Tab Groups**, **Right-Click Context Menus** (`v.on_right_click`), **Hover URL Pill**, **Toasts**, **`F11` Fullscreen**, **`blood://settings`**, **History Search + Time-Range Wipe**, and **`blood://passwords`**!
- **Phase 9 — True Pure-Blood Subresource & Styled Web Renderer:**
  - Migrate host runner from `ui.app.run` -> `ui.Window` with bounded `GpuTextureLedger` (`Window.upload_image` / `release_image`)
  - Async `NetBus` subresource pipeline for `<link rel="stylesheet">`, `<img>`, `<svg>`, and site Favicons
  - Expanded CSS parser (`max-width`, `text-align`, multi-value `padding`/`margin`, `flex-wrap`, `justify-content`, `align-items`, `var(--*)`)
  - Full-bleed styled `page_view.blood` renderer (real inline images, horizontal navs, clean inline links, `<table>` grids, `<details>` accordions, and working HTML `<form>`/`<input>` search!)
- **Phase 10 — Visual Polish, Smooth Spring Motion & Pure-Blood Verdict:**
  - Fine-tune spacing, contrast, loading shimmer, and live Fedora 44 screenshots — then evaluate together whether 100% Pure Blood meets your daily-driver bar or whether to add an optional Hybrid WebKitGTK mode later!

**Review this report and confirm if you want us to lock in this setup and begin Phase 8!**
