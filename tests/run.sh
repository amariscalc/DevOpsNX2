#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src src/core.cpp src/providers.cpp tests/core_test.cpp -o "$tmp/core"
"$tmp/core"
if pkg-config --exists libcurl; then
  # pkg-config expansions intentionally contain separate compiler and linker flags.
  "${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src $(pkg-config --cflags libcurl) src/diagnostics.cpp tests/diagnostics_test.cpp $(pkg-config --libs libcurl) -o "$tmp/diag"
  "$tmp/diag" "$tmp/test-ca"
else
  echo "Skipping diagnostic lifecycle tests: libcurl development files missing"
fi
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src src/profiles.cpp tests/profiles_test.cpp -o "$tmp/profiles"
"$tmp/profiles" "$tmp/profiles.tsv"
