#!/usr/bin/env bash
# 本地离线构建脚本 —— 使用本机已编译好的 raylib 6.0 静态库（无需联网 FetchContent）
# 用法：bash build_local.sh
set -e
ROOT="$(cd "$(dirname "$0")" && pwd)"
MINGW="/c/Program Files (x86)/Dev-Cpp/MinGW64/bin"
RAYLIB_SRC="${RAYLIB_SRC:-/tmp/raylib-build/raylib/src}"
OUT="$ROOT/build"
mkdir -p "$OUT"

export PATH="$MINGW:$PATH"
GXX="g++.exe"

"$GXX" -std=c++11 -O2 -I "$ROOT/src" -I "$RAYLIB_SRC" \
    "$ROOT/main.cpp" \
    "$ROOT/src/maze.cpp" "$ROOT/src/pathfind.cpp" "$ROOT/src/render.cpp" \
    "$ROOT/src/particles.cpp" "$ROOT/src/maze_gen.cpp" "$ROOT/src/ui_theme.cpp" \
    "$ROOT/src/game.cpp" \
    "$RAYLIB_SRC/libraylib.a" \
    -static-libgcc -static-libstdc++ -static \
    -lopengl32 -lgdi32 -lwinmm -lshell32 -lws2_32 -lole32 -luuid \
    -o "$OUT/game.exe"

rm -rf "$OUT/res"
cp -r "$ROOT/res" "$OUT/res"
echo "OK -> $OUT/game.exe"
