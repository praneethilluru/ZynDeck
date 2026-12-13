<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/zyndeck-banner-dark.svg" />
    <source media="(prefers-color-scheme: light)" srcset="docs/images/zyndeck-banner-light.svg" />
    <img src="docs/images/zyndeck-banner-dark.svg" width="380" alt="ZynDeck" />
  </picture>
  <p><strong>Hardware-accelerated, zero-latency cross-platform remote desktop with AI MCP control, multi-device wall, and instant P2P workflows.</strong></p>
  <p>
    <a href="https://github.com/praneethilluru/ZynDeck/releases">Download</a> ·
    <a href="#feature-comparison">Compare vs AnyDesk &amp; TeamViewer</a> ·
    <a href="#ai-agent--mcp-bridge">MCP Integration</a> ·
    <a href="#local-build">Build Guide</a> ·
    <a href="#self-hosting">Self-Hosting</a>
  </p>
</div>

<div align="center">

[![Platforms](https://img.shields.io/badge/platform-Windows%20%7C%20macOS%20%7C%20Linux%20%7C%20iOS%20%7C%20Android%20%7C%20HarmonyOS-38bdf8?style=flat)](#platforms--packages)
[![Clients](https://img.shields.io/badge/client-Desktop%20%7C%20Mobile%20%7C%20Web%20%7C%20CLI%20%7C%20MCP-6366f1?style=flat)](#platforms--packages)
[![License: GPL v3](https://img.shields.io/badge/license-GPL--3.0-10b981?style=flat)](LICENSE)

</div>

---

## Why ZynDeck?

**ZynDeck** (`zyndeck` / `com.zyndeck.client`) is a cross-platform remote desktop suite engineered for power users, developers, and AI-assisted automation teams. Built around hardware-accelerated WebRTC + direct P2P transport, a sleek dark-slate Slint studio UI (`#0B0F17`), and a native Model Context Protocol (MCP) server, ZynDeck removes session limits, commercial paywalls, and relay bottlenecks.

### Key Differentiators

1. **Native AI Agent & MCP Bridge Panel (`127.0.0.1:52890/mcp`)**
   - Built-in Streamable HTTP MCP toggle + permission gates (**Read-Only Inspect**, **Prompt Approval**, **Autonomous Control**) and a live UI action log so Claude, Cursor, Codex, or Antigravity can safely inspect screens, click, type, and automate workflows under user-approved gates.
2. **Interactive Multi-Screen "DeckWall" Grid (Free & Unlimited)**
   - Tile and control Windows, Linux, macOS, and Android hosts simultaneously inside a single hardware-accelerated grid with per-tile OS badges, live thumbnails, one-click Audio Focus, and direct drag-and-drop file transfer.
3. **Zero-Server Instant LAN Discovery (mDNS / UDP Broadcast + QR Pairing)**
   - Auto-discover ZynDeck nodes on your local network (`224.0.0.251:52889`) with zero account or relay server required, trigger IEEE 802.3 Wake-on-LAN magic packets, or scan a desktop QR pairing code (`zyndeck://pair?...`) from **ZynDeck Android** (`com.zyndeck.android`) to connect in under 2 seconds.
4. **Live Telemetry & Adaptive Codec HUD**
   - Collapsible in-session overlay displaying real-time RTT latency, FPS, packet loss, bitrate, hardware codec status (NVENC / VAAPI / VideoToolbox / MediaCodec), plus one-click quality presets (**Low Latency**, **Crisp 4:4:4**, **Bandwidth Saver**) and local PNG screenshot capture.
5. **Ephemeral Browser Guest Links & Quick Macros**
   - Mint time-limited (`15m`, `1h`, `4h`) WebRTC guest URLs for view-only or interactive control directly from any modern browser, alongside bidirectional clipboard sync and instant macros (`Ctrl+Alt+Del`, Lock Screen, Privacy Curtain).

---

<a id="feature-comparison"></a>

## Feature Comparison

| Capability | ZynDeck | AnyDesk | TeamViewer |
| :--- | :---: | :---: | :---: |
| **Native AI Agent / MCP Server + UI Approval Gates** | **Included** | Missing | Missing |
| **Unlimited Multi-Device Wall ("DeckWall")** | **Free & Unlimited** | Paid Enterprise Tiers | Paid Add-on |
| **Zero-Server mDNS/UDP LAN Discovery + Wake-on-LAN** | **Included** | Discovery Paid / Limited | Limited |
| **Instant QR Mobile Pairing (`zyndeck://pair`)** | **Included** | Missing | Missing |
| **Ephemeral Browser Guest Links** | **Included** | Missing | Paid / Account Required |
| **Adaptive Telemetry HUD + Preset Switcher (Low-Latency / 4:4:4)** | **Included** | Basic Stats | Paid Tiers |
| **Self-Hosted Signaling & Relay Server** | **Open Source (GPL-3.0)** | Enterprise On-Prem Only | Closed / Unavailable |
| **Commercial Nag / Session Timeout Limits** | **None** | Strict Free-Tier Nagging | Commercial Detection Locks |

---

<a id="platforms--packages"></a>

## Platforms & Package Artifacts

GitHub Actions workflows in [`.github/workflows/`](.github/workflows/) build and package:

- **Windows (x64 / x86):** `zyndeck-win-x64-v<version>.exe`, `zyndeck-win-x64-portable-v<version>.zip`
- **Linux (amd64 / arm64):** `zyndeck-linux-<arch>-v<version>.deb`, `zyndeck-virtual-desktop-xfce-linux-<arch>-v<version>.deb`
- **macOS (arm64 / x64):** `zyndeck-macos-<arch>-v<version>.pkg` (`ZynDeck.app`, bundle ID `com.zyndeck.desktop`)
- **Android (arm64-v8a):** `zyndeck-android-arm64-v<version>.apk` (package `com.zyndeck.android`)
- **iOS / HarmonyOS / CLI / MCP:** `@zyndeck/cli` and `@zyndeck/mcp`

---

<a id="local-build"></a>

## Local Build Instructions

### Prerequisites

- **Xmake** `>= 3.1.1`
- **Submodules initialized:** `git submodule update --init --recursive` (required for `deps/submodules/minirtc`)
- **Desktop compilers:** MSVC (Windows), Xcode / Apple Clang (macOS), GCC 10+ / Clang + Wayland/X11 dev libraries (Linux)
- **Web / MCP viewer & server:** Node.js `>= 22`

### Build Desktop Client

```bash
git clone --recursive https://github.com/zyndeck/zyndeck.git
cd zyndeck

# Configure (Windows / macOS / Linux)
xmake f -m release -y

# Compile main binary and helpers
xmake b -vy zyndeck
```

For portable Windows builds without updater/unlock components:

```bash
xmake f -m release --ZYNDECK_PORTABLE=true -y
xmake b -vy zyndeck
```

### Build & Verify Web / MCP Client (`apps/mcp`)

```bash
cd apps/mcp
npm install
npm run check
npm run build
```

### Build Android Client (`apps/android`)

Requires Android NDK `28.2.13676358`, Java 17, and `deps/submodules/minirtc`:

```bash
cd apps/android
./gradlew assembleRelease
```

---

<a id="ai-agent--mcp-bridge"></a>

## AI Agent & MCP Integration

ZynDeck exposes MCP workflows in two complementary ways:

1. **Desktop Embedded MCP Bridge:** Open **AI MCP** from the ZynDeck Studio header bar (`127.0.0.1:52890/mcp`), toggle **Enable**, choose a permission gate (**Read-Only Inspect**, **Prompt Approval**, or **Autonomous Control**), and watch real-time tool calls in the live log.
2. **Standalone Node MCP Server (`apps/mcp`):** Run `@zyndeck/mcp` over stdio with Codex, Claude Desktop, Cursor, or Antigravity:

```toml
[mcp_servers.zyndeck]
command = "node"
args = ["/absolute/path/to/apps/mcp/dist/main.js", "--stdio"]
```

For full documentation, see [`apps/mcp/README.md`](apps/mcp/README.md).

---

<a id="self-hosting"></a>

## Self-Hosting Guide

You can point ZynDeck desktop, mobile, CLI, and MCP clients to your own self-hosted MiniRTC signaling & relay node (`api.zyndeck.io` is used by default):

1. Open **Settings → Network / Self-Hosted** in ZynDeck Desktop (or **Advanced** in the Web/Android clients).
2. Enter your custom signaling server host and port (default TLS/WSS port `9099`).
3. Distribute your self-hosted root certificate if using private PKI, and enable **LAN Direct Mode** (`52888`) for zero-server local control.

Detailed topology and server deployment guides are available in [`docs/SELF_HOSTING_EN.md`](docs/SELF_HOSTING_EN.md) and [`docs/connection-architecture.md`](docs/connection-architecture.md).

---

## License & Attribution

**Author & Maintainer:** Praneeth Reddy

ZynDeck is licensed under the **GNU General Public License v3.0 (GPL-3.0-only)** — see [`LICENSE`](LICENSE). Third-party open-source component notices are preserved in [`LICENSE`](LICENSE), `ThirdPartyLicenses.json`, and component license files across the repository.
