# Blue Blood — Phase 6 Documentary: Real SQLite Persistence, SHA-256 Downloads, Crash-Safe Session Restore & Encrypted Secret Vault

*Written for Hari — a plain-English engineering guide to how Blue Blood remembers your bookmarks, history, downloads, and open tabs across restarts using pure-Blood SQLite 3, verifies every download cryptographically with SHA-256, encrypts secrets with AES-256-GCM, and still guarantees zero bytes on disk for Private tabs.*

---

## 1. What Changed in Phase 6 (And Live Fedora 44 Numbers)

At the end of Phase 5, Blue Blood had auto-sleeping tabs, 5 containers, Split View, and a clean minimal chrome—but closing the window wiped your bookmarks, history, and open tabs because everything lived purely in RAM.

In **Phase 6**, we locked **`bsqlite`** (a complete SQLite 3 database engine written in pure Blood!) and **`crypto`** (PBKDF2 + AES-256-GCM + SHA-256) to give Blue Blood **real, crash-safe on-disk persistence** at `~/.local/share/blue_blood/profile.db`:

| Metric on Fedora 44 (Live Verified) | Result | Why It Matters |
|---|---:|---|
| Compiled Native GPU Binary (`./blue_blood`) | **`10.8 MiB`** (`11,281,520 B`) | Now includes a full SQLite 3 engine + AES-GCM/SHA-256 crypto — still **30x smaller** than Brave's `338.1 MiB` (before Phase 7 LTO shrinking!) |
| Automated Test Suite (`blood test`) | **`60 / 60` passing** | Covers WAL migrations, history ranking/wipe, bookmarks CRUD/JSON, SHA-256 verification, restart restore & AES-GCM vault |
| Static Analysis (`blood lint`) | **`0` findings** | Strict zero-warning codebase |
| CLI Self-Check (`--profile-check`) | **`sqlite_schema=v1 \| aes_gcm_vault=ok \| sha256=ok \| private_memfs=ok`** | Verified live inside the compiled binary |
| **Live Wayland GPU Window (`VmRSS`)** | **`170.9 MiB`** (`174,956 kB`) | Full live browser + SQLite profile hydrated — still **4x–5x lighter** than Brave! |

---

## 2. How Pure-Blood SQLite WAL & Linear Types Prevent Corruption (`src/storage/db.blood`)

Traditional browsers link C `libsqlite3` and wrap raw pointers (`sqlite3*`). If a bug forgets to close a database handle on an error path, file locks leak or crash-recovery stalls.

In Blue Blood:
1. **`bsqlite.Database` is a Blood `linear struct`:** The compiler **literally refuses to compile** any function that opens a database and forgets to call `conn.close()` on either the success path or an error path!
2. **WAL Mode (`PRAGMA journal_mode = WAL`):** Write-Ahead Logging lets reads and writes happen cleanly without stalling the UI, and protects your profile database if your laptop loses power.
3. **100% Parameterized SQL (`exec_params` / `query_params`):** Every URL, page title, bookmark, and filename is bound through typed `OwnedVal` parameters—never glued into SQL strings—making SQL injection impossible.
4. **Idempotent Schema Migrations:** Opening `~/.local/share/blue_blood/profile.db` automatically creates missing parent folders and initializes all 7 tables (`schema_meta`, `history_visits`, `bookmarks`, `downloads`, `session_tabs`, `shields_site_prefs`, `vault_entries`) safely.

---

## 3. Persistent History, Omnibox Ranking & Bookmarks (`src/storage/history.blood`, `src/storage/bookmarks.blood`)

- **Visit Frequency & Recency Ranking:** Every time a normal tab (`Personal`, `Work`, `Banking`, `Shopping`) finishes loading a webpage, `record_visit()` increments its `visit_count` and updates `last_visited_ms`. `search_history()` orders results by `visit_count DESC, last_visited_ms DESC`, so your most-visited sites rise to the top automatically.
- **One-Click History Wipe (`blood://history`):** Supports both full wipe (`Wipe All History` button) and time-range wipe (`wipe_history_since(cutoff_ms)`).
- **Persistent Bookmarks & Portable JSON Export (`blood://bookmarks`):** Clicking **`Star`** (or pressing **`Ctrl+D`**) immediately syncs to SQLite. Clicking **`Export Bookmarks JSON`** produces a clean, standard JSON array you can back up or move anywhere.
- **Strict Private-Mode Firewall:** Both `record_visit()` and `save_session()` call `containers.allows_disk_persistence(container)`. If you browse in a **Private (`MemFs`)** tab, **zero rows are ever inserted into SQLite**.

