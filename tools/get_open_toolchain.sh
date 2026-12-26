#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Everything the firmware package needs besides this repository, for Linux x86-64: the open compiler
# (pi32v2-llvm), the update loader (from FM-1 Windsynth 0.1.2's release) and three JieLi SDK files, each checked
# by SHA-256. Source it to have the three variables tools/build.py reads:
#   . tools/get_open_toolchain.sh [DIR]      (default: ~/fm1-toolchain)
# In GitHub Actions it also writes them to $GITHUB_ENV.
fm1_get() {     # URL SHA256 FILE
    [ -f "$3" ] && echo "$2  $3" | sha256sum -c --quiet - 2>/dev/null && return 0
    curl -fL --retry 3 -sS -o "$3.part" "$1" && echo "$2  $3.part" | sha256sum -c --quiet - && mv "$3.part" "$3"
}
FM1_DIR="${1:-$HOME/fm1-toolchain}"
FM1_V=pi32v2-llvm-23.1.8-2-linux-x64
mkdir -p "$FM1_DIR" && FM1_DIR="$(cd "$FM1_DIR" && pwd)" &&
fm1_get "https://github.com/jvitkauskas/pi32v2-llvm/releases/download/pi32v2-23.1.8-2/$FM1_V.tar.xz" \
    8d56aeb31eb3ea3ac9e75e103253961330e5fa3993469f5dc0b27ad9631902ef "$FM1_DIR/$FM1_V.tar.xz" &&
fm1_get "https://github.com/jcroft/fm1-windsynth/releases/download/v0.1.2/windsynth-0.1.2.fwsc" \
    005a148ca444b2bbbeae928d6fd3f070a1dd7492e2990537dbc12b543896ebe8 "$FM1_DIR/windsynth-0.1.2.fwsc" &&
{ [ -x "$FM1_DIR/$FM1_V/bin/clang" ] || tar -xJf "$FM1_DIR/$FM1_V.tar.xz" -C "$FM1_DIR"; } &&
sh tools/get_sdk.sh "$FM1_DIR/sdk" &&
export PI32V2_LLVM="$FM1_DIR/$FM1_V" PI32V2_LOADER="$FM1_DIR/windsynth-0.1.2.fwsc" AC79_SDK="$FM1_DIR/sdk" &&
{ [ -z "${GITHUB_ENV:-}" ] || printf 'PI32V2_LLVM=%s\nPI32V2_LOADER=%s\nAC79_SDK=%s\n' "$PI32V2_LLVM" "$PI32V2_LOADER" "$AC79_SDK" >> "$GITHUB_ENV"; } &&
echo "PI32V2_LLVM=$PI32V2_LLVM PI32V2_LOADER=$PI32V2_LOADER AC79_SDK=$AC79_SDK"
