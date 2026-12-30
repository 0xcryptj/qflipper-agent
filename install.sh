#!/bin/sh
# Installs or updates qFlipper Agent on Linux and macOS, and connects an AI app to it:
#   curl -fsSL https://raw.githubusercontent.com/0xcryptj/qflipper-agent/main/install.sh | sh -s -- [claude-code | codex | gemini | ...]
set -eu

RELEASE="${QFLIPPER_AGENT_RELEASE:-https://github.com/0xcryptj/qflipper-agent/releases/latest/download}"
AGENT="${1:-}"

say() { printf '%s\n' "$*"; }
fail() { say "Error: $*" >&2; exit 1; }

# Everything is inside a function, so that a download that breaks off runs nothing
main() {
    case "$(uname -s)-$(uname -m)" in
        Linux-x86_64) FILE=qFlipperAgent-x86_64.AppImage ;;
        Darwin-*) fail "the Mac version is not ready yet, see https://github.com/0xcryptj/qflipper-agent#build" ;;
        *) fail "there is no ready-made build for $(uname -s) $(uname -m)" ;;
    esac

    TMP="$(mktemp -d)"
    trap cleanup EXIT

    say "Downloading $FILE..."
    curl -fL --retry 3 --progress-bar -o "$TMP/$FILE" "$RELEASE/$FILE" || fail "the download failed"
    curl -fsSL --retry 3 -o "$TMP/$FILE.sha256" "$RELEASE/$FILE.sha256" || fail "the download failed"

    if command -v sha256sum >/dev/null; then SUM="$(sha256sum "$TMP/$FILE")"; else SUM="$(shasum -a 256 "$TMP/$FILE")"; fi
    [ "${SUM%% *}" = "$(cut -d ' ' -f 1 "$TMP/$FILE.sha256")" ] || fail "the download is damaged, try again"

    if [ "$(uname -s)" = Linux ]; then install_linux; else install_mac; fi

    if [ -n "$AGENT" ]; then
        "$APP" --connect-agent "$AGENT" || say "The app is installed. Connect your AI in the app under SETUP."
    else
        say "Open the app and answer Yes for the AI apps that may use your Flipper."
    fi
}

cleanup() {
    [ -z "${MOUNT:-}" ] || hdiutil detach -quiet "$MOUNT" || true
    rm -rf "$TMP"
}

install_linux() {
    DATA="${XDG_DATA_HOME:-$HOME/.local/share}"
    APP="$HOME/.local/bin/qFlipperAgent"
    ICON_PATH="icons/hicolor/512x512/apps/qFlipperAgent.png"
    mkdir -p "$HOME/.local/bin" "$DATA/applications" "$(dirname "$DATA/$ICON_PATH")"

    chmod +x "$TMP/$FILE"
    (cd "$TMP" && "./$FILE" --appimage-extract "usr/share/$ICON_PATH" >/dev/null)
    cp "$TMP/squashfs-root/usr/share/$ICON_PATH" "$DATA/$ICON_PATH"
    # Moved into place, as a running copy cannot be overwritten
    cp "$TMP/$FILE" "$APP.new" && mv -f "$APP.new" "$APP"

    cat > "$DATA/applications/qFlipperAgent.desktop" <<END
[Desktop Entry]
Type=Application
Name=qFlipper Agent
Comment=Tell your Flipper what to do
Exec="$APP"
Icon=$DATA/$ICON_PATH
StartupWMClass=qFlipperAgent
Categories=Utility;Education;
Terminal=false
END
    say "Installed: $APP, and in your applications menu."

    if [ -d /etc/udev/rules.d ]; then
        say "Letting your user reach the Flipper over USB, which needs an administrator password once."
        "$APP" rules install || say "Without this the app does not see your Flipper."
    fi
}

install_mac() {
    MOUNT="$TMP/disk"
    hdiutil attach -quiet -nobrowse -readonly -mountpoint "$MOUNT" "$TMP/$FILE" || { MOUNT=; fail "the disk image does not open"; }

    DEST=/Applications
    [ -w "$DEST" ] || { DEST="$HOME/Applications"; mkdir -p "$DEST"; }
    rm -rf "$DEST/qFlipperAgent.app"
    cp -R "$MOUNT/qFlipperAgent.app" "$DEST/"
    APP="$DEST/qFlipperAgent.app/Contents/MacOS/qFlipperAgent"
    say "Installed: $DEST/qFlipperAgent.app"
}

main
