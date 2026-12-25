#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src src/core.cpp src/providers.cpp tests/core_test.cpp -o "$tmp/core"
"$tmp/core"
