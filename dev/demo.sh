#!/bin/bash
# Opens the local test build in a real window, with made-up clips and its own settings. Your installed Nabbed isn't involved. Usage: dev/demo.sh
cd "$(dirname "$0")/.."; export NABBED_HOME="$(cygpath -w "$PWD/out/home")" NABBED_DEV=1 NABBED_DEMO=1; out/dev/Nabbed.exe
