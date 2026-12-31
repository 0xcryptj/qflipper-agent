# Installing qFlipper Agent, for AI agents

You are helping someone install [qFlipper Agent](https://github.com/0xcryptj/qflipper-agent), a desktop app that lets an AI work on their Flipper Zero over USB, and connect it to the AI app they are using. Everything takes one command.

## 1. Find the ID of their AI app

| AI app | ID |
| --- | --- |
| Claude Code | `claude-code` |
| Claude Desktop | `claude-desktop` |
| ChatGPT desktop, Codex | `codex` |
| Cursor, Grok Build | `cursor` |
| Grok Terminal | `grok` |
| Gemini CLI | `gemini` |
| Antigravity | `antigravity` |
| Windsurf | `windsurf` |
| Devin | `devin` |
| LM Studio | `lmstudio` |
| Muse Code | `muse` |
| VS Code | `vscode` |

Something else: leave the ID out, and see [Other apps](#other-apps).

## 2. Run the installer

Say first what will happen: it downloads the app from this repository's latest release, checks its checksum, installs it, and adds a server called `flipper` to the settings of their AI app. Replace `claude-code` with the ID.

**Windows 10 or 11, 64-bit** (PowerShell). It needs no administrator. If Windows asks for permission, it is for the driver that repairs a Flipper, or to remove a version before 2.4.0. Only the user can answer that:

```powershell
& ([scriptblock]::Create((irm https://raw.githubusercontent.com/0xcryptj/qflipper-agent/main/install.ps1))) claude-code
```

**macOS 11 or newer, and Linux on x86-64**. On Linux, the user is asked once for an administrator password, for the USB rules:

```sh
curl -fsSL https://raw.githubusercontent.com/0xcryptj/qflipper-agent/main/install.sh | sh -s -- claude-code
```

It is done when it prints that the AI app is connected. Running it again updates the app. Never ask for the user's password yourself. If your sandbox blocks the command, ask the user to run it in their own terminal.

## 3. Finish

1. Ask the user to plug in their Flipper Zero, unlock it, and close the official qFlipper and any other program that uses it.
2. AI apps load new servers when they start. Tell the user to start a new chat, or to restart the app, and then ask: "What's on my Flipper?"
3. The first request opens qFlipper Agent by itself. Changes to the Flipper wait there for the user's approval.

## If something goes wrong

- **The AI app was not found.** `qFlipperAgent --connect-agent` lists the IDs it finds on this computer. It can also be connected in the app: SETUP, then Your AI apps.
- **Linux does not see the Flipper.** Ask the user to run `~/.local/bin/qFlipperAgent rules install` in a terminal and to plug the Flipper in again.
- **Linux says something about FUSE.** Install the distribution's `fuse3` package.
- **The Flipper is not connected.** Try another USB cable, as some only charge.

Installed programs:

| System | Program |
| --- | --- |
| Windows | `%LOCALAPPDATA%\Programs\qFlipperAgent\qFlipperAgent.exe` |
| macOS | `/Applications/qFlipperAgent.app/Contents/MacOS/qFlipperAgent` |
| Linux | `~/.local/bin/qFlipperAgent` |

## Other apps

Any app that speaks MCP can start the program above with the argument `mcp`:

```json
{
  "mcpServers": {
    "flipper": {
      "command": "/path/to/qFlipperAgent",
      "args": ["mcp"]
    }
  }
}
```

An AI that runs in the cloud cannot do any of this itself. Guide the user through the [download page](https://github.com/0xcryptj/qflipper-agent/releases/latest) instead, then to SETUP in the app, where they can open a private web link for it.

## Uninstalling

- **Windows**: Settings, Apps, qFlipper Agent.
- **macOS**: run the program above with `--disconnect-agents`, then move the app to the Trash.
- **Linux**: run `~/.local/bin/qFlipperAgent --disconnect-agents` and `~/.local/bin/qFlipperAgent rules uninstall`, then delete that file, `~/.local/share/applications/qFlipperAgent.desktop` and `~/.local/share/icons/hicolor/512x512/apps/qFlipperAgent.png`.
