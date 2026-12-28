#!/bin/sh
set -eu
cd "$(dirname "$0")"
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
for t in test_pool62 test_tx60 test_wrappers62 test_glue62 test_literal62 test_full62 test_m63 test_m65 test_m65_probe test_m66_core test_m67_state test_m72 test_m73 test_m75 test_m75_report test_m76 test_m77 test_m78 test_m79; do
  for san in '' '-fsanitize=undefined -fno-sanitize-recover=all'; do
    g++ -std=c++17 -O2 -Wall -Wextra -Werror -Wno-unused-function -Wno-misleading-indentation $san -I../M68Wpa -I. "$t.cpp" -o "$d/test"
    "$d/test"
  done
done
