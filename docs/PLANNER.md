# Blue Blood — Phased Execution Planner

Maintainer: **Rakta** (`/rakta`) | Verification Gate per Milestone: `blood check && blood test && blood lint && blood build`

---

## Phase Overview

| Phase | Name | Core Deliverable | Target RAM Ceiling | Status |
|---|---|---|---|---|
| **Phase 0** | Toolchain, REA Forensics & Blueprint | Blood 0.0.27 + Clang/lld, Rakta skill, REA Brave audit, Blueprint | 81 KB binary | **DONE** |
| **Phase 1** | Core State, Tabs, Omnibox & Native Linux Window | Multi-tab Linux GUI (`ui.app.run`), horizontal/vertical tabs, navigation bar, `blood://` router | `<= 25 MB` idle | **NEXT** |
| **Phase 2** | Async Networking, Compression & Shields v1 | `http`/`http.tls`, Brotli/gzip/zstd, `Sec-GPC: 1`, URL sanitizer (`query_filter`), HTTPS upgrade, Bloom+Trie adblock | `<= 40 MB` | Pending |
| **Phase 3** | Streaming HTML5 Arena DOM & Reader Mode | `html` tokenizer -> `u32` index DOM, Speedreader clean view, clickable links, Find-in-Page (`Ctrl+F`) | `<= 60 MB` | Pending |
| **Phase 4** | CSS Cascade, Box/Flex Layout & Paint Engine | Selector matching, computed styles, Block/Inline/Flex layout, `text.font`, `image`, `svg`, `ui.canvas` | `<= 90 MB` active tab | Pending |
| **Phase 5** | Anti-Bloat Tab Discarder, Containers & Split View | Auto-sleep (`< 1 MB` discarded tab), `blood://memory` live telemetry, Containers, Private `MemFs`, Split View, Side Panel | `< 1 MB` / slept tab | Pending |
| **Phase 6** | SQLite Persistence, Bookmarks, History & Downloads | `bsqlite` history FTS, bookmark bar/folders, download manager + SHA-256, session crash recovery, Shields per-site DB | Bounded caches | Pending |
| **Phase 7** | Commander Palette, DevTools & PGO Release Hardening | `Ctrl+Space` fuzzy commander, DOM/Network inspector, `tls.openssl`, fuzzing (`blood test --fuzz`), `--lto thin --opt 3` | Release Gate | Pending |

---

## Detailed Work Queue by Phase

### Phase 1: Core State, Tabs, Omnibox & Native Linux Window
**Files to create:**
- `src/url_util.blood` — Omnibox input classifier (`blood://` internal route vs full URL vs search query normalization).
- `src/tabs.blood` — `TabId`, `TabStatus` (`Active`, `Background`, `Discarded`), `NavEntry`, `Tab`, `TabManager` (new, close, reopen closed `Ctrl+Shift+T`, switch, pin, mute, back/forward stack, horizontal/vertical strip toggle).
- `src/webui.blood` — Native zero-JS data models for `blood://newtab`, `blood://memory`, `blood://shields`, `blood://about`.
- `src/shell.blood` — `Msg` enum, `BrowserState`, `draw(state, mut v: ui.View<Msg>)` (TabStrip, Toolbar with Back/Forward/Reload/Home/Shields badge, Omnibox `v.field`, Bookmark Bar toggle, Status/Memory footer), `on(mut state, move msg, mut cmds)`.
- `main.blood` — Entry wiring `provide { ui.WindowHost } { ui.app.run("Blue Blood", 1280.0, 820.0, ...) }`.
- `tests/tabs_tests.blood` & `tests/url_util_tests.blood` — Headless unit + `ui.Window.headless(.Dark)` frame allocation budget tests.

**Acceptance Gate:**
- [ ] `blood check`, `blood test`, `blood lint`, `blood build` pass with 0 warnings.
- [ ] Native window opens on Fedora 44 Linux; `Ctrl+T`, `Ctrl+W`, `Ctrl+Shift+T`, `Ctrl+L`, Back, Forward, Home, Vertical Tabs toggle, and `blood://newtab` + `blood://memory` work interactively.

---

### Phase 2: Async Networking, Compression & Shields v1 (Pre-Socket Privacy)
**Files to create:**
- `src/shields/sanitizer.blood` — Strip `utm_*`, `fbclid`, `gclid`, `mc_eid`, `msclkid`, De-AMP URL unwinder, bounce-tracker debouncer.
- `src/shields/blocker.blood` — `sketch` Bloom filter + `trie` domain/path matcher + EasyList rule parser + per-tab blocked request counter.
- `src/shields/https_upgrade.blood` — HTTP-to-HTTPS upgrade policy with per-origin exception set.
- `src/net/client.blood` — Async fetch worker (`std.tasks.PoolTasks` + `Channel<NetEvent>`), `http`/`http.tls` client, `Sec-GPC: 1` header injection, `brotli` + `std.compress` (gzip/deflate/zstd) decoding, `body_sniffer` MIME detection, bounded `cache` (`<= 32 MB`).
- `tests/shields_tests.blood` & `tests/net_tests.blood` — Offline deterministic tests (`std.sim.NetEnv` / mock transport) + zero-allocation hot-path `@budget` checks on `should_block`.

