#!/bin/bash
# Runs a click script against the local test build, with its own made-up clips. Pictures land in out/home/shots. Usage: dev/shots.sh script.txt
cd "$(dirname "$0")/.."; export NABBED_HOME="$(cygpath -w "$PWD/out/home")" NABBED_DEV=1; mkdir -p out/home
if [ ! -d out/home/clips ]; then set -e; printf 'samples\n' > out/home/make.txt; NABBED_SCRIPT="$(cygpath -w out/home/make.txt)" timeout 100 out/dev/Nabbed.exe; fi
NABBED_SCRIPT="$(cygpath -w "$1")" timeout ${T:-90} out/dev/Nabbed.exe; echo "exit $?"
