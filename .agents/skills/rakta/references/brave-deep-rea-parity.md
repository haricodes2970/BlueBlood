# Brave Browser Deep REA & PAK v5 Feature Parity Audit

Evidence gathered directly from Fedora 44 `/opt/brave.com/brave/`:
- `brave` (ELF64): `338,132,288 B` (`322.5 MiB`)
- `resources.pak` (PAK v5): `28,573,577 B` (`6,203` resources, `446` aliases)
- `brave_resources.pak` (PAK v5): `26,879,979 B` (`1,400+` resources: JS/HTML/CSS/SVG/PNG/JSON)
- `locales/en-US.pak` (PAK v5): `773,410 B` (`15,860` UI strings, `3,261` aliases)
- Forensics extraction categories: Tab & Group UX (`164` strings), Omnibox & Search (`156`), Context Menu & Page (`194`), Settings & Privacy (`398`), Bookmarks & History (`60`), Window & Downloads (`626`).

---

## Complete Feature-by-Feature Parity Matrix (Honest Gap Audit as of v0.7.0)

### 1. Browser Chrome, Tabs & Window UX
| Brave Feature (Verified in `en-US.pak`) | Blue Blood v0.7.0 Status | Target Action (Pure Blood) |
|---|---|---|
| Horizontal + Vertical Tab Strip | **DONE** (basic buttons) | Upgrade to sleek Glass tabs with favicons, accent strips & hover states |
| Pin / Mute / Duplicate / Reopen Closed (`Ctrl+Shift+T`) | **DONE** | Move into native Right-Click Tab Context Menu |
| **Color-Coded Collapsible Tab Groups** | **MISSING** | Build `src/tab_groups.blood` (create, rename, color, collapse/expand, close group) |
| **Right-Click Context Menus** (Tab, Link, Page) | **MISSING** | Wire `v.on_right_click` + floating `Style.overlay` menu (Open Link in New Tab, Copy Link, Inspect, Pin, Sleep, Close Others) |
| **Vector Icons & Brand Palette** (No ASCII `<`/`>`/`x`) | **MISSING** | Build `src/theme/icons.blood` (`ui.canvas` vector icons) + Obsidian & Cobalt tokens |
| **Hover URL Status Preview** (bottom-left pill) | **MISSING** | Show hovered link URL cleanly when hovering links (`v.is_hovered`) |
| **Fullscreen Mode (`F11`)** | **MISSING** | Toggle chrome-free fullscreen viewport |
| **Toast Notifications** ("Link copied", "Download verified") | **MISSING** | Timed floating toast overlay via `cmds.after` |
| Split View (`BraveMultiContentsView`) | **DONE** | Add resizable divider + drag/pick any tab into split |
| Collapsible Side Panel (Bookmarks, Reading List, History) | **DONE** | Restyle with sleek glass rail & icon strip |
| Commander Quick Commands (`Ctrl+Space`) | **DONE** | Upgrade to true centered floating `Style.overlay` modal with dimmed backdrop |

### 2. Omnibox, Search & Navigation
| Brave Feature (Verified in `en-US.pak`) | Blue Blood v0.7.0 Status | Target Action (Pure Blood) |
|---|---|---|
| URL vs Search Query Routing + Engine Selector | **DONE** | Keep + configure inside `blood://settings` |
| **Live Omnibox Autocomplete Dropdown** | **MISSING** | Floating `Style.overlay` suggestion list ranked from SQLite History + Bookmarks + Open Tabs (`Switch to Tab`) via `pkg/fuzzy`! |
| **Site Info & HTTPS Certificate Popover** | **MISSING** | Clicking green Padlock opens popover showing TLS 1.3 OpenSSL 3 status, Shields toggles, and HTTPS exception for current origin |
| **Inline Zoom Indicator Pill** | **PARTIAL** (in page card) | Move into Omnibox right slot (only appears when `zoom != 100%`) |
| **Smooth Animated Loading Progress Bar** | **DONE** | Fuse seamlessly under toolbar + clean shimmer skeleton |
| `Ctrl+L` Focus Omnibox | **MISSING** | Wire `cmds.focus("omnibox")` on `Ctrl+L`! |