**Acceptance Gate:**
- [ ] Entering real `http://` or `https://` URLs fetches non-blocking without freezing UI thread.
- [ ] Known ad/tracker domains blocked in `< 50 us` before socket connect; Shields badge increments live in toolbar.

---

### Phase 3: Streaming HTML5 Arena DOM & Speedreader Mode
**Files to create:**
- `src/dom/tree.blood` — Flat `NodeId(u32)` index arena (`Vec<DomNode>`, `AttrSlice`, tag interning), `provide { std.mem.Arena }` parse pass.
- `src/dom/html_parser.blood` — HTML5 tokenizer/tree builder over `pkg/html` entity decoding, `<title>`, `<a href>`, headings, paragraphs, lists, code blocks, `<meta>`, `<link>`.
- `src/reader/speedreader.blood` — Brave Speedreader equivalent: readability scoring, boilerplate stripping, clean reader view.
- `src/find.blood` — Find-in-page (`Ctrl+F`) substring/case-insensitive match highlighter with next/prev jump.
- `tests/dom_tests.blood` & `tests/speedreader_tests.blood`.

**Acceptance Gate:**
- [ ] Real web articles parse into `DomTree`, render clean structured typography with clickable links, `<title>` updates tab header, `Ctrl+F` highlights matches, and Reader Mode button toggles clean article view.

---

### Phase 4: CSS Cascade, Box/Flex Layout & Paint Engine
**Files to create:**
- `src/css/parser.blood` & `src/css/cascade.blood` — CSS tokenizer, selector matching (`tag`, `.class`, `#id`, combinators), specificity sort, `ComputedStyle` (`color`, `background`, `margin`, `padding`, `border`, `display: block|inline|flex|none`, `font-size`, `font-weight`, `width`/`height`), cosmetic filter hiding (`shields`).
- `src/layout/box_tree.blood` — Block, Inline line-wrapping (`text.font` metrics), and Flexbox layout solver producing `Vec<LayoutBox>` + hit-test spatial index.
- `src/paint/display_list.blood` & `src/paint/media_cache.blood` — Display commands (`FillRect`, `Border`, `TextRun`, `ImageQuad`, `SvgItem`), bounded `48 MB` `pkg/image` + `pkg/svg` cache, `ui.canvas` raster bridge, smooth scrolling & zoom (`Ctrl+`/`-`/`0`).
- `tests/css_layout_tests.blood`.

**Acceptance Gate:**
- [ ] Multi-column/flex web pages, inline images, and SVGs lay out accurately with hit-tested link/button clicking and viewport culling.

---

### Phase 5: Anti-Bloat Tab Discarder, Containers, Split View & Side Panel
**Files to create:**
- `src/tabs/discarder.blood` — Idle timer (`std.sys.Clock`), auto-sleep background tabs (`Active` -> `Background` -> `Discarded`), `heap_bytes()` delta tracker.
- `src/containers.blood` — Color-coded Multi-Account Containers (Personal, Work, Banking, Shopping) + Private/OTR (`std.sys.MemFs`) cookie/cache isolation.
- `src/shell/split_view.blood` & `src/shell/side_panel.blood` — Side-by-side dual-tab Split View (`BraveMultiContentsView` parity) and collapsible Side Panel (Bookmarks, Reading List, History, Shields).
- `tests/discarder_memory_tests.blood`.

**Acceptance Gate:**
- [ ] Opening 20 tabs and triggering auto-discard drops background tab DOM/image memory to `< 1 MB/tab` verified in `blood://memory` and automated tests.

---

### Phase 6: SQLite Persistence, History, Bookmarks, Downloads & Session Restore
**Files to create:**
- `src/storage/db.blood` — `bsqlite` schema migrations, WAL mode, prepared statement helpers.
- `src/storage/history.blood` — Visit logging, omnibox autocomplete ranking, `blood://history` search & time-range wipe.
- `src/storage/bookmarks.blood` — Quick-star button, folders, Bookmark Bar, HTML/JSON import/export.
- `src/storage/downloads.blood` — Streaming file writer, pause/resume, SHA-256 verification, `ui.desktop` open-folder integration.
- `src/storage/session.blood` & `src/storage/vault.blood` — Crash-safe tab/window session restore + `crypto.openssl` / `std.Redacted` secret store.
- `tests/storage_tests.blood` (using `std.test.TempDir` and `std.sys.MemFs`).

**Acceptance Gate:**
- [ ] Restarting Blue Blood restores previous tabs/groups/scroll positions; Private windows leave zero bytes on disk.

---

### Phase 7: Commander Palette, DevTools & Release Hardening
**Files to create:**
- `src/commander.blood` — `Ctrl+Space` Brave Commander fuzzy action launcher (`pkg/fuzzy`).
- `src/devtools/inspector.blood` — DOM tree & computed CSS inspector, Network waterfall + blocked-by-Shields log, View Source (`Ctrl+U` with `pkg/syntax`).
- `src/net/tls_openssl.blood` — Production Linux OpenSSL 3 verification layer (`tls.openssl`).
- `bench/browser_bench.blood` — `blood bench` & `blood profile` suite + fuzz targets (`blood test --fuzz`) for URL, HTML, CSS, and EasyList parsers.

**Acceptance Gate:**
- [ ] Zero fuzz crashes, `blood profile --compare` green, LTO release build (`blood build --lto thin --opt 3`) verified under 30 MB idle RSS on Fedora 44.
