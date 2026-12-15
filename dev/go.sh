#!/bin/bash
# build (optional names after --), then run a click script
cd "$(dirname "$0")/.."; cmd //c "dev\\build.bat $2" > out/build.log 2>&1; grep -E 'error|BUILD|LNK' out/build.log | cut -c1-330 | head -${E:-25}; grep -q 'BUILD OK' out/build.log || exit 1; [ -n "$1" ] && bash dev/shots.sh "$1"
