# Phase 13 — BlueBlood `v0.03` Hybrid Architecture (Blood Core + Native WebKitGTK)

> **Milestone:** `v0.03` (Option A — Hybrid Pure-Blood Core + Native Fedora WebKitGTK 4.1)  
> **Previous Milestones:** `v0.01` (Phases 0–7 Pure-Blood Core), `v0.02` (Phases 8–12 Warm Blue UI, BBB Crest, SQLite Vault & Benchmarks)

---

## 1. Why We Upgraded to `v0.03` Hybrid

In `v0.02`, we pushed 100% Pure Blood as far as a zero-JS custom engine can go: fast TLS 1.3 networking, HTML5 Arena DOM parsing, CSS layout, Warm Blue UI, BBB logo, SQLite WAL storage, and an OpenSSL 3 AES-256-GCM Password Vault.

When we tested searching `"youtube"` in `v0.02`, two real-world issues stood out immediately:
1. **Default Search Engine & Identity:** The default search engine was still Brave Search (`search.brave.com`), which threw an `HTTP 429` JavaScript anti-bot challenge and displayed Brave branding. BlueBlood is its own browser, not Brave.
2. **Modern Web Engine Wall:** Sites like YouTube, Gmail, GitHub Actions, Instagram, and ChatGPT require a full JavaScript JIT compiler, live mutable DOM, complete CSS3 Grid/Flex/Animations, and hardware video decoding (H.264 / VP9 / AV1 via GStreamer/VA-API).

To keep **Blood** as our main language while making **every modern website work smoothly at lower RAM than Brave**, we upgraded to **Option A: Hybrid Pure-Blood Core + Native Fedora `WebKitGTK 4.1`**.

---

## 2. How `v0.03` Splits Ownership Between Blood and WebKitGTK

Think of BlueBlood `v0.03` like a modern car: **Blood is the chassis, brain, safety systems, and dashboard; WebKitGTK is the high-speed web rendering engine under the hood.**

| Layer | Owner | What It Does |
| :--- | :--- | :--- |
| **Tabs, Containers & Session Restore** | **Blood (`src/tabs.blood`, `src/engine/webkit_host.blood`)** | Owns tab IDs, active/background/slept states, Ctrl+Shift+T reopen stack, 5 isolated containers (`Personal`, `Work`, `Banking`, `Shopping`, `Private`), and crash-safe SQLite session restore. |
| **Search & URL Privacy** | **Blood (`src/url_util.blood`, `src/shields/`)** | Defaults to **DuckDuckGo** (cycles `DuckDuckGo -> Google -> Wikipedia`; zero Brave Search). Strips tracking query parameters (`utm_*`, `fbclid`, `gclid`), unwinds AMP links, and enforces HTTPS-First. |
| **Shields Ad & Tracker Blocker** | **Blood + WebKit C++ DFA (`src/shields/webkit_rules.blood`)** | Blood compiles its EasyList domain & path rules + cosmetic selectors into WebKit's native `WebKitUserContentFilterStore` JSON format so WebKit drops ads/trackers in C++ before sockets even open. |
| **Auto-Sleep RAM Reclamation** | **Blood + WebKit (`bb_wk_sleep_tab`)** | When background tabs idle or you click **Sleep BG**, Blood tells WebKit to terminate the background `WebKitWebProcess` and destroy the `WebKitWebView` so inactive tabs drop to `< 1 KB` metadata until clicked. |
| **Profile Storage & Vault** | **Blood (`src/storage/`)** | SQLite WAL `profile.db` stores History (never logging Private tabs), Bookmarks, Settings, Downloads, Session Tabs, and the OpenSSL 3 AES-256-GCM Password Vault. |
| **Warm Blue + BBB Chrome** | **C/GTK3 Bridge (`c/blueblood_webkit.c`)** | Renders our exact Warm Blue ("Sapphire & Twilight" Dark and "Warm Porcelain" Light) native Wayland window with the custom **BBB** faceted sapphire shield crest, connected tabs, Capsule Omnibox, Bookmarks Bar, and `blood://` internal pages. |
| **Live Web & 1080p/4K Video** | **Fedora `WebKitGTK 4.1` (`2.54.2`)** | Runs JavaScriptCore JIT, full HTML5/CSS3, WebGL, GStreamer/dav1d/VA-API video for YouTube, per-container `WebKitWebsiteDataManager` (ephemeral zero-disk for Private), and native `Ctrl+Shift+I` Web Inspector. |
| **Pure-Blood Lite Mode** | **Blood (`./blue_blood --lite`)** | Keeps our 100% Pure-Blood `pkg/ui` GPU engine available on demand for ultra-low-memory, zero-JavaScript reading. |

