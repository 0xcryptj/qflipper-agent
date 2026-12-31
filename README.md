# qFlipper Agent

**Talk to your Flipper Zero.**

Plug it in, say what you want, and an AI does it on the device over USB: finding files, writing scripts, installing apps, flashing ESP32 boards. Use Claude, ChatGPT, Grok, Gemini, or a free AI that runs on your own computer.

[**Install with your AI**](#let-your-ai-do-it) · [**Download**](#or-download-it) · [What it can do](#what-it-can-do) · [Connect an AI](#connect-an-ai) · [Build it](#build)

![qFlipper Agent: a local AI opens the Infrared app on a connected Flipper Zero and reads its menu](screenshot.png)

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

### Let your AI do it

Open your AI app, copy its box and paste it in. It installs qFlipper Agent and connects itself, on Windows, macOS or Linux.

<details open>
<summary><b>Claude Code</b></summary>

```text
Install qFlipper Agent on this computer and connect it to Claude Code, so you can work on my Flipper Zero.
Follow https://raw.githubusercontent.com/0xcryptj/qflipper-agent/main/INSTALL.md with the ID claude-code.
Tell me before Windows, macOS or Linux asks me for permission, and what to do when you are done.
```

</details>

<details>
<summary><b>ChatGPT / Codex</b></summary>

In the ChatGPT desktop app, use Codex. Allow the command when it asks to run outside its sandbox.

```text
Install qFlipper Agent on this computer and connect it to ChatGPT and Codex, so you can work on my Flipper Zero.
Follow https://raw.githubusercontent.com/0xcryptj/qflipper-agent/main/INSTALL.md with the ID codex.
Tell me before Windows, macOS or Linux asks me for permission, and what to do when you are done.
```

</details>

<details>
<summary><b>Cursor / Grok Build</b></summary>

Use agent mode.

```text
Install qFlipper Agent on this computer and connect it to Cursor / Grok Build, so you can work on my Flipper Zero.
Follow https://raw.githubusercontent.com/0xcryptj/qflipper-agent/main/INSTALL.md with the ID cursor.
Tell me before Windows, macOS or Linux asks me for permission, and what to do when you are done.
```

</details>

<details>
<summary><b>Grok Terminal</b></summary>

```text
Install qFlipper Agent on this computer and connect it to Grok Terminal, so you can work on my Flipper Zero.
Follow https://raw.githubusercontent.com/0xcryptj/qflipper-agent/main/INSTALL.md with the ID grok.
Tell me before Windows, macOS or Linux asks me for permission, and what to do when you are done.
```

</details>

<details>
<summary><b>Gemini CLI</b></summary>

```text
Install qFlipper Agent on this computer and connect it to Gemini CLI, so you can work on my Flipper Zero.
Follow https://raw.githubusercontent.com/0xcryptj/qflipper-agent/main/INSTALL.md with the ID gemini.
Tell me before Windows, macOS or Linux asks me for permission, and what to do when you are done.
```

</details>

<details>
<summary><b>Antigravity, Windsurf, Devin, Muse Code or VS Code</b></summary>

```text
Install qFlipper Agent on this computer and connect it to this app, so you can work on my Flipper Zero.
Follow https://raw.githubusercontent.com/0xcryptj/qflipper-agent/main/INSTALL.md with the ID from its table that fits this app.
Tell me before Windows, macOS or Linux asks me for permission, and what to do when you are done.
```

</details>

<details>
<summary><b>Claude Desktop</b></summary>

It cannot run programs itself, so it walks you through it.

```text
Help me install qFlipper Agent, so you can work on my Flipper Zero from Claude Desktop.
Read https://raw.githubusercontent.com/0xcryptj/qflipper-agent/main/INSTALL.md and use the ID claude-desktop.
Ask which system I have, then give me the one command to paste and tell me where to paste it. Go one step at a time.
```

</details>

<details>
<summary><b>LM Studio</b></summary>

Local models cannot read web pages on their own. Paste this in PowerShell, or use the [Mac and Linux command](#or-do-it-yourself) with `lmstudio`.

```text
& ([scriptblock]::Create((irm https://raw.githubusercontent.com/0xcryptj/qflipper-agent/main/install.ps1))) lmstudio
```

</details>

<details>
<summary><b>Grok Bot, Muse, or any AI website</b></summary>

These connect through a web link, see [below](#use-grok-bot-muse-or-an-ai-website-experimental).

```text
Help me install qFlipper Agent, so you can work on my Flipper Zero.
Read https://raw.githubusercontent.com/0xcryptj/qflipper-agent/main/INSTALL.md. You run in the cloud and cannot do it yourself, so ask which system I have and guide me one step at a time.
When the app is open, show me how to turn on the private web link under SETUP.
```

</details>

What it follows is in [INSTALL.md](INSTALL.md), so you can read it first.

### Or do it yourself

**Windows 10 or 11**, in PowerShell:

```powershell
irm https://raw.githubusercontent.com/0xcryptj/qflipper-agent/main/install.ps1 | iex
```

This way there is no warning about an unknown publisher, and no administrator is needed. Windows may ask once whether its own driver tool can add the driver that repairs a Flipper. Everything else works without it.

**macOS and Linux**, in a terminal:

```sh
curl -fsSL https://raw.githubusercontent.com/0xcryptj/qflipper-agent/main/install.sh | sh
```

Run it again to update. To connect an AI app in the same go, add its [ID](INSTALL.md#1-find-the-id-of-their-ai-app): `| sh -s -- claude-code`.

### Or download it

| System | File | First start |
| --- | --- | --- |
| Windows 10 and 11, 64-bit | [qFlipperAgentSetup-64bit.exe](../../releases/latest/download/qFlipperAgentSetup-64bit.exe) | If Windows shows "Windows protected your PC": **More info**, **Run anyway**. The command above avoids this |
| macOS 11 or newer, Apple silicon and Intel | [qFlipperAgent.dmg](../../releases/latest/download/qFlipperAgent.dmg) | Drag it to Applications and open it. If macOS blocks it: **System Settings**, **Privacy & Security**, **Open Anyway** |
| Linux, x86-64 | [qFlipperAgent-x86_64.AppImage](../../releases/latest/download/qFlipperAgent-x86_64.AppImage) | Allow it to run: right-click, **Properties**, **Executable as Program** (or `chmod +x`). Open it, and enter your password once so it can reach the Flipper |

The files are not signed with a paid developer account, which is why Windows and macOS ask. The commands above check the download against its checksum instead.

GitHub signs a public proof that each file was built from this repository and not changed since. Check it with the [GitHub CLI](https://cli.github.com):

```sh
gh attestation verify qFlipperAgentSetup-64bit.exe --repo 0xcryptj/qflipper-agent
```

It installs next to the official qFlipper and leaves that alone.

Every version is built, installed and started automatically on all three systems. With a real Flipper it has been used on Windows 10 so far, so reports from Mac and Linux are very welcome.

## Connect an AI

Pick whichever suits you. No config files, no terminal.

![Choosing an AI, and connecting the AI apps on this computer](docs/setup.png)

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
- **Local AI only**: one switch below the chat locks out every online AI and connected app, so only the model on your computer can use the Flipper.
- With a local AI, your files and screen stay on your computer. With a hosted one, whatever it reads goes to that provider.
- The web link is off until you turn it on, changes every time, and ends with the app. Whoever has it can read the Flipper's files and screen.

Only use it on devices and networks you own or may test.

## Build

Clone with submodules:

```sh
git clone --recursive https://github.com/0xcryptj/qflipper-agent.git
```

**Windows**: Visual Studio Build Tools, Qt 6.4.2 (MSVC) and [NSIS](https://nsis.sourceforge.io) 3.11, then `build_windows.bat`. The result is `build\qFlipperAgentSetup-64bit.exe`. `QT_DIR` and `NSIS` point to other locations, `SIGNING_TOOL` signs the result.

**Linux**: with Docker, the result is `build/qFlipperAgent-x86_64.AppImage`.

```sh
docker build -t qflipper-build docker
docker run --rm -v "$PWD:/project" qflipper-build
```

Or without a package, with Qt 6.3 or newer (base, tools, serialport, declarative, svg, wayland, qt5-compat), libusb and zlib:

```sh
mkdir build && cd build
qmake6 ../qFlipper.pro PREFIX=/path/to/install -spec linux-g++ CONFIG+=qtquickcompiler
make qmake_all && make && make install
```

**macOS**: Xcode, Qt 6.5.3 with Qt 5 Compatibility and Serial Port, and [dmgbuild](https://pypi.org/project/dmgbuild/), then `./build_mac.sh`. The result is `build_mac/qFlipperAgent.dmg`, for Apple silicon and Intel.

[build.yml](.github/workflows/build.yml) does all of this on GitHub, and `smoke_test.py` checks an installed copy.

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
