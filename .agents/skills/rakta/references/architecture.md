# Blue Blood — Linux GUI Browser Architecture

Blue Blood is a native Linux desktop web browser written in **Blood 0.0.27**, designed for **Brave-class functionality** at a fraction of Chromium/Brave's memory footprint.

## 1. Module & Workspace Layout

Organize `/home/hari007/Projects/Personal/BlueBlood` as a Blood workspace (or cleanly separated namespaces) with strict capability boundaries (`caps`):

| Module / Package | Responsibility | Blood Packages | Capability Ceiling (`caps`) |
|---|---|---|---|
| `shell` (`blue_blood.shell`) | Native Linux window, tab bar, omnibox, nav buttons, side panel, keyboard shortcuts, theme tokens | `ui`, `ui.app`, `ui.desktop` | `.Clock` (animations), `ui.WindowHost` |
| `tabs` (`blue_blood.tabs`) | Tab state machine (`Active`, `Background`, `Discarded`), per-tab back/forward stack, pinned/muted/groups | `std`, `cache` | Pure |
| `net` (`blue_blood.net`) | HTTP/1.1, HTTP/2, HTTP/3 (QUIC), TLS, connection pool, decompression, redirect & cookie jar | `http`, `http.tls`, `http.h3`, `quic`, `brotli`, `std.compress`, `std.url`, `pool` | `.Clock`, `.Fs`, `.Net`, `.Process`, `.Random`, `.Scheduler` |
| `shields` (`blue_blood.shields`) | Brave-style ad/tracker blocker, CNAME/UTM param stripping, HTTPS-Everywhere upgrade, fingerprint hardening | `trie`, `sketch`, `regex`, `kv` | `.Fs` (filter lists) |
| `dom` (`blue_blood.dom`) | Streaming HTML5 tokenizer, Arena-allocated DOM tree, CSS selector matching & cascade | `html`, `xml`, `std.mem.Arena` | Pure |
| `layout` (`blue_blood.layout`) | Box model, Block/Inline/Flex/Grid layout, line breaking, text shaping, hit-testing | `text.font`, `std.mem.Arena` | Pure |
| `paint` (`blue_blood.paint`) | Display-list builder, SVG/image decoding, GPU/CPU rasterization, scroll/damage tracking | `svg`, `image`, `gpu`, `shader`, `cache` | Pure |
| `storage` (`blue_blood.storage`) | History, bookmarks, downloads, permissions, session restore, encrypted vault | `bsqlite`, `kv`, `std.json`, `crypto.openssl`, `std.Redacted` | `.Clock`, `.Fs`, `.Stdio` |
| `devtools` (`blue_blood.devtools`) | DOM inspector, network waterfall, memory profiler (`blood://memory`), view-source | `syntax`, `tree_sitter`, `fuzzy` | Pure |

## 2. Core Browser Feature Parity Matrix

### A. Window & Tab Management (`shell`, `tabs`)
- **Tab Bar:** New tab (`Ctrl+T`), close (`Ctrl+W`), reopen closed (`Ctrl+Shift+T`), duplicate, pin, mute audio, drag-reorder, tab groups, search open tabs (`Ctrl+Shift+A` via `fuzzy`).
- **Navigation Chrome:** Back (`Alt+Left`), Forward (`Alt+Right`), Reload/Stop (`Ctrl+R` / `Esc`), Home button (`Alt+Home`), Omnibox (`Ctrl+L` for URL + search suggestions + `blood://` internal pages).
- **Tab Discarding (Anti-Bloat Engine):**
  - `Active`: full DOM + Layout + Paint buffers live in tab `Arena`.
  - `Background`: keeps DOM/scroll; evicts decoded image surfaces after 60s.
  - `Discarded`: frees entire tab `std.mem.Arena` and render cache; retains only `{ url, title, favicon_key, scroll_y, history_stack }` (< 1 MB per tab). Reloads seamlessly on focus.
- **Profiles & Private Windows:** Separate `bsqlite` + `kv` directories per profile; Private/Incognito uses `std.sys.MemFs` (zero disk writes).

### B. Networking & Protocol Stack (`net`)
- HTTP/1.1, HTTP/2, HTTP/3 (QUIC), WebSockets, Server-Sent Events.
- Content decoding: `brotli`, `gzip`, `deflate`, `zstd` (`std.compress`).
- Bounded connection pool (`pool`) and bounded HTTP disk/memory cache (`cache`).
- **Security Note:** Blood's `http.tls` / `tls` is pre-alpha and unaudited. On Linux, prefer `tls.openssl` (OpenSSL 3) for production TLS verification once wired.

### C. Rendering Pipeline (`dom` -> `layout` -> `paint`)
1. **Bytes -> Tokens -> DOM:** Stream response chunks into `html` tokenizer; allocate DOM nodes inside per-tab `std.mem.Arena` using index-based node handles (`u32`) rather than pointer graphs (`Box` trees) to eliminate deep-clone and pointer-chasing overhead.
2. **Style & Layout:** Resolve CSS rules into flat computed-style structs; compute layout boxes (Block, Inline, Flex, Grid) in the same tab `Arena`.
3. **Display List & Paint:** Emit compact display commands (`Rect`, `TextRun`, `ImageBlit`, `SvgPath`, `ClipPush/Pop`) into `ui.View<Msg>` / `ui.canvas` / `gpu`.
4. **Find-in-Page (`Ctrl+F`), Zoom (`Ctrl+`/`-`/`0`), Reader Mode (`md`), Print/PDF (`pdf`).**

### D. Brave-Grade Privacy & Shields (`shields`)
- **Pre-Fetch Filter Gate:** Every subresource request passes through `shields.should_block(url, origin, resource_type)` *before* opening a socket:
  - Fast negative filter via Bloom `sketch` -> exact domain/prefix match via `trie` -> exception/cosmetic rules via `regex`.
- **Tracking Parameter Stripping:** Strip `utm_*`, `fbclid`, `gclid`, `mc_eid`, etc. via `std.url`.
- **HTTPS Upgrade:** Rewrite `http://` to `https://` when Shields HTTPS-Upgrade is enabled (with fallback prompt on failure).
- **Per-Site Shields Panel:** Toggle Ads/Trackers, Scripts, Third-Party Cookies, Fingerprinting per origin stored in `kv`.

### E. Persistence & Internal Pages (`storage`)
- **SQLite (`bsqlite`) Tables:** `history`, `visits`, `bookmarks`, `downloads`, `site_permissions`, `sessions`.
- **Internal URLs:** `blood://newtab`, `blood://history`, `blood://bookmarks`, `blood://downloads`, `blood://settings`, `blood://shields`, `blood://memory` (live per-tab arena + cache telemetry).
