#!/bin/bash
# Fetches the two libraries at exact commits and builds them. Usage: rtc/get.sh OUT [cmake options]. Does nothing when OUT already matches this file.
set -e; cd "$(dirname "$0")/.."; O=$1; W=$(cat rtc/get.sh rtc/CMakeLists.txt | tr -d '\r' | sha256sum; echo "$*"); [ "$(cat "$O/made" 2>/dev/null)" = "$W" ] && exit 0
shift; S=out/rtc-src; rm -rf "$O"; mkdir -p "$S" "$O"; D=$(cygpath -m "$PWD" 2>/dev/null || echo "$PWD")
get() { [ "$(cat "$S/$1.got" 2>/dev/null)" = "$3" ] && [ -d "$S/$1" ] && return; rm -rf "$S/$1" "$S/$1.got"; git init -q "$S/$1"; git -C "$S/$1" fetch -q --depth 1 "$2" "$3"; git -C "$S/$1" checkout -q FETCH_HEAD; git -C "$S/$1" submodule update -q --init --recursive --depth 1; echo "$3" > "$S/$1.got"; }
get ldc https://github.com/paullouisageneau/libdatachannel.git af4d275e6a61ba3da7ed83dec8d2edb63f51a2bc
get mbed https://github.com/Mbed-TLS/mbedtls.git 82e69999f91126589a28b70dd75b69fbcabe2711
cmake -S rtc -B "$O" -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel -DLDC_DIR="$D/$S/ldc" -DMBED_DIR="$D/$S/mbed" "$@" > "$O/log.txt" 2>&1 && cmake --build "$O" --target rtc >> "$O/log.txt" 2>&1 || { tail -40 "$O/log.txt"; exit 1; }
echo "$W" > "$O/made"