---

## 3. What Was Built in Phase 13

- **Sub-phase 13.1 — Brand & Search Cleanup (`v0.03`):**
  - Removed `BraveSearch` completely; set **DuckDuckGo** as default search with **Google** and **Wikipedia** in the cycle.
  - Bumped `package.blood`, CLI `--version`, and `blood://about` to **`v0.03`**.
- **Sub-phase 13.2 — Native WebKitGTK 4.1 C Bridge + Blood FFI:**
  - Added `c/blueblood_webkit.c` and portable multi-distro header shim `c/include/glibconfig.h`, compiled directly by Blood's `package.blood` `Ffi.linux` block into a single `12 MiB` LTO `-O3` binary.
  - Added `src/engine/webkit_ffi.blood` (`extern service WebKitHost` with zero `std.Unsafe`) and `src/engine/webkit_host.blood` (Blood-driven event loop with 0% idle CPU via Wayland epoll wakeup).
  - Added `src/engine/internal_html.blood` generating Warm Blue + BBB HTML/SVG pages for `blood://newtab`, `blood://memory`, `blood://shields`, `blood://history`, `blood://bookmarks`, `blood://settings`, `blood://shortcuts`, and `blood://about`.
- **Sub-phase 13.3 — Native Shields Compilation, Auto-Sleep & Memory Pressure:**
  - Added `src/shields/webkit_rules.blood` compiling Blood's `ShieldsBlocker` into WebKit's native `WebKitUserContentFilterStore` JSON without regex disjunction errors.
  - Configured `WebKitMemoryPressureSettings` (`300 MB` limit, `50%` conservative / `75%` strict GC thresholds) and `WEBKIT_CACHE_MODEL_DOCUMENT_BROWSER` to keep WebProcess memory disciplined.
- **Sub-phase 13.4 — Verification & Live Fedora 44 Wayland Measurements:**
  - Added `src/phase13_tests.blood` (`85/85` total tests passing, `0` lint findings).
  - Live Fedora 44 Wayland measurements (true unique physical RAM via `/proc/<pid>/smaps_rollup` **PSS**):
    - **`blood://newtab` (Warm Blue + BBB):** `196.0 MiB` total PSS (`blue_blood` core: `90.6 MiB`)
    - **DuckDuckGo Search (`?q=youtube`):** `414.2 MiB` total PSS (`blue_blood` core: `88.8 MiB`)
    - **YouTube Home (`https://www.youtube.com`):** `547.9 MiB` total PSS (`blue_blood` core: `88.2 MiB` — well below Brave's `750–900 MiB` baseline)

---

## 4. How to Run BlueBlood `v0.03`

```bash
cd /home/hari007/Projects/Personal/BlueBlood

# Default: Hybrid Blood Core + Native WebKitGTK (YouTube, DuckDuckGo, Google, Gmail, GitHub)
./blue_blood

# Open straight to YouTube or any website
./blue_blood https://www.youtube.com

# Optional: Launch 100% Pure-Blood zero-JS Lite Mode
./blue_blood --lite
```

---

## 5. Next Up: Phase 14 (`v0.03.1`)

- Native **Split View (`GtkPaned`)** side-by-side dual tabs inside the Hybrid host
- Interactive **`Ctrl+Space` Fuzzy Commander Palette** overlay powered by Blood's `pkg/fuzzy`
- Full interactive **`blood://passwords` (OpenSSL 3 AES-GCM Vault)** and **`blood://downloads` (SHA-256 verifier)** inside Hybrid mode
