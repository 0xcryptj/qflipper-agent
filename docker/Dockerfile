FROM python:3.12-slim AS qt
RUN pip install --no-cache-dir aqtinstall==3.3.0 \
    && python -m aqt install-qt linux desktop 6.4.2 gcc_64 -m qt5compat qtserialport -O /opt/qt

# Old on purpose: an AppImage runs on systems as old as the one it was built on, and newer
FROM ubuntu:20.04

RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    build-essential ca-certificates curl file git patchelf pkg-config \
    libdbus-1-3 libegl-dev libfontconfig1 libgl-dev libglib2.0-0 libopengl-dev libssl1.1 libusb-1.0-0-dev libvulkan-dev \
    libwayland-cursor0 libwayland-egl1 libx11-xcb1 libxcb-glx0 libxcb-icccm4 libxcb-image0 libxcb-keysyms1 libxcb-randr0 \
    libxcb-render-util0 libxcb-shape0 libxcb-sync1 libxcb-xfixes0 libxcb-xinerama0 libxcb-xkb1 \
    libxkbcommon-dev libxkbcommon-x11-0 zlib1g-dev \
    && rm -rf /var/lib/apt/lists/*

COPY --from=qt /opt/qt /opt/qt

# There is no FUSE while building
ENV APPIMAGE_EXTRACT_AND_RUN=1 PATH="/opt/qt/6.4.2/gcc_64/bin:${PATH}"

RUN cd /usr/local/bin \
    && curl -fsSLO https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20250213-2/linuxdeploy-x86_64.AppImage \
    && curl -fsSLO https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/1-alpha-20250213-1/linuxdeploy-plugin-qt-x86_64.AppImage \
    && chmod +x linuxdeploy*

RUN git config --global --add safe.directory '*'

WORKDIR /project
CMD ["./build_linux.sh"]
