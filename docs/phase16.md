# Phase 16 — BlueBlood `v0.04.2` (Top-Bar Agent Mode, Local GUI IPC & Built-in Pure-Blood MCP Server)

> **Milestone:** `v0.04.2` — Completing the **Human + AI Agentic Linux Browser** (`v0.04` Blueprint Complete)

---

## 1. What Was Built in Phase 16

1. **Top-Bar `Agent Mode` (`Ctrl+Shift+A` or Terminal Icon next to Shields):**
   - One click switches the active tab from the visual Human WebKit page into a clean, Warm Blue **Agent View** showing:
     - Token-lean **Markdown** for normal web pages (with approximate token count and 1-click **Copy for AI**).
     - Automatic **YouTube Transcript** whenever the active tab is a YouTube video.
   - One click (or `Ctrl+Shift+A` again) snaps right back to the live Human WebKit page.
2. **Local GUI Unix Domain Socket IPC (`~/.cache/blueblood.sock`):**
   - While BlueBlood GUI is open, it listens non-blockingly on `~/.cache/blueblood.sock` directly on GLib's event loop (`0%` idle CPU).
   - Both `blueblood open <url>` and MCP's `bb_open_in_gui` tool can open any website or play a YouTube video directly inside your live running BlueBlood window!
3. **Built-in Pure-Blood MCP Server (`blueblood mcp`):**
   - Standard JSON-RPC 2.0 stdio MCP server (`protocolVersion: 2024-11-05`) compiled straight into the `blue_blood` binary — **no Node.js, no Python, no external server required**.
   - Exposes 5 tools to **AntiGravity, Claude Code, and Codex**:
     - `bb_read_markdown` — Pure-Blood clean Markdown reader
     - `bb_extract_links` — structured page links JSON
     - `bb_search` — keyless web search
     - `bb_yt_transcript` — YouTube video transcript extractor
     - `bb_open_in_gui` — hands off any URL/YouTube video straight to your live BlueBlood GUI window

---

## 2. How to Connect BlueBlood MCP to Claude Code / Codex / AntiGravity

```bash
# Claude Code
claude mcp add blueblood -- blueblood mcp

# Codex
codex mcp add blueblood -- blueblood mcp
```

Or add to any MCP client JSON config:
```json
{
  "mcpServers": {
    "blueblood": {
      "command": "/home/hari007/.local/bin/blueblood",
      "args": ["mcp"]
    }
  }
}
```
