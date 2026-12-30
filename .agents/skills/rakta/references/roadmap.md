# Blue Blood — Phased Implementation Roadmap

Every phase must pass `blood check`, `blood test`, `blood lint`, and `blood build` before moving to the next phase, and be logged in `.AgentBridge/state.md` + `/home/hari007/Documents/Obsidian Vault/BlueBlood/`.

## Phase 1: Native Linux Browser Shell & HTTP Fetch (MVP Window)
- **Goal:** Launch a real Linux GUI window (`ui.app.run`) with tab bar, Back/Forward/Reload/Home buttons, omnibox URL input, and live HTTP/HTTPS page fetch + readable text/HTML preview.
- **Packages:** `ui`, `ui.app`, `http`, `http.tls`, `html`, `std.url`, `brotli`.
- **Acceptance Criteria:**
  - `blood run` opens Linux window, accepts URL in omnibox, fetches `http://` / `https://`, displays status/title/content.
  - Tab create/switch/close works cleanly.
  - Unit tests cover URL normalization, nav history stack (back/forward), and tab state transitions.

## Phase 2: Arena DOM, CSS Layout Engine & Tab Discarding
- **Goal:** Parse HTML into index-based Arena DOM, apply basic CSS cascade (colors, fonts, margins, padding, block/flex layout), render clickable links, and implement background tab discarding.
- **Packages:** `html`, `text.font`, `svg`, `image`, `cache`.
- **Acceptance Criteria:**
  - Clickable links navigate and push to tab history.
  - Background tabs can be discarded (`Active` -> `Discarded`), dropping DOM/layout memory to < 1 MB and restoring on click.
  - Memory benchmark test verifies `heap_bytes()` drops back to baseline after tab discard.

## Phase 3: Brave-Grade Shields (Ad/Tracker Blocker & Privacy)
- **Goal:** Block ads/trackers before network fetch, strip tracking query params, upgrade HTTP->HTTPS, and expose per-site Shields toggle in toolbar.
- **Packages:** `trie`, `sketch`, `regex`, `kv`.
- **Acceptance Criteria:**
  - Filter engine loads EasyList-style domain/URL rules and blocks matching subresources in < 50 µs/check.
  - Query param stripper removes `utm_*`, `fbclid`, `gclid` cleanly.
  - Shields counter in toolbar shows blocked count per tab.

## Phase 4: Persistence (History, Bookmarks, Downloads, Session Restore)
- **Goal:** Persist browsing history, bookmarks bar, downloads, and crash-safe session restore in SQLite.
- **Packages:** `bsqlite`, `ui.desktop`, `std.json`, `crypto.openssl`.
- **Acceptance Criteria:**
  - History search (`blood://history`), bookmark star + bar, file download progress + open-in-folder.
  - Private window mode uses `std.sys.MemFs` with zero disk writes.

## Phase 5: Media, Scripting Strategy & Power Features
- **Goal:** Find-in-page (`Ctrl+F`), zoom, Reader Mode (`md`), View Source (`syntax`), `blood://memory` live RAM profiler, keyboard shortcut map, and sandboxed scripting evaluation.
- **Packages:** `md`, `syntax`, `fuzzy`, `pdf`, `gpu`, `shader`.

## Phase 6: Hardening, PGO & Benchmarks
- **Goal:** `blood bench` + `blood profile` regression suite, `--lto thin --opt 3` release builds, fuzz testing (`blood test --fuzz`) on HTML/CSS/URL/filter parsers.
