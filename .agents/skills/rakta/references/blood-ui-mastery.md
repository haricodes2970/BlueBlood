# Blood 0.0.27 `pkg/ui` Linux `wgpu` UI Craft & Pixel Mastery

Verified directly from installed `pkg/ui` source (`9b63e2e7.../AGENTS.md`, `view.blood`, `style.blood`, `window/shell.blood`, `linux/shaders.wgsl.inc`).

---

## 1. Why Blue Blood v0.7 Looked Generic (Root Cause)
- We called `ui.kit.button(..., .Primary, theme)` and `ui.kit.card_titled(...)`, which pull Blood's default crimson-red `.Primary` accent and basic bordered cards.
- We used `ui.app.run(...)`, which hides the `ui.Window` handle—blocking access to `Window.upload_image(...)` for real GPU images!
- We ignored 80% of `ui.Style`'s actual Linux `wgpu` shader features!

---

## 2. Full Linux `wgpu` Shader Feature Set (`ui.Style`)

Every feature below is compiled and shaded natively in `linux/shaders.wgsl.inc` on Fedora 44 Wayland/Vulkan:

| `ui.Style` Field | Type / Values | Use in Blue Blood |
|---|---|---|
| `corners` | `.Rounded`, `.Squircle`, `.Capsule`, `.Circle`, `.Sharp` | `.Capsule` omnibox pill & status pills; `.Circle` icon buttons; `.Squircle` speed dial cards & modals |
| `radii` | `Option<ui.CornerRadii>` (`[tl, tr, br, bl]`) | Classic connected browser tabs (`[10.0, 10.0, 0.0, 0.0]`) |
| `bg` / `hover_bg` / `pressed_bg` | `Option<ui.Color>` | Zero-alloc paint-only hover & press states (instant visual feedback without tree rebuild!) |
| `border` / `hover_border` / `pressed_border` | `Option<ui.Color>` + `border_w: f32` | Crisp 1px hairlines, focused omnibox cobalt ring (`border_w: 1.5`) |
| `color` / `hover_color` / `pressed_color` | `Option<ui.Color>` | Subtle icon/text brightening on hover |
| `glass` + `glass_rim` | `bool` + `Option<ui.GlassRim>` | **Liquid Glass optics shaded on Linux `wgpu`!** `GlassRim { width: 0.6, glow_spread: 5.0, glow: 0.04, sheen: 0.5, corner: 0.4, wash: 0.02 }` for floating Commander modal, Omnibox pill, active tab, Shields popover |
| `gradient` | `Option<ui.Gradient>` | `Gradient { from, to, vertical: true, rim_alpha: 0.12 }` for subtle Cobalt primary CTAs, active tab highlight, New Tab hero glow |
| `shadow_blur`, `shadow_dy`, `shadow_alpha` | `f32` | Real Wallace analytical Gaussian box shadows (dithered against 8-bit banding!) for floating dropdowns, Commander modal, context menus, active tab lift |
| `overlay` + `blocks_input` | `bool` | Two-layer rendering! Base page in Layer 0; Commander modal, Omnibox dropdown, Shields popover, Context menu in Layer 1 (`overlay: true`) |
| `clip_children` | `bool` | Rounded clipping for images, cards, progress bars, and containers |
| `opacity` / `hover_opacity` / `pressed_opacity` | `f32` | Subtle dim on unfocused background/slept tabs |
| `transition` / `animate` | `.Curve(...)` / `true` | Smooth spring/curve transitions for drawers, tabs, and progress bars |

> **Linux Caveat (Verified):** `Style.frost` (real-time backdrop blur behind translucent quads) is macOS-only (`UI_CAP_QUAD_FROST`). On Linux `wgpu`, combine `Style.glass: true` + `GlassRim` + dark semi-opaque `bg` (`alpha 0.92–0.96`) + `shadow_blur` for crisp depth without muddy readability.

---

## 3. Custom Interactive Controls (Replacing `ui.kit` Red Buttons)

