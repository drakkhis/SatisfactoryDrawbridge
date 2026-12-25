#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "${SCRIPT_DIR}/env.sh"

mkdir -p "${BUILD_DIR}"

echo "=== [1/3] Compiling & running standalone C++20 drawbridge core tests ==="
g++ -std=c++20 -Wall -Wextra -Werror \
  -I "${PLUGIN_DIR}/Source/${MOD_NAME}/Public" \
  "${PLUGIN_DIR}/Tests/test_drawbridge_core.cpp" \
  -o "${BUILD_DIR}/test_drawbridge_core"
"${BUILD_DIR}/test_drawbridge_core"

echo "=== [2/3] Validating UE import manifest (if present) ==="
MANIFEST="${REPO_ROOT}/assets/packs/manifests/ue_import_manifest.json"
IMPORTER="/home/drakkhis/.gemini/config/plugins/satisfactory-overhaul-kit/skills/satisfactory-visual-overhaul/scripts/ue_import_pipeline.py"
if [[ -f "${MANIFEST}" ]]; then
  python3 "${IMPORTER}" \
    --repo-root "${REPO_ROOT}" \
    --mod-name "${MOD_NAME}" \
    --validate-only \
    --manifest "${MANIFEST}"
fi

echo "=== [3/3] Checking Content/ purity ==="
STRAY_COUNT="$(find "${PLUGIN_DIR}/Content" -type f ! \( -name '*.uasset' -o -name '*.umap' \) | wc -l)"
if [[ "${STRAY_COUNT}" -ne 0 ]]; then
  echo "ERROR: Found ${STRAY_COUNT} non-UE files inside ${PLUGIN_DIR}/Content/!" >&2
  find "${PLUGIN_DIR}/Content" -type f ! \( -name '*.uasset' -o -name '*.umap' \) >&2
  exit 1
fi
echo "All tests, manifest checks, and content purity checks passed."