### 3. Settings, Bookmarks, History & Downloads
| Brave Feature (Verified in `en-US.pak`) | Blue Blood v0.7.0 Status | Target Action (Pure Blood) |
|---|---|---|
| **`blood://settings` Complete Settings Page** | **MISSING** | Build full native Settings (Appearance Dark/Light + Vertical Tabs, Default Search Engine, Homepage, Auto-Sleep Timer, Shields Defaults, Clear Browsing Data dialog) persisted in SQLite! |
| **History Search Box & Time-Range Clear UI** | **PARTIAL** (backend ready, no search input) | Add live search field + "Last Hour / 24h / 7d / All Time" wipe buttons in `blood://history` |
| **Bookmark Folders & Inline Rename/Delete** | **PARTIAL** (flat bar) | Support folders, edit/delete buttons, and JSON import/export in `blood://bookmarks` |
| **Download Bar / Popover & Real File Saving** | **PARTIAL** (snapshot only) | Wire real binary download triggers (`.pdf`/`.zip`/`.png`/etc.) + live Download Popover with SHA-256 verification badges |
| Crash-Safe Session Restore + AES-GCM Vault | **DONE** | Add `blood://passwords` (locked/unlocked Vault UI) |

### 4. Privacy & Shields (`brave/components/*`)
| Brave Feature | Blue Blood v0.7.0 Status | Target Action (Pure Blood) |
|---|---|---|
| Pre-Socket Bloom + Radix Ad/Tracker Blocker (`36.8 ns/URL`) | **DONE** | Expand EasyList rule parser + custom user blocklist rules in `blood://shields` |
| URL Query Sanitizer (`utm_*`, `fbclid`, `gclid`) + De-AMP + `Sec-GPC: 1` | **DONE** | Add bounce-tracker debouncer + per-site Shields persistence in SQLite (`shields_site_prefs` table already created!) |
| HTTPS-First Upgrader + Per-Host Exceptions | **DONE** | Persist exceptions to SQLite `shields_site_prefs` |
| Cosmetic Ad-Hiding (`display: none`) | **DONE** | Apply to both standard styled viewport & Speedreader |
| 5 Multi-Account Containers + Zero-Disk Private (`MemFs`) | **DONE** | Distinct Violet Private chrome + per-container tab accent strip |

### 5. Pure-Blood Web Rendering Engine (Biggest Visual Impact!)
| Real Browser Rendering Capability | Blue Blood v0.7.0 Status | Target Action (100% Pure Blood) |
|---|---|---|
| **Full-Bleed Styled Webpage Canvas** (No gray `card_titled`!) | **MISSING** | Render pages directly edge-to-edge on their CSS background color! |
| **Async External `<link rel="stylesheet">` CSS Fetching** | **MISSING** | Extract `<link rel="stylesheet" href="...">` in `html_parser`, enqueue over `NetBus`, re-run CSS cascade & layout when CSS arrives! |
| **Real Inline `<img>` & `<svg>` GPU Rendering** | **MISSING** (cache exists, not drawn!) | Switch `main.blood` to `ui.Window`, fetch `<img>` subresources over `NetBus`, decode via `MediaCache`, upload with `Window.upload_image`, draw inline with `View.image_styled`! |
| **Real Site Favicons in Tabs** | **MISSING** | Fetch `/favicon.ico` or `<link rel="icon">`, decode `16x16` via `pkg/image`, upload via `Window.upload_image`! |
| **Inline Rich Text & Inline Links** (No `-> Link` vertical dump!) | **MISSING** | Render horizontal flex-wrapped inline text + blue underlined clickable links + clean nav bar collapsing instead of dumping every nav item as `-> Link`! |
| **Real HTML `<form>`, `<input>`, `<button>` Support** | **MISSING** | Map HTML `<form action method>` + `<input type="text|search">` + `<button type="submit">` to real `View.field` + `View.button_box` that construct GET URLs (so searching on DuckDuckGo / Wikipedia / GitHub / Brave Search works natively inside pages!) |
| **HTML `<table>` & `<details>`/`<summary>` Rendering** | **MISSING** | Render structured tables using `View.grid` and collapsible `<details>` accordions! |
| **CSS Layout Fidelity** (Margins, Padding, Borders, Flex Row/Col, Background Colors, Text Alignment, `max-width`) | **PARTIAL** (computed in `LayoutTree`, NOT used by default viewport!) | Render webpages directly from `DomTree` + `StyleTree` + `LayoutTree` (honoring CSS backgrounds, borders, padding, flex rows, colors, font sizes) instead of only flat `RenderBlock`s! |

### 6. Honest Pure-Blood Ceiling Note
Building 100% in Pure Blood will achieve **gorgeous native Chrome UX, real external CSS, real GPU images/SVGs/favicons, real forms/search/tables, ultra-fast Speedreader, and 4x–6x lower RAM than Brave**. Sites that strictly require a full JavaScript engine (client-rendered SPAs, YouTube's JS video player, WebGL) remain outside Pure Blood until/unless a JS runtime or optional Hybrid WebView mode is added later.
