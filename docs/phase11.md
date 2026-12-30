# Blue Blood — Phase 11 Documentary: Complete Browser Persistence & Brave Parity Backends (Settings, AES-GCM Vault UI, Tab Groups, History Search & Verified Downloads)

*Written for Hari — the persistence & power-user milestone! In Phase 11 (`v0.11.0`), BlueBlood finishes all the everyday browser management systems people expect from Brave: persistent Settings, an interactive AES-256-GCM Password Vault, color-coded collapsible Tab Groups, live History search and time-range clearing, Bookmark folders, custom Shields filter rules, and automatic SHA-256 verified binary downloads.*

---

## 1. Phase 11 Scorecard (Fedora 44 Live Verified)

| Metric on Fedora 44 (Live Verified) | BlueBlood v0.11.0 | Brave Browser (Measured Phase 0) |
|---|---:|---:|
| Release Binary (`--lto thin --opt 3`) | **`12 MiB`** | `338.1 MiB` (**28x larger**) |
| Live Wayland GPU Window (`blood://settings`, `VmRSS`) | **`179.5 MiB`** (`183,796 kB` incl. Mesa/Vulkan) | `700–800+ MiB` (**4x–5x heavier**) |
| Automated Test Suite (`blood test`) | **`80 / 80` passing** (`0` lint findings) | — |
| Persistent Profile Tables (SQLite WAL) | **8 tables** (`schema_meta`, `history_visits`, `bookmarks`, `downloads`, `session_tabs`, `shields_site_prefs`, `vault_entries`, `app_settings`, `custom_shield_rules`) | Chromium SQLite + LevelDB |
| Password Vault Encryption | **Real OpenSSL 3.5.9 PBKDF2 + AES-256-GCM + `std.Redacted<str>`** | OS Keyring + BoringSSL |

---

## 2. SQLite-Backed `blood://settings` & Per-Site Shields Persistence (`src/storage/settings.blood`, `src/webui.blood`)

Previously, changing your theme, vertical tabs, search engine, auto-sleep timer, or per-site HTTPS exceptions reset on restart.
In Phase 11, we added two new SQLite WAL tables (`app_settings` and `custom_shield_rules`) and wired `shields_site_prefs`:
- **`blood://settings`:** Dedicated Warm Blue preferences page letting you toggle **Warm Blue Dark / Light**, **Horizontal / Vertical Tabs**, **Bookmark Bar**, **Default Search Engine** (`Brave Search` / `DuckDuckGo` / `Google`), **Idle Auto-Sleep Timer** (`Off` / `1m` / `5m` / `15m`), **Homepage URL**, **HTTPS-First**, and **Clear Browsing Data** — every change persists immediately to `~/.local/share/blue_blood/profile.db` and hydrates automatically on startup!
- **Custom EasyList Rules in `blood://shields`:** Type any custom rule like `||tracker.example^` or `@@||trusted.example^` right inside `blood://shields` — it compiles live into the `36.8 ns` Bloom + Radix blocker AND saves to SQLite!

---

## 3. Interactive `blood://passwords` AES-256-GCM Vault UI (`src/storage/vault.blood`, `src/webui.blood`, `src/shell.blood`)

BlueBlood's cryptographic vault is now a complete zero-JS native UI powered by **OpenSSL 3.5.9**:
- **Locked by Default:** Shows stored login count without ever decrypting secrets until you enter your master passphrase (`PBKDF2-HMAC-SHA-256` key derivation wrapped in `std.Redacted<str>`).
- **Unlocked State:** Add new `(Origin, Username, Secret)` logins encrypted with unique 96-bit nonces and origin-bound AAD (`origin|username`), click **Reveal** to authenticate and decrypt an entry on demand, click **Delete** to remove it, or click **Lock Vault & Wipe Key** to immediately clear the derived key and revealed text from memory!

---

## 4. Color-Coded Collapsible Tab Groups (`src/tab_groups.blood`, `src/chrome.blood`)

Right-click any tab and click **Add Tab to Group** to organize related tabs under a color-coded Warm Blue pill header (`Sapphire`, `Emerald`, `Amber`, `Violet`, `Coral`):
- **Left-click a group chip** to collapse or expand its member tabs cleanly (active tab stays visible!).
- **Right-click a group chip** to cycle its accent color!
- **Right-click a grouped tab** to remove it from the group anytime.

---

## 5. History Search, Time-Range Clear, Bookmark Folders & Verified Binary Downloads

- **`blood://history`:** Live SQLite search box (filters by title or URL as you type) plus quick time-range wipe pills (**Clear 1h**, **Clear 24h**, **Clear 7d**, **Wipe All**).
- **`blood://bookmarks`:** Folder filter pills (**All**, **Bar**, **Work**, **Reading**), inline **Delete** button per bookmark (synced to SQLite), and portable JSON export.
- **Auto-Triggered SHA-256 Binary Downloads & Floating Downloads Popover:** Opening any `.pdf`, `.zip`, `.tar.gz`, `.xz`, `.deb`, `.rpm`, `.AppImage`, or `application/octet-stream` response automatically saves & SHA-256 verifies the payload (zero disk logging for Private tabs!), pops a Warm Blue toast, and displays inside the toolbar's new floating **Downloads Popover**!

---

## 6. Phase 11 Granular Commit Ledger

1. `e5d48a8` — `feat(storage,shields): persist app settings, per-site Shields prefs, and custom EasyList rules in SQLite WAL`
2. `d8f4f05` — `feat(tabs): add color-coded collapsible Tab Groups to Tab Strip and Right-Click Tab Menu`
3. `44d8182` — `feat(webui,vault): add blood://settings, blood://passwords AES-GCM Vault UI, History search/clear, Bookmark folders, and custom Shields rules`
4. `6cf5b30` — `feat(downloads): auto-trigger SHA-256 verified binary downloads, Downloads Popover, v0.11.0, and Phase 11 tests`
5. *(this commit)* — `docs(phase11): write human-readable Phase 11 Persistence, Vault UI, and Tab Groups documentary`

---

## 7. Try BlueBlood v0.11.0 Right Now

```bash
cd /home/hari007/Projects/Personal/BlueBlood
./blue_blood blood://settings
```

Try toggling your theme or search engine, closing and relaunching `./blue_blood` to watch your settings restore from SQLite, visiting **`blood://passwords`** to test OpenSSL 3 AES-256-GCM encryption, right-clicking a tab to create a collapsible **Tab Group**, and clicking the **Download** arrow icon in the top right for the floating **Downloads Popover**!

*(Next and final milestone: **Phase 12 (`v1.0.0`)** — Spring Motion transitions via `v.spring`, `ui.lint_layout` automated caliper verification, full `blood bench -O3` benchmark suite, adversarial stress/fuzz hardening, LTO v1.0 release binary, and final Pure-Blood v1.0 report!)*
