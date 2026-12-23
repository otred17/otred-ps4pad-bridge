#!/usr/bin/env bash
set -euo pipefail

echo "==> otred-ps4pad-bridge: Termux Setup & Test"
if ! command -v clang >/dev/null 2>&1 || ! command -v make >/dev/null 2>&1; then
  pkg update -y
  pkg install -y clang make
fi

make clean
make CC=clang test
make CC=clang demo

echo ""
echo "Ready! You can also test a custom hex packet with:"
echo '  ./build/ps4pad_cli xbox-bt bt "01 00 80 00 80 00 80 00 80 00 00 FF 03 01 01 08"'