---

## 4. SHA-256 Verified Download Manager (`src/storage/downloads.blood`)

Corrupted or tampered downloads are a classic browser hazard. Blue Blood's Download Manager (`blood://downloads`) computes a real **64-character SHA-256 digest** using `std.crypto.sha256` on every saved file:
- If an expected SHA-256 checksum is supplied and matches -> marked **`VERIFIED_SHA256`**.
- If even a single byte was altered -> immediately flagged **`HASH_MISMATCH`**.
- If the download was triggered inside a **Private (`MemFs`)** tab -> verified in memory without logging the filename or URL to SQLite!

---

## 5. Crash-Safe Session Restore (`src/storage/session.blood`)

When you press **`Ctrl+Q`** (or click **`Checkpoint Session to SQLite`** inside `blood://downloads`), Blue Blood wraps `DELETE FROM session_tabs` + `INSERT INTO session_tabs` inside a single atomic SQLite `BEGIN IMMEDIATE ... COMMIT` transaction.
- It saves every **non-Private** tab's URL, title, container (`Personal`/`Work`/`Banking`/`Shopping`), pinned flag, reader mode, and zoom level.
- Next time you launch `./blue_blood`, `attach_profile_db()` automatically restores all your open tabs exactly where you left off—while **Private tabs vanish with zero trace on disk**.

---

## 6. AES-256-GCM + `std.Redacted` Secret Vault (`src/storage/vault.blood`)

For storing sensitive passwords or API tokens safely:
1. **Key Derivation (`PBKDF2-HMAC-SHA-256`):** Derives a 32-byte AES-256 master key from your master passphrase + salt.
2. **Authenticated Encryption (`AES-256-GCM`):** Encrypts every secret with a 12-byte nonce and binds **`origin|username`** as Associated Authenticated Data (AAD)—so an attacker cannot copy an encrypted password row from one website to another.
3. **Compile-Time Secret Redaction (`std.Redacted<str>`):** Passphrases and decrypted secrets live inside Blood's `std.Redacted<str>` wrapper:
   - Printing, logging, or serializing it to JSON **always outputs `"<REDACTED>"`**—preventing accidental password leaks in logs.
   - Regular `==` is disabled by the compiler; comparisons must use constant-time `.eq_str(...)` to prevent timing attacks!
   - Wrong master keys or modified ciphertexts **fail closed** (`VaultError.Crypto`) and zeroize the output buffer automatically.

---

## 7. Try Phase 5 & Phase 6 Live on Fedora 44!

```bash
cd /home/hari007/Projects/Personal/BlueBlood

# 1. Verify SQLite WAL + AES-256-GCM Vault + SHA-256 + Private MemFs live:
./blue_blood --profile-check

# 2. Launch the cleaner minimal browser window (now persists to ~/.local/share/blue_blood/profile.db!):
./blue_blood
```

**Things to try inside the live window:**
1. Notice the **much cleaner top bar & webpage view** (developer noise removed; click **`Panel`** or press **`Ctrl+Shift+P`** whenever you want Tools, Bookmarks, Reading List, or History!).
2. Click **`Split`** (or **`Ctrl+Shift+S`**) to browse two tabs side-by-side!
3. Visit `blood://downloads`, click **`Save Active Snapshot (SHA-256)`**, then visit `blood://history` and `blood://memory`.
4. Press **`Ctrl+Q`** to quit, then run `./blue_blood` again—your non-Private tabs, bookmarks, history, and downloads come right back!

---

## What Comes Next in Phase 7 (Final Backend Phase -> Then Full GUI/UX Redesign!)
Only **1 backend phase** remains before we polish the GUI/UX into a truly sleek, flagship browser (and add your custom feature list!):
- **Phase 7:** `Ctrl+Space` Fuzzy **Commander Palette** (`pkg/fuzzy`), **DevTools** DOM/Network Inspector + `Ctrl+U` Syntax-Highlighted **View Source** (`pkg/syntax`), Linux **OpenSSL 3** (`tls.openssl` + `crypto.openssl`) production hardening, **Fuzzing & Benchmarks**, and **`--lto thin --opt 3`** release size/RAM optimization!
