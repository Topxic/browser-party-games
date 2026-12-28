#!/usr/bin/env bash
# Builds and tests everything the way CI does, and leaves the finished site in build/site.
# Run scripts/setup.sh once before. After an intended change of a game's picture:
#   PLR_UPDATE_GOLDEN=1 scripts/check.sh   (then look at tests/golden and commit it)
set -e
cd "$(dirname "$0")/.."
. "$HOME/emsdk/emsdk_env.sh" > /dev/null 2>&1
export NAGA_HOME="$HOME/.cargo"

mkdir -p build

echo "== Dependencies"
./conan-install.sh Release > build/conan.log 2>&1 && ./conan-install-web.sh >> build/conan.log 2>&1 ||
    { cat build/conan.log; exit 1; }

echo "== Desktop build and tests"
cmake --preset desktop-release
cmake --build --preset desktop-release --parallel "$(nproc)"
# Mesa's software renderer, which also drew the pictures in tests/golden.
LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a -s "-screen 0 1280x720x24" ctest --preset desktop-release

echo "== Web build"
cmake --preset web-release -DPLR_SHADERC="$PWD/build/desktop-release/tools/shaderc/plr-shaderc"
cmake --build --preset web-release --parallel "$(nproc)"
node web/build-site.mjs

echo "== Launch in a browser"
node tests/web/run.mjs
