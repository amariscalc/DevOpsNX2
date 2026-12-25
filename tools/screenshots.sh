#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
mkdir -p docs/screenshots
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I src src/ui.cpp src/cloud_inventory.cpp src/cloud_connection.cpp src/cluster_access.cpp src/cluster_live.cpp src/cluster_detail.cpp src/cluster_snapshot.cpp src/github_state.cpp src/command_palette.cpp src/catalog.cpp src/core.cpp src/providers.cpp src/profiles.cpp tools/preview.cpp -o "$tmp/preview"
"$tmp/preview" "$tmp"
python3 - "$tmp" <<'PY'
from PIL import Image
from pathlib import Path
import sys
for p in Path(sys.argv[1]).glob('*.ppm'):
    Image.open(p).save(Path('docs/screenshots')/(p.stem+'.png'),optimize=True)
PY
