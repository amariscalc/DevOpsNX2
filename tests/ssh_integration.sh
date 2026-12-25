#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
pkg-config --exists libssh2
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread -DDEVOPS_HAVE_SSH2 -DDEVOPS_SSH_TEST_LOOPBACK -I src $(pkg-config --cflags libssh2) src/ssh_probe.cpp tests/ssh_integration.cpp $(pkg-config --libs libssh2) -o "$tmp/ssh-integration"
python3 tests/ssh_loopback.py "$tmp/ssh-integration"
