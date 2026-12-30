# BlueBlood Browser (`v1.0.0`)

An open-source, ultra-low-memory **Linux GPU web browser** built in **100% Pure Blood (`0.0.27`)** — zero garbage collection, zero Chromium/V8 WebUI bloat, native Vulkan/wgpu Warm Blue Liquid Glass UI, custom **BBB** vector shield crest, and real system OpenSSL 3 TLS & AES-256-GCM cryptography.

## Highlights

- **Warm Blue Design System & BBB Brand Crest:** Custom Dark ("Sapphire & Twilight") and Light ("Warm Porcelain") palettes, faceted Warm Sapphire **BBB** (`ᵇ B ᵇ`) GPU vector logo, 21 geometric `ui.canvas` icons, Liquid Glass tabs, and GPU spring animations (`v.spring` / `motion.SETTLE`).
- **4x–5x Lower RAM & 28x Smaller Binary than Brave:** `12 MiB` `--lto thin --opt 3` native ELF binary and `~179 MiB` live Wayland GPU `VmRSS` (including Mesa/Vulkan), with automatic background tab sleeping to `< 1 KB/tab`.
- **Direct Styled Pure-Blood Webpage Engine:** Streaming HTML5 Arena DOM, external `<link rel="stylesheet">` & `<img>` / `<link rel="icon">` parallel `NetBus` workers, bounded-LRU 64-slot Vulkan/wgpu `GpuTextureLedger`, CSS `rgb()`/`rgba()`/`:root` `var(--*)`/`sr-only` cascade, horizontal `<header>`/`<nav>`, `<table>` grids, interactive `<details>`, live percent-encoded HTML `<form>` submission, and one-click Speedreader mode.
- **Privacy & Security First:** Pre-socket `4 KB` Bloom + Radix Trie Shields (`37.2 ns/URL`, 0 heap allocs), URL tracker sanitizer & De-AMP, HTTPS-First upgrader with persisted per-site exceptions, custom EasyList rules, 5 Multi-Account Containers + zero-disk `std.sys.MemFs()` Private mode, and OpenSSL 3.5.9 TLS 1.3 + PBKDF2/AES-256-GCM `std.Redacted<str>` Password Vault (`blood://passwords`).
- **Complete Daily Browser UX:** Color-coded collapsible Tab Groups, Split View, spring-animated Side Panel & DevTools Inspector (`Ctrl+Shift+I` / `Ctrl+U`), `Ctrl+Space` fuzzy Commander Palette, live Omnibox autocomplete, right-click Tab & Link Context Menus, SQLite WAL `blood://settings`, History search + time-range clear, Bookmark folders, and SHA-256 verified binary downloads + floating Downloads Popover.

## Quick Start (Linux x86_64)

```bash
# Install Blood 0.0.27 toolchain (https://blood-lang.org)
git clone https://github.com/haricodes2970/BlueBlood.git
cd BlueBlood

# Build optimized LTO release binary
blood build --release --lto thin --opt 3

# Launch native Wayland/X11 GPU browser
./blue_blood
# Or open directly to a URL / internal page:
./blue_blood https://blood-lang.org/
./blue_blood blood://settings
```

## Verification & Benchmarks

```bash
blood check && blood test && blood lint
blood bench
./blue_blood --version
./blue_blood --smoke
./blue_blood --profile-check
```

## Documentation

Read the complete phase-by-phase documentaries in [`docs/`](docs/):
- [`docs/BLUEPRINT.md`](docs/BLUEPRINT.md) & [`docs/PLANNER.md`](docs/PLANNER.md)
- [`docs/phase1.md`](docs/phase1.md) through [`docs/phase12.md`](docs/phase12.md)
