# Blue Blood — Project Architecture Blueprint (Brave REA Edition)

Generated: 2026-12-30 | Maintainer: **Rakta** (`/rakta`) | Target: **Linux x86_64 GUI (`Blood 0.0.27`)**

---

## 1. REA Forensic Teardown of Brave Browser (`/opt/brave.com/brave/`)

Reverse-engineering audit executed on Fedora 44 against local Brave installation (`/opt/brave.com/brave/brave` + `libqt6_shim.so` + `brave_resources.pak`) using `rea@6.7.0` (`ev_c294209cf03121174dbaccc3d32a9c6e181edf18887632cfb51cba9f6f7836a1`) and ELF section/symbol extraction.

### 1.1 Why Brave Consumes 700–800 MB RAM
| Artifact / Section | Measured Size | Bloat Root Cause | Blue Blood Counter-Design |
|---|---:|---|---|
| `/opt/brave.com/brave/brave` (ELF64) | **338.1 MB** | Exceeds `rea` 256 MiB single-binary worker cap; `.text` alone is **263.0 MB** (`0xfad7e8a`), `.rela.dyn` **29.7 MB**, `.rodata` **28.4 MB**, `.data.rel.ro` **13.9 MB** | Native Blood binary baseline is **81 KB** (`blue_blood`); target full release binary **< 15 MB** (`--lto thin --opt 3`) |
| `resources.pak` + `brave_resources.pak` | **55.4 MB** | Chromium/Brave renders internal settings, history, shields, and NTP as full React/WebUI JS apps inside V8 | Zero-JS native Blood `pkg/ui` views for all `blood://` internal pages (saves 50–120 MB per internal tab) |
| `gc_info_section` + `v8_context_snapshot.bin` | **0.96 MB static + 150–400 MB/tab runtime** | Blink Oilpan GC + V8 JS isolate heap headroom per process/site | Zero-GC Blood ownership + per-tab `std.mem.Arena` bulk-freed on navigation or tab discard (< 1 MB idle tab) |
| `icudtl.dat` + 55 `_locales` | **10.8 MB+** | Full ICU tables mapped across processes | Blood native UTF-8 `str`/`std.text` + shared `text.font` glyph LRU (<= 16 MB cap) |
| 32 Dynamic Libraries (`NEEDED`) | GTK/X11/NSS/DBus/CUPS/Pango/Cairo | Multi-toolkit shims (`libqt5_shim.so`, `libqt6_shim.so`, Cairo, Pango, X11, NSS) | Direct `pkg/ui` + `pkg/ui.app` native window host + `pkg/gpu` |

### 1.2 Keep vs. Cut Matrix (68 Discovered Brave Subsystems)

**KEEP & RE-ARCHITECT IN BLOOD (34 Essential Browser & Privacy Subsystems):**
- **UI Chrome (`brave/browser/ui/*`):** `tabs` (horizontal + `BraveVerticalTabStrip`, tab groups, pin/mute, tab discard), `views`/`BraveToolbarView`, `BraveLocationBarView`/`omnibox`, `BraveBookmarkBarView`, `commander` (Quick Commands palette), `sidebar` + `side_panel`, `split_view` (`BraveMultiContentsView`), `containers` (multi-account isolated storage tabs), `screenshot`, `window_closing_confirm`, `webui` (rebuilt as native `blood://` views).
- **Shields & Privacy (`brave/components/*`):** `brave_shields`, `cosmetic_filters`, `query_filter`, `url_sanitizer`, `de_amp`, `debounce`, `ephemeral_storage`, `request_otr`, `https_upgrade_exceptions`, `content_settings`, `permissions`, `webcompat`, `brave_user_agent`, `BraveFingerprintingV2`, `BraveGlobalPrivacyControl` (`Sec-GPC: 1`).
- **Core Networking, Reading & Storage:** `body_sniffer`, `traffic_control`, `speedreader` (Reader Mode), History, Bookmarks, Downloads, Session Restore, Password/Secret Vault.

