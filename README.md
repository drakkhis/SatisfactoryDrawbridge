# Automated Drawbridges (`SatisfactoryDrawbridge`)

Vanilla FICSIT-style automated **Vehicle Drawbridges** and **Railway Bascule Drawbridges** for **Satisfactory 1.2.6+** (`>=520140`) built on **Satisfactory Mod Loader (`SML ^3.12.1`)** and native `C++20` + cooked UE5 assets.

> **Compatibility (`v1.0.1`):** Targets **Satisfactory 1.2.6+ (`>=520140`)** and **SML `^3.12.1`** across **Windows Client**, **Windows Dedicated Server**, and **Linux Dedicated Server** with full multiplayer replication.

## Key Features

### 8 m × 16 m Automated Vehicle Drawbridges
Two passive (`0 MW`) vanilla-styled hinged drawbridges built to snap flush onto `1 m`, `2 m`, and `4 m` foundations:
- **FICSIT Steel Drawbridge:** Industrial FICSIT steel gantry arch, dark structural framing, diamond grip-metal deck, hazard striping, rotating overhead wire-rope hoist drum, dynamically aimed braided steel cables, and diegetic mode status beacons (`Amber` = Auto, `Green` = Always Open, `Red` = Always Closed).
- **Asphalt Road Drawbridge:** Architectural poured concrete abutments paired with a weathered asphalt roadway deck for seamless highway crossings.
- **Full Customizer Support:** Paint swatches and finishes apply cleanly across both the fixed gantry frame and the moving bridge leaf, surviving replication and save/load.

### Reversible Built-In Universal Vehicle Paths & `[E]` Control Panel
- **Permanent Roadway Support:** Built-in persistent front & back path snap points and a Universal Vehicle Path run smoothly over an invisible roadway collider so Satisfactory 1.2 Vehicle Paths validate, route, and reload cleanly even while the bridge is raised—while Pioneers cannot walk on invisible air when raised. Dismantling preserves connected external routes cleanly.
- **Reverse Before Placing (`[R]`):** Press **`[R]`** while holding the hologram to toggle between `Default` (Gantry → Far Bank) and `Reversed` (Far Bank → Gantry). Nearby Vehicle Paths automatically illuminate and live animated directional arrows render directly across the hologram deck. Middle-click sampling (`MMB`) also copies road direction.
- **Reverse Anytime After Placing (`[E]`):** Press **`[E]`** on any placed Vehicle Drawbridge (standing, crouched, or flying with Hoverpack/Jetpack) to open the compact FICSIT Drawbridge Control Panel. Nearby Vehicle Path arrows light up behind the panel so you can switch **`AUTO` / `ALWAYS OPEN` / `ALWAYS CLOSED`** or click **`REVERSE ROAD DIRECTION`** and watch the road arrows flip live in place without disconnecting external roads.
- **Synchronized 32 m Twin-Leaf Crossings:** Snapping a second Vehicle Drawbridge onto the far landing tip auto-aligns `180°` nose-to-nose, shares the center path node, and synchronizes detection, operating mode, and live road direction reversals across both halves.

### 16 m × 24 m Railway Bascule Drawbridge & 48 m Twin-Leaf Crossings
- **Monumental Vanilla Monorail Crossing:** Poured architectural concrete bastions, steel Warren truss leaf carrying two real vanilla `SM_TrainTrack_02` rails (`MI_Tack_01_NoDeform`), overhead counterweight hoist gantry, and full vanilla railway & Block/Path signal snapping at both ends.
- **Dynamic Speed-Scaled Lookahead & Multi-Car Detection:** Scales lead distance dynamically (`88 m–180 m`) so high-speed locomotives lower and lock the leaf well ahead of arrival, backed by 3-layer occupancy detection (`IsOccupied()`, `35 m` curve-aware `IsConnectionOccupied()`, and full-consist iteration over every locomotive and freight wagon) plus a `2.20 s` auto-close grace timer—so extra-long trains never cause the bridge to lift mid-consist.
- **Synchronized 48 m Paired Crossings:** Snap two Railway Drawbridges nose-to-nose for a unified `48 m` double-leaf crossing with synced detection and `[E]` mode cycling.

### AWESOME Shop Progression, Audio & Performance
- **AWESOME Shop Unlocks:**
  - *Automated Vehicle Drawbridges* (`4 Coupons`) — unlocks both FICSIT Steel & Asphalt Road Drawbridges (available immediately).
  - *Railway Bascule Drawbridge* (`6 Coupons`) — gated behind Tier 6 *Monorail Train Technology*.
- **48 kHz Warm Industrial Audio:** Custom-mastered low-frequency hydraulic/reduction-gear hoist rumble, chunky breaker clunk, and heavy steel abutment touchdown thud.
- **Lean Rendering Footprint:** Strictly **`2` unique cooked `ShaderMapHash`es** across `PCD3D_SM5`, `PCD3D_SM6`, `SF_VULKAN_SM5`, and `SF_VULKAN_SM6`.

## Installation

1. Install **Satisfactory 1.2.6+** with **SML `3.12.1+`**.
2. Download from the [GitHub Releases](https://github.com/drakkhis/SatisfactoryDrawbridge/releases) page:
   - **Windows Players (Manual Install):** Download `SatisfactoryDrawbridge-1.0.1-Windows.smod` (zip format) and extract its contents into `FactoryGame/Mods/SatisfactoryDrawbridge/` so `SatisfactoryDrawbridge.uplugin` sits directly inside that folder.
   - **Multi-Target / Dedicated Server Hosts (`Windows` + `WindowsServer` + `LinuxServer`):** Download `SatisfactoryDrawbridge-1.0.1-ficsit-multi-target.smod` and extract the matching target subfolder (`Windows/`, `WindowsServer/`, or `LinuxServer/`) into `FactoryGame/Mods/SatisfactoryDrawbridge/`.

*(ficsit.app / Satisfactory Mod Manager release will follow once SMR uploads reopen.)*

## Community & Support

Join the **Dragon Forge** Discord server for feedback, bug reports, and release updates:
- **Discord Invite:** <https://discord.gg/KeUscNfkcQ> (`#automated-drawbridges`)

## Building & Verification

```bash
# Run pure-C++20 core unit tests, manifest validation, and Content/ purity check
./tools/run_tests.sh

# Build Linux Editor target
./tools/build_editor.sh

# Package multi-target Shipping release (Win64 + Win64Server + LinuxServer)
./tools/package_release.sh

# Deploy locally and verify environment
./tools/deploy_local.sh && ./tools/check_env.sh
```
