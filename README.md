# qFlipper Agent

**Talk to your Flipper Zero.**

Plug it in, say what you want, and an AI does it on the device over USB: finding files, writing scripts, installing apps, flashing ESP32 boards. Use Claude, ChatGPT, Grok, Gemini, or a free AI that runs on your own computer.

[**Download for Windows**](../../releases/latest) · [What it can do](#what-it-can-do) · [Connect an AI](#connect-an-ai) · [Build it](#build)

![qFlipper Agent with a connected Flipper Zero and Claude in control](screenshot.png)

> "Find TV remotes on GitHub and put them on my Flipper."
>
> "Write a Bad USB script that opens Notepad and types hello."
>
> "Flash Marauder on my ESP32 board."

It shows you each change before making it, and waits for your OK.

## What it can do

- **Files**: browse, read, write, move and delete on the SD card. It writes Bad USB scripts, Sub-GHz and NFC playlists, songs and notes, and checks scripts and playlists before saving.
- **Downloads**: searches GitHub and brings files from there, or from any https address, straight to the Flipper.
- **Apps**: installs from the official Flipper catalog.
- **ESP32 boards**: installs [Marauder](https://github.com/justcallmekoko/ESP32Marauder) over the board's own USB port, or through the Flipper's pins.
- **Control**: sees the screen, opens apps and presses buttons.
- **Everything qFlipper does**: firmware updates and repair, backups, file manager, live screen, command line.

Live device stats sit next to it all, fastfetch style: battery, memory, uptime, storage.

## Install

Windows: get `qFlipperAgentSetup-64bit.exe` from [Releases](../../releases) and click through. It installs next to the official qFlipper and leaves that alone. The installer is not signed, so Windows asks before running it.

| System | State |
| --- | --- |
| Windows 10 and 11, 64-bit | Developed and tested here, on Windows 10 |
| Linux | Builds and runs, not yet tested with a Flipper. [Build it](#build) |
| macOS | Not tested yet. [Build it](#build) |

## Connect an AI

Pick whichever suits you. No config files, no terminal.

![Choosing an AI, adding a key, and connecting the AI apps on this computer](docs/setup.png)

### Use an AI app you already have

The app finds the AI apps on your computer and asks **Yes or No** for each. After a Yes, ask that app about your Flipper, and qFlipper Agent opens by itself when needed.

Claude Code, Claude Desktop, ChatGPT / Codex, Cursor / Grok Build, Grok Terminal, Gemini CLI, Antigravity, Windsurf, Devin, LM Studio, Muse Code and VS Code. Anything else that speaks [MCP](https://modelcontextprotocol.io) works by pasting one snippet.

This is also how to use a Claude subscription: Anthropic only allows signing in to it from its own apps.

### Use the built-in chat

Under SETUP, choose an AI and the app shows the next step:

- **On this computer, free**: [Ollama](https://ollama.com) or [LM Studio](https://lmstudio.ai), found automatically. If Ollama has no model yet, one click gets one.
- **OpenRouter**: one browser sign-in for Claude, ChatGPT, Grok, Muse, Gemini and more, paid by use.
- **Claude, ChatGPT, Grok, Muse, Gemini, DeepSeek, Mistral, Kimi**: with your own key. A button opens the right page.
- **Something else**: any OpenAI-compatible server.

### Use Grok Bot, Muse or an AI website (experimental)

These run in the cloud and cannot reach your computer. The app can open a private web link for them through a [Cloudflare quick tunnel](https://developers.cloudflare.com/tunnel/get-started/quick-tunnels/) and gives you a message to paste in their chat. New links can take [some minutes](https://github.com/cloudflare/cloudflared/issues/1835) to start working, and the app tells you when.

## You stay in control

- Anything that changes the Flipper or a board waits for your approval, unless you turn on "Allow everything" for that session.
- The AI cannot touch the Flipper's own firmware.
- Apps, ESP32 firmware and helper programs are checked against their publisher's checksums.
- Keys are encrypted for your account on Windows, and readable only by you elsewhere.
- With a local AI, your files and screen stay on your computer. With a hosted one, whatever it reads goes to that provider.
- The web link is off until you turn it on, changes every time, and ends with the app. Whoever has it can read the Flipper's files and screen.

Only use it on devices and networks you own or may test.

## Build

Clone with submodules:

```sh
git clone --recursive https://github.com/0xcryptj/qflipper-agent.git
```

**Windows**: Visual Studio Build Tools, Qt 6.4.2 (MSVC) and [NSIS](https://nsis.sourceforge.io) 3.11, then `build_windows.bat`. The result is `build\qFlipperAgentSetup-64bit.exe`. `QT_DIR` and `NSIS` point to other locations, `SIGNING_TOOL` signs the result.

**Linux**: in Docker, for an AppImage:

```sh
docker compose up -d
docker compose exec dev ./build_linux.sh
```

Or directly, with Qt 6.3 or newer (base, tools, serialport, declarative, svg, wayland, qt5-compat), libusb and zlib:

```sh
mkdir build && cd build
qmake6 ../qFlipper.pro PREFIX=/path/to/install -spec linux-g++ CONFIG+=qtquickcompiler
make qmake_all && make && make install
```

To use the Flipper as a normal user, run `./qFlipperAgent-x86_64.AppImage rules install` once.

**macOS**: Xcode, and Qt 6.3.1 and libusb from the [Flipper brew tap](https://github.com/flipperdevices/homebrew-flipper), and [dmgbuild](https://pypi.org/project/dmgbuild/), then `./build_mac.sh`.

## Work on it

    pwsh -File dev.ps1

Opens a live preview on Windows: saving a `.qml` file reloads the interface in the running app, saving C++ rebuilds and restarts it.

| Where | What |
| --- | --- |
| `application/components/ChatPanel.qml` | The chat and setup |
| `application/ai/aichat.cpp` | The conversation and running the tools |
| `application/ai/aitools.cpp` | The tools, their checks and the system prompt |
| `application/ai/installer.cpp` | Downloads, apps and ESP32 firmware |
| `application/ai/agentapps.cpp` | Finding and connecting AI apps |
| `application/ai/weblink.cpp` | The web link for cloud AI |
| `application/mcpserver.cpp`, `agentbridge.cpp` | The MCP server, and the program AI apps start |
| `application/ai/tests` | Tests |
| `application/imports/Theme` | Colors and the background text art |
| `backend`, `dfu`, `plugins`, `cli` | The Flipper connection, from qFlipper |

The color names are qFlipper's: "orange" is the main red, "red" is the amber for warnings. Self-update is off, as it would install the official qFlipper instead.

## Credits and license

Built on [qFlipper](https://github.com/flipperdevices/qFlipper) by Flipper Devices Inc., which provides the device connection, firmware updates and the foundation of the interface. Licensed under the [GNU GPL v3](LICENSE), like the original.

This is an independent community project, not made or endorsed by Flipper Devices. Flipper Zero, qFlipper and their logos belong to Flipper Devices Inc., the AI logos to [their owners](application/assets/gfx/ai/LICENSE.txt).
