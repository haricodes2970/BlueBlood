# Blue Blood — "Obsidian & Cobalt" Design System (v2.0)

Synthesized using `frontend-design` + `design-system` (3-layer token architecture) + `ui-ux-pro-max` desktop dark/light accessibility rules. Tailored specifically for a flagship, ultra-fast Linux privacy browser — **zero generic Blood-red buttons, zero purple AI clichés, zero SaaS card spam**.

---

## 1. Visual Identity & Aesthetic Direction

- **Brand Metaphor:** *Obsidian & Cobalt* — deep ink-slate surfaces (`#0B0F17` -> `#111827`), optical Liquid Glass highlights, and a **single disciplined Electric Cobalt accent (`#3B82F6` / `#60A5FA`)** reserved for active focus, navigation progress, and primary actions.
- **Restraint Law (`frontend-design`):** Spend boldness in **one** place (the active glass tab + floating cobalt-ringed omnibox + crisp loading progress beam). Keep everything around the webpage quiet so the website itself owns the screen.
- **Typography:** Clean sans hierarchy (`28pt` Display/H1, `20pt` H2, `16pt` H3, `14.5pt` comfortable reading body, `13pt` UI chrome, `12pt` tabular metadata/badges, `13pt` monospace code). Max reading measure `<= 780pt` (~75–80 chars) centered cleanly for article/reader views.

---

## 2. Three-Layer Design Token Architecture (`src/theme/tokens.blood`)

### Layer 1: Primitive Palette (RGBA)
| Token | Dark Mode (`#hex`) | Light Mode (`#hex`) | Role |
|---|---|---|---|
| `surface_canvas` | `#090D14` `(9, 13, 20)` | `#F3F5F9` `(243, 245, 249)` | Root window & tab strip well |
| `surface_chrome` | `#101622` `(16, 22, 34)` | `#FFFFFF` `(255, 255, 255)` | Active tab, toolbar bar, side panel |
| `surface_elevated` | `#161E2E` `(22, 30, 46)` | `#F8FAFC` `(248, 250, 252)` | Omnibox pill, floating popovers, cards |
| `surface_hover` | `#1E293B` `(30, 41, 59)` | `#E9EEF6` `(233, 238, 246)` | Hover fill for buttons & tabs |
| `surface_pressed` | `#273549` `(39, 53, 73)` | `#DCE4F0` `(220, 228, 240)` | Active press fill |
| `border_subtle` | `rgba(148,163,184, 0.14)` | `rgba(15,23,42, 0.10)` | 1px hairlines & dividers |
| `border_strong` | `rgba(148,163,184, 0.28)` | `rgba(15,23,42, 0.22)` | Focused inputs, modals |
| `text_primary` | `#F1F5F9` `(241, 245, 249)` | `#0F172A` `(15, 23, 42)` | Titles, body text (`> 12:1` contrast) |
| `text_secondary` | `#94A3B8` `(148, 163, 184)` | `#475569` `(71, 85, 105)` | Subtitles, inactive tab labels (`> 5.5:1`) |
| `text_muted` | `#64748B` `(100, 116, 139)` | `#64748B` `(100, 116, 139)` | Placeholders, subtle hints |
| `accent_cobalt` | `#3B82F6` `(59, 130, 246)` | `#2563EB` `(37, 99, 235)` | Primary brand accent (replaces red!) |
| `accent_cobalt_hi` | `#60A5FA` `(96, 165, 250)` | `#1D4ED8` `(29, 78, 216)` | Hover/link highlight & progress beam |
| `accent_tint` | `rgba(59,130,246, 0.16)` | `rgba(37,99,235, 0.12)` | Active pill tint & subtle selection |
| `status_secure` | `#22C55E` `(34, 197, 94)` | `#16A34A` `(22, 163, 74)` | HTTPS padlock & verified SHA-256 |
| `status_warn` | `#F59E0B` `(245, 158, 11)` | `#D97706` `(217, 119, 6)` | HTTP cleartext / paused / Find highlight |
| `status_danger` | `#EF4444` `(239, 68, 68)` | `#DC2626` `(220, 38, 38)` | Shields OFF warning / destructive wipe |

