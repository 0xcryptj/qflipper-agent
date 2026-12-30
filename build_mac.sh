#!/bin/bash
# Builds build_mac/qFlipperAgent.dmg for Apple silicon and Intel.
# Needs Xcode, qmake from Qt 6.5 or newer (with Qt 5 Compatibility and Serial Port) in PATH, and: pip install dmgbuild
#   MAC_OS_SIGNING_KEY_ID, MAC_OS_SIGNING_USERNAME, MAC_OS_SIGNING_TEAM_ID, MAC_OS_SIGNING_PASSWORD
#   sign it with an Apple developer account. Without them macOS asks the user before the first start.

set -euxo pipefail

PROJECT="qFlipperAgent"
PROJECT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="$PROJECT_DIR/build_mac"
APP="$BUILD_DIR/$PROJECT.app"
ARCHS="x86_64 arm64"
export MACOSX_DEPLOYMENT_TARGET="11.0"

LIBUSB_VERSION="1.0.27"
LIBUSB_SHA256="ffaa41d741a8a3bee244ac8e54a72ea05bf2879663c098c82fc5757853441575"

rm -rf "$BUILD_DIR"
mkdir "$BUILD_DIR" && cd "$BUILD_DIR"

# Homebrew only has it for the Mac it runs on
curl -fsSL -o libusb.tar.bz2 "https://github.com/libusb/libusb/releases/download/v$LIBUSB_VERSION/libusb-$LIBUSB_VERSION.tar.bz2"
echo "$LIBUSB_SHA256  libusb.tar.bz2" | shasum -a 256 -c
tar -xjf libusb.tar.bz2
(
    cd "libusb-$LIBUSB_VERSION"
    ./configure --prefix="$BUILD_DIR/deps" --disable-static --disable-dependency-tracking \
        CFLAGS="-O2 -arch x86_64 -arch arm64" LDFLAGS="-arch x86_64 -arch arm64"
    make "-j$(sysctl -n hw.ncpu)"
    make install
)
export PKG_CONFIG_PATH="$BUILD_DIR/deps/lib/pkgconfig"

qmake "$PROJECT_DIR/qFlipper.pro" -spec macx-clang CONFIG+="release qtquickcompiler" \
    QMAKE_APPLE_DEVICE_ARCHS="$ARCHS" QMAKE_MACOSX_DEPLOYMENT_TARGET="$MACOSX_DEPLOYMENT_TARGET"
make qmake_all
make "-j$(sysctl -n hw.ncpu)"
make install

# Copies Qt and libusb into the app
macdeployqt "$APP" -qmldir="$PROJECT_DIR/application" -executable="$APP/Contents/MacOS/$PROJECT-cli" -verbose=1

for FILE in "$APP/Contents/MacOS/"* "$APP/Contents/Frameworks/"*.dylib; do
    # shellcheck disable=SC2086
    lipo "$FILE" -verify_arch $ARCHS
    if otool -L "$FILE" | grep -E "^\s+($BUILD_DIR|/opt/homebrew|/usr/local)"; then
        echo "$FILE needs a library that is only on this computer"
        exit 1
    fi
done

# Apple silicon runs nothing without a signature, "-" is one without an account
xattr -cr "$APP"
if [ -n "${MAC_OS_SIGNING_KEY_ID:-}" ]; then
    codesign --force --deep --options=runtime --timestamp -s "$MAC_OS_SIGNING_KEY_ID" "$APP"
    ditto -c -k --keepParent "$APP" "$PROJECT.zip"
    xcrun notarytool submit --wait --apple-id "$MAC_OS_SIGNING_USERNAME" --team-id "$MAC_OS_SIGNING_TEAM_ID" \
        --password "$MAC_OS_SIGNING_PASSWORD" "$PROJECT.zip"
    xcrun stapler staple "$APP"
else
    codesign --force --deep -s - "$APP"
fi
codesign --verify --deep --strict "$APP"

dmgbuild -s "$PROJECT_DIR/installer-assets/macos/dmgbuild-config.py" -D "app=$PROJECT.app" "qFlipper Agent" "$PROJECT.dmg"
shasum -a 256 "$PROJECT.dmg" > "$PROJECT.dmg.sha256"
