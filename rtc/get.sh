#!/bin/bash
# Fetches the two libraries at exact commits and builds them. Usage: rtc/get.sh OUT [cmake options]. Skips what's already there.
set -e; cd "$(dirname "$0")/.."; O=$1; shift; S=out/rtc-src; mkdir -p "$S" "$O"
get() { if [ "$(git -C "$S/$1" rev-parse HEAD 2>/dev/null)" != "$3" ]; then rm -rf "$S/$1"; git init -q "$S/$1"; git -C "$S/$1" fetch -q --depth 1 "$2" "$3"; git -C "$S/$1" checkout -q FETCH_HEAD; git -C "$S/$1" submodule update -q --init --recursive --depth 1; fi; }
get ldc https://github.com/paullouisageneau/libdatachannel.git af4d275e6a61ba3da7ed83dec8d2edb63f51a2bc
get mbed https://github.com/Mbed-TLS/mbedtls.git 82e69999f91126589a28b70dd75b69fbcabe2711
cmake -S rtc -B "$O" -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel -DLDC_DIR="${PWDW:-$PWD}/$S/ldc" -DMBED_DIR="${PWDW:-$PWD}/$S/mbed" "$@" > "$O/log.txt" 2>&1 && cmake --build "$O" --target rtc >> "$O/log.txt" 2>&1 || { tail -40 "$O/log.txt"; exit 1; }
ls "$O/lib"
