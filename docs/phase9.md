# Blue Blood — Phase 9 Documentary: GPU Texture Engine & Async Subresource Pipeline

*Written for Hari — the first major backend milestone after our Warm Blue UI overhaul! In Phase 9 (`v0.9.0`), BlueBlood gained the ability to fetch external CSS stylesheets, decode real images and favicons in the background, and upload them directly onto your Linux GPU via Vulkan/wgpu.*

---

## 1. Why Phase 9 Was Needed

Before Phase 9, BlueBlood only fetched a single file per webpage: the main HTML document. That meant three real-world browser capabilities were still missing:
1. **No External Stylesheets:** Websites rarely put all their CSS inside `<style>` tags—they link external files like `<link rel="stylesheet" href="/assets/main.css">`.
2. **No Live Images or Favicons:** Even though BlueBlood already had a `48 MiB` `MediaCache` decoder, the simplified `ui.app.run(...)` loop hid the native `ui.Window` handle, so we could not call `Window.upload_image(...)` to put real images on the GPU!
3. **Single Background Worker:** One HTTP thread meant images or stylesheets would queue behind page fetches one by one.

In **Phase 9 (`v0.9.0`)**, we unlocked all three in **100% Pure Blood**:

| Metric on Fedora 44 (Live Verified) | BlueBlood v0.9.0 | Brave Browser (Measured Phase 0) |
|---|---:|---:|
| Release Binary (`--lto thin --opt 3`) | **`12 MiB`** | `338.1 MiB` (**28x larger**) |
| Live Wayland GPU Window (`blood-lang.org`, `VmRSS`) | **`178.4 MiB`** (`182,712 kB` incl. Mesa/Vulkan) | `700–800+ MiB` (**4x–5x heavier**) |
| Automated Test Suite (`blood test`) | **`74 / 74` passing** (`0` lint findings) | — |
| Concurrent HTTP/TLS 1.3 Workers | **2 parallel `PoolTasks` workers** (`64`-slot `NetBus`) | Multi-process |
| GPU VRAM Texture Cap | **64 live Vulkan/wgpu textures** (bounded LRU eviction) | Unbounded GPU tiles |

---

## 2. Direct `ui.Window` GPU Host & Bounded `GpuTextureLedger` (`src/app_host.blood`, `src/paint/gpu_textures.blood`)

- **Custom Desktop Host Loop (`src/app_host.blood`):** Instead of calling the closed `ui.app.run(...)` wrapper, BlueBlood now drives Blood's native `ui.app.Runner` directly. Right before every frame draws, the host leases the live `ui.Window` (`lw.sh`) and calls `s.gpu_textures.sync_with_window(mut lw.sh)`.
- **Bounded LRU `GpuTextureLedger` (`src/paint/gpu_textures.blood`):**
  - Holds at most **64 live GPU textures** (`MAX_GPU_TEXTURES = 64`). When a 65th image arrives, the least-recently-used texture is automatically freed from GPU memory with `win.release_image(...)` so VRAM never grows unbounded.
  - **Strict Container Isolation:** Every GPU texture key is scoped by container (`Personal`, `Work`, `Banking`, `Shopping`, `Private`). When you close your last **Private** tab, `evict_container(.Private)` immediately frees every Private GPU texture—and Private images are decoded ephemerally without ever entering the shared `MediaCache`.
  - **Live Telemetry in `blood://memory`:** Shows active GPU texture count, total uploads, and total LRU evictions alongside your `32 MiB` HTTP cache and `48 MiB` Media cache.

---

## 3. HTML Subresource Extraction & Parallel `NetBus` Pipeline (`src/dom/html_parser.blood`, `src/net/client.blood`, `main.blood`)

- **Zero-Extra-Pass HTML Extraction:** As BlueBlood's streaming HTML5 parser builds the flat Arena DOM, it automatically extracts and RFC-3986-resolves:
  - Up to **6 external stylesheets** (`<link rel="stylesheet" href="...">`)
  - The site's **favicon** (`<link rel="icon" href="...">`, with automatic `/favicon.ico` fallback on HTTP/HTTPS origins)
  - Up to **24 unique images** (`<img src="...">`, ignoring `data:` URIs and duplicates)
- **Typed `ResourceKind` Jobs:** `FetchJob` and `FetchOutcome` now carry `ResourceKind` (`.Document`, `.Stylesheet`, `.Image`, `.Favicon`) across a **64-slot `NetBus`** serviced by **2 concurrent `PoolTasks` HTTP/TLS 1.3 workers** in `main.blood`.
- **Pre-Socket Shields Protection on Every Subresource:** Before opening a single socket for any stylesheet, image, or favicon, BlueBlood runs it through the `36.8 ns` Bloom + Radix Shields blocker. Ad pixels and tracker scripts (like `doubleclick.net`) are blocked **before DNS or TLS**, incrementing your tab's Shields counter and appearing as `BLOCKED_BY_SHIELDS` in DevTools Network!

---

## 4. Live External CSS Merging, Inline GPU Images & Tab Favicons (`src/shell.blood`, `src/webui.blood`, `src/chrome.blood`)

- **Live External CSS:** As soon as a `.Stylesheet` arrives over the network (or hits the `32 MiB` TinyLFU HTTP cache), BlueBlood appends it to the tab's DOM stylesheets and immediately re-runs CSS parsing, cascade, and layout—upgrading the page's styles live without reloading.
- **Real Inline GPU Images:** Decoded PNG, JPEG, WebP, GIF, BMP (`pkg/image`, auto-capped at `1024px`) and rasterized SVG (`pkg/svg`) assets upload straight to Vulkan/wgpu and render inline inside web pages via `View.image_styled(...)` with aspect-ratio fitting and Warm Blue rounded frames.
- **Live Site Favicons in Tabs:** When a site's `.Favicon` finishes uploading, the tab strip automatically swaps the generic globe glyph for the website's real `15×15` GPU favicon!

---

## 5. Phase 9 Granular Commit Ledger

1. `c1c3ad5` — `feat(gpu): add bounded LRU GpuTextureLedger, ui.Window host runner, and live GPU image rendering`
2. `7b7aab4` — `feat(dom,net): add async NetBus ResourceKind subresource pipeline and HTML stylesheet/image/favicon extractor`
3. `ef3c240` — `feat(render): wire live external CSS merging, GPU inline images, tab favicons, and dual HTTP workers`
4. `0ae8a8b` — `test(phase9): bump to v0.9.0 and add end-to-end subresource CSS, PNG/SVG GPU texture, and Shields tests`
5. *(this commit)* — `docs(phase9): write human-readable Phase 9 GPU Texture and Subresource Pipeline documentary`

---

## 6. Try BlueBlood v0.9.0 Right Now

```bash
cd /home/hari007/Projects/Personal/BlueBlood
./blue_blood https://blood-lang.org/
```

Open **`blood://memory`** to inspect live GPU Texture Ledger stats, or press **`Ctrl+Shift+I`** and open the **Network** tab to watch external stylesheets, images, favicons, and Shields-blocked trackers stream in real time!

*(Next up: **Phase 10** — Styled Pure-Blood Webpage Engine: expanded CSS parser/cascade, horizontal `<header>`/`<nav>` layout, real HTML `<table>` grids, interactive `<details>` accordions, live HTML `<form>`/`<input>` search submission, and right-click link context menus!)*
