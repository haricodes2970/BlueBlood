# Phase 14 — BlueBlood `v0.04.0` (Google Default, Minimal vs Full Modes, Event-Driven Speed Fix & Homepage Customizer)

> **Milestone:** `v0.04.0` — Minimal 2-Palette GUI, Low-RAM Minimal Mode Default, Full Mode Switch, Event-Driven Loop, and Customizable Homepage

---

## 1. What Changed in Phase 14

1. **Google Default Search (`src/url_util.blood`, `src/storage/settings.blood`, `src/shell.blood`):**
   - Set **Google** as the default human search engine (cycles `Google -> DuckDuckGo -> Wikipedia -> Google` in 1 click).
   - Zero Brave Search references anywhere.
2. **Two Modes — Minimal Mode (Default) & Full Mode (`c/blueblood_webkit.c`, `src/engine/webkit_host.blood`):**
   - Added a 1-click **`Minimal` / `Full`** pill right in the top navigation bar (persisted in SQLite `app_settings`):
     - **Minimal Mode (Default):** `180 MB` WebKit memory pressure cap (`45%` conservative / `70%` strict GC), `DOCUMENT_VIEWER` cache model, aggressive `1 min` Auto-Sleep for background tabs.
     - **Full Mode:** `600 MB` WebKit memory pressure cap (`65%` conservative / `85%` strict GC), `WEB_BROWSER` cache model, `5 min` Auto-Sleep.
3. **Eliminated GUI Polling Lag (`c/blueblood_webkit.c`):**
   - Removed the 60 Hz per-iteration `g_timeout_add(16, ...)` timer churn in `bb_wk_pump()`.
   - Replaced with a single persistent 2-second idle heartbeat while `g_main_context_iteration(NULL, TRUE)` wakes natively on Wayland input/frame events in `0 ms` with `0%` idle CPU.
   - Removed the `400 ms` `setInterval` from the YouTube ad-skipper script (kept pure `MutationObserver`).
4. **Strict Two-Palette Minimal Homepage Customizer (`src/engine/internal_html.blood`, `src/engine/webkit_host.blood`):**
   - Strictly **two Warm Blue palettes only**: **Sapphire & Twilight (Dark)** and **Warm Porcelain (Light)**.
   - Added a collapsible **Customize Homepage** panel directly on New Tab to:
     - **Add / remove custom website shortcuts** (`Title|URL`, persisted in SQLite `app_settings`).
     - **Set or reset a custom background image** (`https://...` or `file:///...`, persisted in SQLite `app_settings`).

---

## 2. Verification

- `blood check && blood test && blood lint`: **87/87 tests passing**, **0 lint findings**.
- LTO `-O3` binary rebuilt (`./blue_blood`), live Fedora 44 Wayland smoke verified with **0 stderr warnings**.
- Next up: **Phase 15 (`v0.04.1`)** — Global `blueblood` CLI (`~/.local/bin/blueblood`) with Pure-Blood headless `markdown`, `links`, `search`, and **`yt-transcript`** (zero GTK/WebKit spawned, `~20–30 MB` RAM).