**EXPLICITLY CUT (19 Memory/Telemetry/Crypto Bloat Subsystems):**
- Crypto/Web3/Ad-Network: `brave_wallet` (Ethereum/Cardano/Polkadot), `brave_rewards`, `brave_ads`, `skus`, `brave_referrals`, `ipfs`, `decentralized_dns`.
- Bundled LLM/Feed Bloat: `ai_chat` (Leo), `local_ai`, `history_embeddings`, `brave_news`, `ntp_background_images`, `playlist`.
- Telemetry & Upsells: `p3a` (Constellation/Nitro), `misc_metrics`, `brave_search_conversion`, `web_discovery`, `brave_account`, `brave_origin`.

---

## 2. System Architecture & Layer Boundaries

```
+-----------------------------------------------------------------------------------+
|                        LAYER 1: NATIVE LINUX SHELL (pkg/ui)                       |
|  blue_blood.shell  |  Toolbar, Omnibox, Horizontal/Vertical TabStrip, BookmarkBar |
|  blue_blood.commander | Fuzzy Command Palette (Ctrl+Space) | SplitView & SidePanel|
|  blue_blood.webui  |  Native blood://{newtab,history,bookmarks,downloads,memory}  |
+-----------------------------------------+-----------------------------------------+
                                          | Msg / Cmds (Unidirectional TEA)
+-----------------------------------------+-----------------------------------------+
|                     LAYER 2: TAB, CONTAINER & SESSION ORCHESTRATOR                |
|  blue_blood.tabs       | Active / Background / Discarded lifecycle (<1 MB sleep)  |
|  blue_blood.containers | Isolated Cookie/Cache/Storage partitions + Private MemFs |
+--------------------+--------------------+--------------------+--------------------+
                     |                                         |
                     v                                         v
+----------------------------------------+ +----------------------------------------+
|   LAYER 3: SHIELDS & NETWORK PIPELINE  | |    LAYER 4: ARENA RENDERING ENGINE     |
|  blue_blood.shields                    | |  blue_blood.dom    (Arena u32 nodes)   |
|   - URL Sanitizer & Query Filter       | |  blue_blood.css    (Selector/Cascade)  |
|   - De-AMP & Bounce-Tracker Debounce   | |  blue_blood.layout (Block/Inline/Flex) |
|   - HTTPS-First Upgrade & Sec-GPC: 1   | |  blue_blood.paint  (DisplayList/GPU)   |
|   - Bloom Sketch + Trie Ad/Tracker Gate| |  blue_blood.reader (Speedreader Mode)  |
|  blue_blood.net                        | |  blue_blood.media  (image/svg/font LRU)|
|   - http / http.tls / http.h3 / pool   | +----------------------------------------+
|   - brotli / gzip / zstd + body_sniffer|
+--------------------+-------------------+
                     |
                     v
+-----------------------------------------------------------------------------------+
|                      LAYER 5: PERSISTENCE & VAULT (bsqlite / kv)                  |
|  blue_blood.storage | SQLite WAL: history, bookmarks, downloads, permissions,     |
|                     | sessions, containers + crypto.openssl Redacted vault        |
+-----------------------------------------------------------------------------------+
```

### Dependency Rules
1. `dom`, `css`, `layout`, `paint`, `reader`, and `tabs` are **pure** (`caps: []`) — zero direct filesystem or socket authority; deterministic and testable in VM or native mode.
2. `shields` is pure on hot-path URL evaluation (`should_block`, `sanitize_url`, `check_debounce`) and only touches `.Fs` when loading filter lists.
3. `net` owns `.Net`, `.Clock`, `.Random`, `.Scheduler`, `.Fs` (certs/cache) and communicates results via typed `Result<Response, NetError>` / `std.sync.Channel<NetEvent>`.
4. `storage` owns `bsqlite` / `kv` persistence (or `std.sys.MemFs` in Private/OTR mode).
5. `shell` owns `ui.WindowHost` (`ui.app.run` / `ui.app.Runner`) and coordinates state transitions via unidirectional `Msg` -> `on(mut state, move msg, mut cmds)` -> `draw(state, mut view)`.

---

## 3. Core Data Models & Memory Invariants

