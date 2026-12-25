#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "${SCRIPT_DIR}/env.sh"

MANIFEST="${1:-${REPO_ROOT}/assets/packs/manifests/ue_import_manifest.json}"
IMPORTER="/home/drakkhis/.gemini/config/plugins/satisfactory-overhaul-kit/skills/satisfactory-visual-overhaul/scripts/ue_import_pipeline.py"

echo "=== [1/2] Validating manifest offline: ${MANIFEST} ==="
python3 "${IMPORTER}" \
  --repo-root "${REPO_ROOT}" \
  --mod-name "${MOD_NAME}" \
  --validate-only \
  --manifest "${MANIFEST}"

echo "=== [2/2] Running headless UnrealEditor-Cmd import ==="
# Note: -DisablePlugins=LaserPointer prevents sibling-plugin EnhancedInput/startup
# hangs under unattended -NullRHI commandlets in the shared SML Starter Project.
UE_REPO_ROOT="${REPO_ROOT}" \
UE_MOD_NAME="${MOD_NAME}" \
UE_MANIFEST="${MANIFEST}" \
"${UE_EDITOR_CMD}" "${UPROJECT}" \
  ${UE_HEADLESS_FLAGS} \
  -run=pythonscript \
  -script="${IMPORTER}"

echo "=== Checking Content/ purity ==="
STRAY_COUNT="$(find "${PLUGIN_DIR}/Content" -type f ! \( -name '*.uasset' -o -name '*.umap' \) | wc -l)"
if [[ "${STRAY_COUNT}" -ne 0 ]]; then
  echo "ERROR: Found ${STRAY_COUNT} non-UE files inside ${PLUGIN_DIR}/Content/!" >&2
  find "${PLUGIN_DIR}/Content" -type f ! \( -name '*.uasset' -o -name '*.umap' \) >&2
  exit 1
fi
echo "Headless UE5 asset import complete and Content/ is strictly pure."
