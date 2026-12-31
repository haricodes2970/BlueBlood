# Phase 15 — BlueBlood `v0.04.1` (Global `blueblood` CLI & Pure-Blood Headless + YouTube Transcript Engine)

> **Milestone:** `v0.04.1` — Global Terminal Browser CLI + Low-RAM Pure-Blood Agent Extraction (`~54 MiB` peak RSS, zero GTK/WebKit spawned)

---

## 1. What Was Built in Phase 15

BlueBlood is now usable straight from any Linux terminal via **`blueblood`** (symlinked to `~/.local/bin/blueblood` via `scripts/install-cli.sh`).

When you run any CLI extraction command, BlueBlood skips GTK and WebKitGTK completely and runs **100% Pure Blood** (OpenSSL 3 TLS 1.3 + Blood HTML5 DOM + Speedreader boilerplate stripper):

| Command | What It Does |
| :--- | :--- |
| `blueblood` / `blueblood <url>` | Launches the Minimal/Full Warm Blue desktop browser |
| `blueblood open <url>` | Opens a URL in the already-running BlueBlood GUI window via Unix socket IPC (or launches GUI if closed) |
| `blueblood markdown <url>` | Fetches any web page in Pure Blood and prints clean, token-lean Markdown |
| `blueblood links <url>` | Extracts structured JSON links (`[{"text":"...","url":"..."}]`) |
| `blueblood html <url>` | Fetches raw HTML over TLS 1.3 |
| `blueblood search <query> [--json]` | Searches the web via DuckDuckGo HTML Lite (no API keys, no JS needed) and returns ranked links |
| `blueblood yt-transcript <url\|id> [--timestamps]` | Extracts YouTube video transcripts (`<text>` & srv3 `<p>` XML formats) so AI agents can read videos in ~3 KB of text |
| `blueblood --lite [url]` | Launches the 100% Pure-Blood zero-JS GPU GUI |

---

## 2. Live Verification

- `blueblood markdown https://blood-lang.org`: **683 ms**, **54.7 MiB peak RSS** (zero GTK/WebKit processes).
- `blueblood search "blood programming language"`: returned clean unwrapped URLs (`https://blood-lang.org/`, `https://github.com/anomalyco/blood`).
- Unit tests (`src/phase15_tests.blood`): YouTube ID extraction (`watch?v=`, `youtu.be/`, `shorts/`, bare ID), `captionTracks` JSON unescaping, XML timedtext decoding, and Markdown/JSON extraction all passing.