1. **Custom Styled Button (`View.button_box`):**
   ```blood
   v.button_box("btn_go", "Go", .Hug, .Fixed { pt: 30.0 }, cobalt_pill_style, .SubmitOmnibox)
   ```
2. **Custom Composite Clickable + Right-Click Target (`v.on_click` + `v.on_right_click`):**
   - Attach `v.on_click(move msg)` and `v.on_right_click(move ctx_msg)` right after closing ANY `v.row` / `v.col` / `v.stack`!
   - Lets a single browser tab be a rich composite container: `[Container Accent Bar | Favicon / Spinner | Title | Close Icon]` where left-click switches tab and right-click opens the **Tab Context Menu** (Pin, Mute, Duplicate, Add to Group, Sleep Tab, Close Others)!
3. **Custom Styled Omnibox (`View.field` with `FieldSpec.style`):**
   - Pass `ui.FieldSpec { w: .Fill, h: .Fixed { pt: 34.0 }, style: omnibox_input_style }` inside a `.Capsule` Glass container holding `[Lock/Shield Icon | Text Input | Zoom Pill | Star Icon]`.
4. **Vector Icons via `ui.canvas` (Zero Fonts / Zero Emoji / Ultra-Crisp):**
   - Use `v.canvas_static_styled(key, ui.Size { w: 18.0, h: 18.0 }, icon_btn_style) { mut ctx => ... }` + `v.on_click(...)`.
   - Crisp 1.6pt strokes (`ui.canvas.StrokeStyle { width: 1.6, ink }`) draw real browser glyphs: Back chevron, Forward chevron, Reload arc+arrow, Home roof, Lock padlock, Shield crest, Star polygon, Split dual-pane icon, Sidebar rail icon, Search magnifier, Plus, Close `×`, Settings gear, Download arrow!
   - Stay inside `CTX_STROKES = 256` and `CTX_TRIS = 128` per canvas box (for full-page vector meshes use `View.tris`).

---

## 4. Real Hardware GPU Image Rendering on Linux (`Window.upload_image`)

Verified in `pkg/ui/window/shell.blood` & `linux/shaders.wgsl.inc`:
```blood
// On ui.Window (when running own Window loop instead of simplified ui.app.run):
let img_id: ui.ImageId = win.upload_image(rgba_pixels.view_of(), width, height)
// Update existing slot in place:
let img_id = win.replace_image(prev_id, rgba_pixels.view_of(), width, height)
// Free GPU texture on MediaCache eviction or Tab Discard:
win.release_image(img_id)

// Inside draw(state, mut v):
v.image_styled("web_img_0", ui.Size { w: 320.0, h: 180.0 }, img_id, rounded_img_style)
```
**Key architectural upgrade:** Replacing `ui.app.run(...)` with a thin custom `ui.Window.open(...)` event loop in `main.blood` unlocks live GPU texture upload for:
- Real website `<img>` elements (PNG, JPEG, WebP, GIF, BMP via `pkg/image` + `MediaCache`)
- Real rasterized `<svg>` icons & illustrations (`pkg/svg`)
- Real site **Favicons** inside browser tabs and bookmarks!

---

## 5. Built-In `ui.kit` Gems Worth Using (Styled/Composed Properly)
- `ui.kit.skeleton` — shimmer loading placeholders
- `ui.kit.popover` / `ui.kit.menu` — floating anchored popovers & context menus
- `ui.kit.toast` — non-intrusive feedback toasts ("Link copied", "Download verified SHA-256")
- `ui.kit.tooltip` — hover labels for icon-only toolbar buttons
- `ui.kit.switch` / `ui.kit.select` / `ui.kit.slider` — crisp native controls for `blood://settings`!

---

## 6. Mandatory Quality Gates
- Hoist all `ui.StyleId`s outside loops (`v.style(...)` once per frame per token).
- Never cache `ui.StyleId` across frames (frame-scoped handle).
- Run `ui.lint_layout` / `ui.audit_frame_panes` in headless `1280x820` tests to guarantee 0 clipped text, 0 canvas overflows, and clean geometry.