### 3.1 Per-Tab Lifecycle & Arena Isolation
- Every tab holds:
  - Always-resident metadata (`< 4 KB`): `TabId`, `ContainerId`, `title: str`, `url: str`, `scroll_y: f64`, `nav_stack: Vec<NavEntry>`, `nav_index: u64`, `pinned: bool`, `muted: bool`, `shields_blocked: u64`.
  - Resident only when `Active` or `Background`: `DocumentState` built inside `provide { std.mem.Arena }` and materialized into compact flat vectors (`Vec<DomNode>`, `Vec<ComputedStyle>`, `Vec<LayoutBox>`, `Vec<DisplayCmd>`).
- **Tab Discard Transition (`Active`/`Background` -> `Discarded`):**
  - Clears `DocumentState` vectors and shrinks capacity to `0` (`Vec.new()`), evicts tab-specific decoded image entries, keeping `TabMeta` intact. Reloads transparently when focused.

### 3.2 Hard Memory Budgets
| Subsystem | Cap | Enforcement |
|---|---:|---|
| Shell + Window (`pkg/ui`) | `<= 25 MB` | Native `ui.app`, hoisted styles, zero JS WebUI |
| Active Tab DOM + Layout + DisplayList | `<= 32 MB` | Flat `u32` index arrays (`@derive(Copy)` POD structs where possible) |
| Discarded Tab | `<= 1 MB` | Metadata + back/forward URL list only |
| HTTP Response Cache | `<= 32 MB` | `pkg/cache` bounded byte budget |
| Decoded Image Surface Cache | `<= 48 MB` | `pkg/cache` keyed by `(url_hash, w, h)` |
| Shared Font Cache | `<= 16 MB` | `pkg/text.font` shared across tabs |
| Shields Filter Engine | `<= 12 MB` | `pkg/sketch` Bloom prefilter + `pkg/trie` |

### 3.3 SQLite Persistence Schema (`blue_blood.storage`)
- `history_urls(id INTEGER PRIMARY KEY, url TEXT UNIQUE, title TEXT, visit_count INT, last_visit_ms INT, typed_count INT)`
- `history_visits(id INTEGER PRIMARY KEY, url_id INT, visited_at_ms INT, transition TEXT)`
- `bookmarks(id INTEGER PRIMARY KEY, parent_id INT, title TEXT, url TEXT, position INT, created_at_ms INT)`
- `downloads(id INTEGER PRIMARY KEY, url TEXT, target_path TEXT, total_bytes INT, received_bytes INT, sha256 TEXT, state TEXT, started_at_ms INT)`
- `site_shields(origin TEXT PRIMARY KEY, shields_up INT, block_ads INT, block_cookies INT, upgrade_https INT, block_scripts INT, fp_strict INT)`
- `sessions(window_id INT, tab_index INT, container_id INT, url TEXT, title TEXT, pinned INT, group_name TEXT, active INT)`

---

## 4. Architectural Decision Records (ADRs)

- **ADR-001 (Unidirectional Native UI over WebUI):** All browser chrome and `blood://` internal pages use Blood's `pkg/ui` (`ui.View<Msg>`), eliminating Brave's 55.4 MB `.pak` JS bundles and WebUI renderer processes.
- **ADR-002 (Flat Index-Arena DOM over Pointer Trees):** DOM and layout trees use `Vec<Node>` indexed by `NodeId(u32)` rather than recursive `Box<Node>` pointers, avoiding Blood's recursive deep-clone cost and enabling cache-friendly traversal + O(1) bulk drop on tab discard.
- **ADR-003 (Pre-Socket Shields Pipeline):** URL sanitization (`query_filter`), De-AMP, HTTPS upgrade, `Sec-GPC: 1`, and `sketch`+`trie` ad/tracker blocking execute *before* DNS/TCP/TLS socket creation, saving both network latency and DOM/image memory.
- **ADR-004 (Containers + Ephemeral Storage Native First):** Multi-account Containers and Private/OTR tabs share the same `ContainerId` abstraction backed by either persistent `bsqlite`/`kv` or in-memory `std.sys.MemFs`.
- **ADR-005 (Linux TLS Strategy):** Use `http` + `http.tls` in early phases with explicit pre-alpha notice, migrating to `tls.openssl` (system OpenSSL 3 on Fedora 44) in hardening phase.
