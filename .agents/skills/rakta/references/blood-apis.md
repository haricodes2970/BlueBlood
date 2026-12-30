# Blood 0.0.27 Verified APIs, Manifests & Traps for Blue Blood

All `Dep` and `Grant` entries below were verified with `blood pkg add <pkg> --dry-run` on Blood `0.0.27` (`#b574eb11`).

## 1. Verified `package.blood` Dependencies & Grants

### Native Linux GUI (`ui`, `ui.app`, `ui.tokens`, `ui.desktop`)
```blood
deps: [
    Dep { name: "ui", source: .Blood, allow_ffi: true, allow_callbacks: ["blood_ui_live_relayout_cb"] }
    Dep { name: "ui.app", source: .Blood, allow_ffi: true }
    Dep { name: "ui.tokens", source: .Blood } // required whenever naming ui.tokens.Theme
]
```
- **Direct-Dep Grant Law:** Never add `Grant { via: ["ui.app", "ui"], ... }` when `ui` is already a direct `Dep` (`exceeds its package.blood edge`).
- **Auto-Clone Law:** Non-linear structs/enums implement `Clone` automatically; `@derive(Clone)` is rejected (`derive_attr`).
- **Linux GPU Host (`wgpu-native v29`):** External `.Blood` packages cannot `#include` headers from `$HOME`; `pkg/ui` probes `/usr/local/include/webgpu/{webgpu,wgpu}.h` and `/usr/local/lib/libwgpu_native.so` (`./scripts/enable-linux-gpu.sh`).

### Networking (`http`, `http.tls`, `brotli`)
```blood
deps: [
    Dep { name: "http", source: .Blood, caps: [.Clock, .Fs, .Net, .Process, .Random, .Scheduler] }
    Dep { name: "http.tls", source: .Blood, caps: [.Clock, .Fs, .Net, .Process, .Random, .Scheduler] }
    Dep { name: "brotli", source: .Blood }
]
grants: [
    Grant { via: ["http", "schedule"], source: .Blood, caps: [.Clock] }
    Grant { via: ["http", "tls"], source: .Blood, caps: [.Fs] }
    Grant { via: ["http", "tls.io"], source: .Blood, caps: [.Fs, .Net] }
    Grant { via: ["http.tls", "http"], source: .Blood, caps: [.Clock, .Fs, .Net, .Process, .Random, .Scheduler] }
    Grant { via: ["http.tls", "http", "schedule"], source: .Blood, caps: [.Clock] }
    Grant { via: ["http.tls", "tls"], source: .Blood, caps: [.Fs] }
    Grant { via: ["http.tls", "tls.io"], source: .Blood, caps: [.Fs, .Net] }
]
```
Security note: `tls` and `http.tls` are pre-alpha unaudited; on Linux, use `tls.openssl` for production TLS verification when ready.

### Pure Rendering, Caching & Shields Packages (No `caps` or `grants` needed)
```blood
Dep { name: "html", source: .Blood }
Dep { name: "svg", source: .Blood }       // pulls color, xml
Dep { name: "image", source: .Blood }
Dep { name: "text.font", source: .Blood }
Dep { name: "cache", source: .Blood }
Dep { name: "trie", source: .Blood }
Dep { name: "sketch", source: .Blood }
```

### Persistence (`bsqlite`, `kv`)
```blood
Dep { name: "bsqlite", source: .Blood, caps: [.Clock, .Fs, .Random, .Stdio] }
Dep { name: "kv", source: .Blood, caps: [.Fs] }
```

## 2. Native GUI (`pkg/ui` & `pkg/ui.app`) Patterns

- **Single-window entry:**
  ```blood
  pub fn main() -> u8 {
      provide { ui.WindowHost } {
          ui.app.run("Blue Blood", 1280.0, 800.0, State {}, draw, on)
      }
  }
  ```
- **Multi-window entry:** `ui.app.Runner.open<WinId, Msg>()`, `defer r.close()`, `r.next(mut state, shell, draw, update) -> bool`.
- **Layout containers (`defer`-scoped):** `v.col("id", ui.Box { .. }) { mut v => ... }`, `v.row(...)`, `v.stack(...)`, `v.scroll(...)`, `v.grid(...)`, `v.list(...)`.
- **Controls:** `v.text`, `v.button`, `v.field` / `v.text_field` (for Omnibox & Find-in-page), `v.editor`, `v.image`, `v.canvas`, `v.rect`, `v.on_click(move msg)`, `v.key(key, mods, msg)`.
- **Style rules:** `ui.Box` defaults to `w: .Fill, h: .Hug`. Hoist `let st = v.style(...)` outside loops; never cache `StyleId` across frames.
- **Commands (`ui.Cmds<Msg>`):** `push`, `send`, `after`, `focus`, `animate`, `quit`, `fullscreen`. Outside `on`, call `w.invalidate()`.
- **Headless UI tests:** `ui.FakeShell {}`, `ui.Window.headless(.Dark)`, `ui.OutlineText {}`.

## 3. Critical Blood 0.0.27 Language & Ownership Rules

1. **No `/* */` comments:** Use `//` or `///`.
2. **No `let mut`:** `let x: u64 = 0` is mutable; pass `f(mut x)` or `f(move x)` at call sites.
3. **No imports:** Only `@prelude` (`Vec`, `Box`, `Option`, `Result`, `Map`, `Set`, `Ordering`, `NotFound`, `Eq`, `Copy`, `Storable`, `Shared`, `Mutex`, `Atomic`) resolves bare. Qualify `std.*`, `ui.*`, `http.*`.
4. **Control-flow header parens:** Parenthesize struct literals `{ .. }` and closures inside `if`/`while`/`for`/`match` headers.
5. **Leading-dot variants:** `.Some(v)`, `.None`, `.Ok(v)`, `.Err(e)`. Check with `if x is .Some(v)` or `let .Some(v) = x else { return }`.
6. **Zero-copy borrows:** Use `v.get_view(i)`, `m.get_view(k)`, `m.get_view_str(k)`, `m.keys_view()`, `std.text.split_views(s, sep)`.
7. **Concurrency:** `needs { std.tasks.Tasks }` with `provide { std.tasks.PoolTasks }` in `main`. Use `scope { ... }`, `fork { ... }`, `Channel<T>`, `Mutex<T>`, `Atomic<T>`.
8. **Testing:** Use `std.test.TempDir.with_prefix("bb")` + `defer std.test.TempDir.close_quiet(move t)` and `std.sys.MemFs` for private-mode/storage tests.
