# Blue Blood — Memory Budget & Zero-Bloat Engineering Rules

Brave/Chromium routinely consumes **700–800 MB+** for a single media-heavy tab (like YouTube) because of multi-process V8 isolates, GC headroom, duplicated Skia/GPU surfaces, and un-evicted caches. Blue Blood targets **< 30 MB idle** and **< 60–90 MB per active standard tab**, with **< 1 MB per discarded tab**.

## 1. Hard RAM Targets

| Component | Hard Cap | Enforcement Mechanism |
|---|---|---|
| Browser Shell + `ui` Window | <= 25 MB | Single-process native `ui.app`; no Electron/Chromium IPC overhead |
| Active Tab DOM + Layout | <= 32 MB | Per-tab `std.mem.Arena`; freed in bulk on navigation or discard |
| Discarded Background Tab | <= 1 MB | Only `{ url, title, scroll_y, nav_stack }` retained; Arena dropped |
| HTTP Memory Cache | <= 32 MB | Bounded `cache` (TinyLFU/LRU) with strict byte-size accounting |
| Decoded Image Cache | <= 48 MB | Bounded `cache` keyed by `(url_hash, target_w, target_h)`; downscale on decode |
| Font Glyph Cache | <= 16 MB | Shared across all tabs via `text.font` + bounded LRU |
| Shields Filter Engine | <= 12 MB | Compact `sketch` (Bloom) + `trie` (domain/path); zero full-string rule copies |

## 2. Blood-Specific Allocation Rules

1. **Per-Tab Arena Lifetimes:**
   - Wrap parse/style/layout passes in `provide { std.mem.Arena } { .. }`.
   - Never return `view str` or `[T]` slices outliving the arena (`region_escape_return`).
   - Use flat `Vec<Node>` + `u32` indices (index arena) instead of recursive `Box<Node>` enums so cloning/dropping is O(1) bulk-free rather than recursive deep-clone.
2. **Zero-Copy Views First:**
   - Always borrow with `get_view(i)`, `get_view_str(k)`, `keys_view()`, `values_view()`, `view_of()`.
   - Never call `Vec.get` or `Map.get` in hot loops (they clone!).
   - Use `std.text.split_views` (`Vec<view str>`) instead of `.split()` (`Vec<str>`) when tokenizing headers/CSS/HTML.
3. **Buffer Reuse:**
   - Reuse `std.bytes.Bytes` and `Vec<T>` across frames/requests with `.clear()` (preserves capacity).
   - Use `Vec.with_capacity<T>(n)` and `Bytes.with_capacity(n)` when size is known.
   - Use `std.VecDeque` for FIFO queues (never `Vec.remove(0)` in a loop).
4. **No Accidental Clones in UI `draw`:**
   - `ui.app` `draw(s, mut v)` runs every frame/relayout.
   - Hoist `let st = v.style(...)` outside loops.
   - Never allocate `StyleId` caches across frames; let `View` intern per frame.
   - Verify hot `draw` and layout paths with `@budget(max_heap_allocs: 0)` in unit test wrappers after warmup.
5. **Profiling & Regression Gates:**
   - Use `blood profile --save <tag>` and `blood profile --compare <tag>` (exits 2 if instructions, heap allocations, or buffer copies regress).
   - Track `std.perf.heap_allocs()`, `std.perf.heap_bytes()`, `std.perf.buffer_copies()` in `blood://memory` and benchmark tests (`blood bench`).
