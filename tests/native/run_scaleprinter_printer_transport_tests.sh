#!/usr/bin/env sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
BIN=$(mktemp)
trap 'rm -f "$BIN"' EXIT HUP INT TERM
c++ -std=c++11 -Wall -Wextra -Werror -pedantic \
  "$ROOT/tests/native/scaleprinter_printer_transport_test.cpp" \
  -o "$BIN"
"$BIN"
echo "ScalePrinter printer transport tests: PASS"
