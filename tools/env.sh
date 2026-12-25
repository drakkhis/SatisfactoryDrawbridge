#!/usr/bin/env bash
# Shared environment variables for SatisfactoryDrawbridge scripts.

if [[ -n "${BASH_SOURCE[0]:-}" ]]; then
  _TOOLS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
else
  _TOOLS_DIR="$(cd "$(dirname "$0")" && pwd)"
fi

export REPO_ROOT="$(cd "${_TOOLS_DIR}/.." && pwd)"
export MOD_NAME="${MOD_NAME:-SatisfactoryDrawbridge}"
export MOD_PREFIX="${MOD_PREFIX:-SDB}"
export UE_ROOT="${UE_ROOT:-/mnt/Workspace/UnrealEngineCSS}"
export SML_ROOT="${SML_ROOT:-/mnt/Workspace/Antigravity/SatisfactorySpaceElevatorMOD/tools/SatisfactoryModLoader}"
export UPROJECT="${UPROJECT:-${SML_ROOT}/FactoryGame.uproject}"
export GAME_ROOT="${GAME_ROOT:-/mnt/Games/SteamLibrary/steamapps/common/Satisfactory}"
export SERVER_ROOT="${SERVER_ROOT:-/mnt/Games/SatisfactoryDedicatedServer}"
export SATISSWAP_PROFILE_DIR="${SATISSWAP_PROFILE_DIR:-/home/drakkhis/.local/share/SatisSwap/profiles/SatisfactoryDrawbridge Testing}"
export UE_WINE_MSVC="${UE_WINE_MSVC:-/home/drakkhis/.local/share/msvc-wine}"
export BLENDER_BIN="${BLENDER_BIN:-/usr/bin/blender}"
export COMFYUI_ROOT="${COMFYUI_ROOT:-/mnt/Workspace/Comfy-Desktop}"
export PYTHON_BIN="${PYTHON_BIN:-python3}"
export UE_EDITOR_CMD="${UE_EDITOR_CMD:-${UE_ROOT}/Engine/Binaries/Linux/UnrealEditor-Cmd}"
export UE_BUILD_SH="${UE_BUILD_SH:-${UE_ROOT}/Engine/Build/BatchFiles/Linux/Build.sh}"
export UE_RUN_UAT="${UE_RUN_UAT:-${UE_ROOT}/Engine/Build/BatchFiles/RunUAT.sh}"
export PLUGIN_DIR="${REPO_ROOT}/${MOD_NAME}"
export DIST_DIR="${REPO_ROOT}/dist"
export BUILD_DIR="${REPO_ROOT}/build"

# Why -DisablePlugins=LaserPointer is passed to headless UnrealEditor-Cmd:
# The shared SML Starter Project hosts sibling mod symlinks (including LaserPointer).
# LaserPointer's EnhancedInput / runtime module initialization can stall or emit warnings
# under unattended -NullRHI headless Python commandlet runs. Disabling it on the CLI
# keeps headless asset imports deterministic without modifying the shared Starter Project.
export UE_HEADLESS_FLAGS="-DisablePlugins=LaserPointer -unattended -nop4 -nosplash -NullRHI -AllowCommandletAudio"
