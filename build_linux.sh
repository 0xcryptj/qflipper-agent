#!/bin/bash
# Builds build/qFlipperAgent-x86_64.AppImage, in the container from docker/Dockerfile:
#   docker build -t qflipper-build docker && docker run --rm -v "$PWD:/project" qflipper-build

set -euxo pipefail

TARGET="qFlipperAgent"
PROJECT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="${BUILD_DIR:-$PROJECT_DIR/build}"
APP_DIR="$BUILD_DIR/AppDir"

rm -rf "$APP_DIR"
mkdir -p "$BUILD_DIR" && cd "$BUILD_DIR"

qmake "$PROJECT_DIR/qFlipper.pro" -spec linux-g++ "CONFIG+=release qtquickcompiler" PREFIX="$APP_DIR/usr"
make qmake_all
# make does not notice a new version number
find application cli -name "*.o" -delete
make -j"$(nproc)"
make install

# linuxdeploy expects every system to have libusb, which is not so. Qt loads OpenSSL by name, which it does not notice.
LIB_DIR="/usr/lib/x86_64-linux-gnu"

export QML_SOURCES_PATHS="$PROJECT_DIR/application"
export EXTRA_PLATFORM_PLUGINS="libqwayland-egl.so;libqwayland-generic.so;libqoffscreen.so"
export EXTRA_QT_MODULES="svg;waylandclient"
export LDAI_OUTPUT="$BUILD_DIR/$TARGET-x86_64.AppImage"

linuxdeploy-x86_64.AppImage --appdir="$APP_DIR" --plugin=qt --output=appimage \
    --custom-apprun="$PROJECT_DIR/installer-assets/appimage/AppRun" \
    --library="$LIB_DIR/libusb-1.0.so.0" \
    --library="$LIB_DIR/libssl.so.1.1" \
    --library="$LIB_DIR/libcrypto.so.1.1"

(cd "$BUILD_DIR" && sha256sum "$TARGET-x86_64.AppImage" > "$TARGET-x86_64.AppImage.sha256")
