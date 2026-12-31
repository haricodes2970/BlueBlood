# Phase 17 — BlueBlood `v0.05` Daily-Driver Polish (Merged CSD Titlebar, Favicons, Audio Mute, `Ctrl+F`, Autocomplete & Downloads)

> **Milestone:** `v0.05` — Closing the daily-driver feel gap toward a polished Linux desktop browser while keeping RAM lean and AI Agent/MCP tools built in.

---

## 1. Five Daily-Driver Upgrades Shipped in `v0.05`

1. **Merged CSD Titlebar (`GtkHeaderBar`):**
   - Eliminated the separate gray GNOME window titlebar. The BBB crest, connected tabs, adjacent `+` button, and native Minimize / Maximize / Close window controls now share one clean Warm Blue top bar.
2. **Alive Tabs — Real Favicons, Audio Mute, Middle-Click Close & Hotkeys:**
   - Enabled WebKit's persistent favicon database (`~/.local/share/blue_blood/webkit/favicons`) so every site renders its real 15x15 favicon inside the tab.
   - Connected `notify::is-playing-audio` to show a speaker icon on playing tabs; clicking it mutes/unmutes that tab immediately.
   - Middle-clicking any tab closes it cleanly; added `Ctrl+Tab`, `Ctrl+Shift+Tab`, and `Ctrl+1..9` tab switching.
3. **Native `Ctrl+F` Find-in-Page (`WebKitFindController`):**
   - Pressing `Ctrl+F` opens a sleek inline Warm Blue search bar with live match count, Next/Prev arrows, native yellow page highlights, and `Esc` to dismiss.
4. **Omnibox Autocomplete Dropdown (`GtkEntryCompletion`):**
   - Typing in the address bar immediately suggests matching sites from your SQLite History, Bookmarks, and core web destinations; clicking or pressing Enter navigates directly.
5. **Live Downloads Manager Popover (`WebKitDownload`):**
   - Clicking any downloadable file automatically saves to `~/Downloads/<filename>` (avoiding overwrite collisions), lights up the toolbar Downloads icon, shows a live progress bar in the popover, and gives a 1-click **Open** button.

---

## 2. Verification

- `blood check && blood test && blood lint`: **94/94 tests passing**, **0 lint findings**.
- LTO `-O3` binary rebuilt (`./blue_blood`), live Fedora 44 Wayland smoke verified with **0 stderr warnings**.