### Layer 2: Semantic & Container Accents
- **Personal:** Cobalt (`#3B82F6`)
- **Work:** Amber (`#F59E0B`)
- **Banking:** Emerald (`#10B981`)
- **Shopping:** Rose (`#EC4899`)
- **Private (`MemFs`):** Violet (`#8B5CF6`) — switches toolbar subtle tint so Private windows are unmistakably distinct!

### Layer 3: Component Specs (Zero Raw Hex in Views)
1. **Tab Strip (`h: 38pt`, `bg: surface_canvas`):**
   - Active Tab: `radii: [10, 10, 0, 0]`, `bg: surface_chrome`, `glass: true`, `GlassRim { width: 0.6, sheen: 0.35 }`, `2pt` top container accent strip, `14x14` favicon/icon, crisp title, subtle `×` close circle.
   - Inactive Tab: transparent fill, `hover_bg: surface_hover`, `corners: .Rounded`, `radius: 8.0`, muted text.
   - Slept Tab (`Discarded`): `opacity: 0.62`, subtle moon/sleep vector icon (no ugly `[Zz]` text tag!).
   - Tab Group Chip: colored pill (`Work`, `Research`, etc.) that collapses/expands grouped tabs.
2. **Navigation Bar (`h: 46pt`, `bg: surface_chrome`, `border_bottom: border_subtle`):**
   - Left: 32x32 circular (`corners: .Circle`) vector icon buttons (`Back`, `Forward`, `Reload/Stop`, `Home`) with `hover_bg: surface_hover`.
   - Center: **Floating Capsule Omnibox (`corners: .Capsule`, `h: 34pt`, `bg: surface_elevated`, `border: border_subtle`, `hover_border: accent_cobalt`)** containing:
     - Left inline badge: HTTPS padlock (green) or `blood://` diamond (cobalt) — clickable for **Site Security & Shields Popover**!
     - Text field (`View.field` styled transparent inside pill — no double box!)
     - Right inline icons: Zoom pill (only shown when `zoom != 100%`!), Reader icon, Star icon (gold when bookmarked!).
   - Right: Circular vector icon buttons: **Shields** (with compact blocked count badge), **Downloads** (with pulse/count when active), **Split View**, **Side Panel**, **Menu (`≡`)**.
   - **Zero `Go` button clutter** (pressing `Enter` navigates; optional subtle arrow inside pill only while editing!).
3. **Webpage Viewport (`bg: page_bg`, FULL BLEED — NO gray `card_titled` wrapper around websites!):**
   - Websites render edge-to-edge on their own background (light or dark per page CSS), NOT trapped inside a boxed gray widget card!
   - Smooth 2.5pt Cobalt/Container loading progress beam seamlessly fused to the bottom edge of the toolbar.
4. **Floating Overlays (`Style.overlay: true`, `shadow_blur: 24.0`, `shadow_dy: 10.0`, `shadow_alpha: 0.45`, `corners: .Squircle`, `radius: 14.0`):**
   - **Omnibox Autocomplete Dropdown:** Appears directly below the capsule omnibox while typing, ranking SQLite history + bookmarks + search suggestions via `pkg/fuzzy`!
   - **Commander Palette (`Ctrl+Space`):** Centered floating glass command modal with blurred/dimmed backdrop.
   - **Right-Click Context Menu:** Triggered via `v.on_right_click` on tabs, links, and pages!
5. **Clean New Tab Page (`blood://newtab`):**
   - Centered, calm workspace (inspired by Arc/Zen/Brave): Blue Blood geometric emblem (`ui.canvas`), centered large capsule search box, clean 2x4 Squircle Speed Dial grid with site color monograms/favicons, and a compact privacy/RAM summary pill (zero noisy giant debug badges!).
