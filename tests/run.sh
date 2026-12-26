#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src src/core.cpp src/catalog.cpp src/providers.cpp tests/core_test.cpp -o "$tmp/core"
"$tmp/core"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src src/command_palette.cpp src/core.cpp src/catalog.cpp src/providers.cpp tests/palette_test.cpp -o "$tmp/palette"
"$tmp/palette"
if pkg-config --exists libcurl; then
  # pkg-config expansions intentionally contain separate compiler and linker flags.
  "${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src $(pkg-config --cflags libcurl) src/diagnostics.cpp src/cloud_connection.cpp tests/diagnostics_test.cpp $(pkg-config --libs libcurl) -o "$tmp/diag"
  "$tmp/diag" "$tmp/test-ca"
  "${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src $(pkg-config --cflags libcurl) src/github_lookup.cpp src/github_session.cpp src/github_state.cpp tests/github_test.cpp $(pkg-config --libs libcurl) -o "$tmp/github"
  "$tmp/github" "$tmp/github-ca-fixture"
  "${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src $(pkg-config --cflags libcurl) src/cluster_access.cpp src/cluster_live.cpp src/cluster_detail.cpp src/cluster_review.cpp src/cloud_connection.cpp src/profiles.cpp src/github_session.cpp src/github_lookup.cpp src/github_state.cpp tests/cluster_review_test.cpp $(pkg-config --libs libcurl) -o "$tmp/review"
  "$tmp/review"
  "${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src $(pkg-config --cflags libcurl) src/cluster_login.cpp src/cluster_review.cpp src/cluster_access.cpp src/cluster_live.cpp src/cluster_detail.cpp src/cloud_connection.cpp src/profiles.cpp src/github_session.cpp src/github_lookup.cpp src/github_state.cpp tests/cluster_login_test.cpp $(pkg-config --libs libcurl) -o "$tmp/login"
  "$tmp/login"
else
  echo "Skipping diagnostic lifecycle tests: libcurl development files missing"
fi
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src src/profiles.cpp src/cloud_connection.cpp tests/profiles_test.cpp -o "$tmp/profiles"
"$tmp/profiles" "$tmp/profiles.tsv"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src src/ssh_probe.cpp tests/ssh_test.cpp -o "$tmp/ssh-disabled"
"$tmp/ssh-disabled"
if pkg-config --exists libssh2; then
  "${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -DDEVOPS_HAVE_SSH2 -I src $(pkg-config --cflags libssh2) src/ssh_probe.cpp tests/ssh_test.cpp $(pkg-config --libs libssh2) -o "$tmp/ssh-enabled"
  "$tmp/ssh-enabled"
else
  echo "Skipping SSH-enabled tests: libssh2 development files missing"
fi
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src src/cluster_snapshot.cpp tests/cluster_test.cpp -o "$tmp/cluster"
"$tmp/cluster" "$tmp/cluster.tsv"
PYTHONDONTWRITEBYTECODE=1 python3 tests/cluster_export_test.py
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src src/cluster_access.cpp src/cluster_live.cpp src/cluster_detail.cpp tests/cluster_access_test.cpp -o "$tmp/access"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src src/cluster_access.cpp src/cluster_live.cpp src/cluster_detail.cpp tests/cluster_live_test.cpp -o "$tmp/live"
"$tmp/live"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src src/cluster_access.cpp src/cluster_live.cpp src/cluster_detail.cpp tests/cluster_detail_test.cpp -o "$tmp/detail"
"$tmp/detail"
"$tmp/access"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src src/ui.cpp src/cloud_inventory.cpp src/cloud_connection.cpp src/cluster_access.cpp src/cluster_live.cpp src/cluster_detail.cpp src/cluster_snapshot.cpp src/github_state.cpp src/command_palette.cpp src/core.cpp src/catalog.cpp src/providers.cpp src/profiles.cpp tests/ui_test.cpp -o "$tmp/ui"
"$tmp/ui"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src src/cloud_inventory.cpp src/cloud_connection.cpp tests/cloud_test.cpp -o "$tmp/cloud"
PYTHONDONTWRITEBYTECODE=1 python3 tests/cloud_export_test.py "$tmp"
"$tmp/cloud" "$tmp/cloud.tsv" "$tmp/aws-export.tsv" "$tmp/azure-export.tsv"
PYTHONDONTWRITEBYTECODE=1 python3 tests/nro_test.py
