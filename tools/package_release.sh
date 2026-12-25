#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "${SCRIPT_DIR}/env.sh"

ARCHIVE_SRC="${SML_ROOT}/Saved/ArchivedPlugins/${MOD_NAME}"

echo "=== [1/3] Running C++20 unit tests & checks ==="
"${REPO_ROOT}/tools/run_tests.sh"

echo "=== [2/3] Packaging ${MOD_NAME} for Windows, WindowsServer, LinuxServer ==="
# Note: -ubtargs="-DisablePlugin=SatisfactoryForge" excludes the unrelated Client-Only
# sibling plugin in the shared SML Starter Project during FactoryServer-Linux-Shipping
# builds without altering any sibling mod or shared Starter Project file.
UE_WINE_MSVC="${UE_WINE_MSVC}" \
WINE_MSVC_SHORT_PREFIX="${SML_ROOT}" \
WINE_MSVC_SHORT_DRIVE="s" \
"${UE_RUN_UAT}" \
  -ScriptsForProject="${UPROJECT}" \
  PackagePlugin \
  -project="${UPROJECT}" \
  -clientconfig=Shipping \
  -serverconfig=Shipping \
  -utf8output \
  -DLCName="${MOD_NAME}" \
  -build \
  -ubtargs="-DisablePlugin=SatisfactoryForge" \
  -platform=Win64 \
  -server \
  -serverplatform=Win64+Linux \
  -nocompileeditor \
  -installed \
  -merge \
  "$@"

echo "=== [3/3] Staging release archives to ${DIST_DIR} ==="
mkdir -p "${DIST_DIR}"
rm -f "${DIST_DIR}/${MOD_NAME}"*.zip "${DIST_DIR}/${MOD_NAME}"*.smod
cp -v "${ARCHIVE_SRC}/${MOD_NAME}"*.zip "${DIST_DIR}/"

if [[ -f "${DIST_DIR}/${MOD_NAME}.zip" ]]; then
  echo "=== Stripping optional debug symbols (.pdb/.debug/.sym) for ficsit.app ceiling ==="
  python3 - "${DIST_DIR}/${MOD_NAME}.zip" <<'PY'
import os, sys, zipfile
src_path = sys.argv[1]
tmp_path = src_path + ".stripped.tmp"
removed = 0
saved = 0
with zipfile.ZipFile(src_path, "r") as zin, zipfile.ZipFile(tmp_path, "w", allowZip64=True) as zout:
    for info in zin.infolist():
        if info.filename.endswith((".pdb", ".debug", ".sym")):
            removed += 1
            saved += info.compress_size
            continue
        zout.writestr(info, zin.read(info.filename))
os.replace(tmp_path, src_path)
print(f"Stripped {removed} debug symbol file(s) ({saved / 1048576:.2f} MiB compressed).")
PY
  SEMVER="$(python3 -c 'import json, sys; print(json.load(open(sys.argv[1]))["SemVersion"])' "${PLUGIN_DIR}/${MOD_NAME}.uplugin")"
  SMOD_PATH="${DIST_DIR}/${MOD_NAME}-${SEMVER}.smod"
  cp -v "${DIST_DIR}/${MOD_NAME}.zip" "${SMOD_PATH}"
  ls -lh "${DIST_DIR}/${MOD_NAME}.zip" "${SMOD_PATH}"
fi
echo "Done. Archives staged in ${DIST_DIR}."
