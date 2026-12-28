#!/bin/sh
# Installs the tools the build needs: Emscripten, Naga, Conan and system packages. Skips what is
# there, so it can run any time. For Ubuntu; CI and Claude's cloud environment both use it.
set -e
CONAN_VERSION=2.32.0
NAGA_VERSION=29.0.4
EMSDK_VERSION=6.0.13 # as in plr-engine
EMSDK_DIR="$HOME/emsdk"

packages="xvfb mesa-utils libgl-dev libgl1-mesa-dev libx11-dev libx11-xcb-dev libxrandr-dev libxinerama-dev
    libxcursor-dev libxi-dev libxkbcommon-dev libxext-dev libxfixes-dev libxrender-dev libxcb1-dev uuid-dev"
sudo=$([ "$(id -u)" = 0 ] || echo sudo)
if ! dpkg -s $packages > /dev/null 2>&1; then
    # A package source that cannot be reached is no problem if the packages come from another one.
    $sudo apt-get update || true
    $sudo apt-get install -y --no-install-recommends $packages
fi

[ "$(conan --version 2> /dev/null)" = "Conan version $CONAN_VERSION" ] ||
    pip install "conan==$CONAN_VERSION" || pip install --break-system-packages "conan==$CONAN_VERSION"
conan profile path default > /dev/null 2>&1 || conan profile detect
conf="$(conan config home)/global.conf"
grep -qs 'system.package_manager:mode' "$conf" ||
    printf 'tools.system.package_manager:mode=install\ntools.system.package_manager:sudo=%s\n' \
        "$([ -n "$sudo" ] && echo True || echo False)" >> "$conf"

[ "$("$HOME/.cargo/bin/naga" --version 2> /dev/null)" = "$NAGA_VERSION" ] ||
    cargo install naga-cli --version "=$NAGA_VERSION" --locked

if [ ! -f "$EMSDK_DIR/upstream/.installed-$EMSDK_VERSION" ]; then
    rm -rf "$EMSDK_DIR"
    git clone --quiet --depth 1 --branch "$EMSDK_VERSION" https://github.com/emscripten-core/emsdk.git "$EMSDK_DIR"
    "$EMSDK_DIR/emsdk" install "$EMSDK_VERSION"
    "$EMSDK_DIR/emsdk" activate "$EMSDK_VERSION"
    touch "$EMSDK_DIR/upstream/.installed-$EMSDK_VERSION"
fi
