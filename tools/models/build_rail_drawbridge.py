#!/usr/bin/env python3
"""
Procedural Blender 5.3.0 Generator — Vanilla FICSIT-Style Railway Bascule Drawbridge (16m wide x 24m long).

Exports 4 FBX/Blend meshes + 1 composite scene (with vanilla SM_TrainTrack_02 preview) + 1 studio icon pair:
  assets/blender/rail_drawbridge/
  assets/exports/meshes/
    - SM_SDB_RailDrawbridge_Frame.fbx
    - SM_SDB_RailDrawbridge_Leaf.fbx
    - SM_SDB_RailDrawbridge_HoistDrum.fbx
    - SM_SDB_RailDrawbridge_Cable.fbx
  assets/exports/icons/
    - T_Icon_RailDrawbridge_{512,256}.png

Coordinate Convention (Blender meters -> UE5 cm: ux=+100*bx, uy=-100*by, uz=+100*bz):
  - Footprint: X in [-12.00..+12.00] m (24m span), Y in [-8.00..+8.00] m (16m width),
               Foundation deck Z in [-0.50..+0.50] m (top flush at Z=+0.50m = +50cm).
  - Vanilla SM_TrainTrack_02 profile (measured from unpacked vanilla GLB):
      Track base Z = +0.50 m, outer concrete/steel bed |Y| <= 2.83 m (Z +0.00..+0.52 m),
      center monorail web |Y| <= 0.78 m (Z +0.52..+1.16 m), crown |Y| <= 0.82 m (Z +1.16..+1.352 m).
    - Fixed approach X=[-12.00..-10.60] m has a crisp steel miter-joint monorail transition matching this profile.
    - Moving leaf X_local=[0.00..+22.60] m leaves the central track channel (|Y|<=2.84, Z_local>=+0.30) OPEN
      because C++ mounts two real vanilla SM_TrainTrack_02 components (with MI_Tack_01_NoDeform) onto mLeafPivot!
  - Clear locomotive portal: |Y| < 4.80 m (9.60 m wide), Z < 11.10 m (10.60 m above track base).
  - Hinge pivot (Actor space): (-10.60, 0.00, +0.20) m.
  - Hoist drum pivot (Actor space): (-11.00, 0.00, +11.40) m.
  - Wire-rope pulley anchor (Actor space): (-11.00, +-4.15, +11.40) m.
  - Leaf cable clevis (Leaf-local): (+11.80, +-4.15, +3.10) m.
  - Base cable mesh extends along +X from 0.00 to 12.00 m.

Run:
  /usr/bin/blender --background --python-exit-code 1 --python tools/models/build_rail_drawbridge.py
"""

from __future__ import annotations

import math
import sys
from pathlib import Path

import bpy
from mathutils import Euler, Matrix, Vector

MODELS_DIR = Path(__file__).resolve().parent
if str(MODELS_DIR) not in sys.path:
    sys.path.insert(0, str(MODELS_DIR))

import drawbridge_common as dc  # noqa: E402

BLEND_DIR = dc.REPO_ROOT / "assets" / "blender" / "rail_drawbridge"
VANILLA_TRACK_GLB = Path(
    "/mnt/Workspace/Antigravity/fantisfactory/assets/reference_models/raw_glbs/"
    "FactoryGame/Content/FactoryGame/Buildable/Factory/Train/Track/Mesh/SM_TrainTrack_02.glb"
)

PIVOT_X = -10.60
PIVOT_Z = 0.20
HOIST_X = -11.00
HOIST_Z = 11.40
CABLE_Y = 4.15
LEAF_CABLE_X = 11.80
LEAF_CABLE_Z = 3.10
CABLE_BASE_LEN = 12.00


def _add_approach_monorail_miter(
    x0: float,
    x1: float,
    z_base: float,
    mats: dict[str, bpy.types.Material],
    col: bpy.types.Collection,
    parts: list[bpy.types.Object],
) -> None:
    """1.40m steel miter-joint approach monorail matching vanilla SM_TrainTrack_02's exact 5.66m x 1.352m profile."""
    cx = 0.5 * (x0 + x1)
    length = x1 - x0
    dark = mats["M_SDB_DarkStructuralSteel"]
    steel = mats["M_SDB_FicsitSteel"]
    concrete = mats["M_SDB_FicsitConcrete"]
    hazard = mats["M_SDB_HazardStripes"]

    # Outer sloped ballast/bed matching |Y|<=2.83m, Z_base+0.00..0.46
    parts.append(dc.part("ApproachRail_BedLower", dc.bm_box((cx, 0.0, z_base + 0.14), (length, 5.56, 0.28)), concrete, col, 0.015))
    parts.append(dc.part("ApproachRail_BedUpper", dc.bm_box((cx, 0.0, z_base + 0.36), (length, 4.90, 0.20)), dark, col, 0.012))
    # Flanking side track rail skirts (|Y| around 2.15..2.65 matching SM_TrainTrack_02 shoulder rails)
    for sy in (-1.0, 1.0):
        tag = "L" if sy < 0 else "R"
        parts.append(dc.part(f"ApproachRail_Shoulder_{tag}", dc.bm_box((cx, sy * 2.42, z_base + 0.44), (length, 0.44, 0.22)), steel, col, 0.008))
    # Center monorail girder web & polished steel crown matching SM_TrainTrack_02 (|Y|<=0.82, top Z=+1.35m)
    parts.append(dc.part("ApproachRail_MonoBase", dc.bm_box((cx, 0.0, z_base + 0.64), (length, 1.54, 0.44)), dark, col, 0.010))
    parts.append(dc.part("ApproachRail_MonoWeb", dc.bm_box((cx, 0.0, z_base + 0.98), (length, 1.36, 0.32)), dark, col, 0.008))
    parts.append(dc.part("ApproachRail_MonoCrown", dc.bm_box((cx, 0.0, z_base + 1.24), (length, 1.62, 0.22)), steel, col, 0.012))
    # Miter-joint expansion lock collar at hinge seam X=x1
    parts.append(dc.part("ApproachRail_MiterBand", dc.bm_box((x1 - 0.06, 0.0, z_base + 0.48), (0.12, 5.60, 0.08)), hazard, col, 0.004))


def _add_portal_signal_beacon(
    prefix: str,
    x: float,
    y: float,
    z: float,
    mats: dict[str, bpy.types.Material],
    col: bpy.types.Collection,
    parts: list[bpy.types.Object],
) -> None:
    """Monumental FICSIT railway signal-style LED status beacon (SOLE M_SDB_StatusBeacon user on Frame!)."""
    dark = mats["M_SDB_DarkStructuralSteel"]
    steel = mats["M_SDB_FicsitSteel"]
    beacon = mats["M_SDB_StatusBeacon"]

    parts.append(dc.part(f"{prefix}_Arm", dc.bm_box((x - 0.30, y, z), (0.56, 0.22, 0.22)), dark, col, 0.010))
    parts.append(dc.part(f"{prefix}_Back", dc.bm_box((x - 0.10, y, z), (0.24, 0.46, 0.92)), dark, col, 0.012))
    parts.append(dc.part(f"{prefix}_VisorTop", dc.bm_box((x + 0.14, y, z + 0.44), (0.36, 0.46, 0.08)), steel, col, 0.006))
    parts.append(dc.part(f"{prefix}_VisorBot", dc.bm_box((x + 0.10, y, z - 0.44), (0.28, 0.46, 0.08)), steel, col, 0.006))
    # Twin vertical high-visibility FICSIT signal LED lenses (swapped at runtime: Amber/Green/Red)
    parts.append(dc.part(f"{prefix}_LEDUpper", dc.bm_cylinder((x + 0.05, y, z + 0.18), 0.16, 0.12, 12, "X"), beacon, col, 0.0))
    parts.append(dc.part(f"{prefix}_LEDLower", dc.bm_cylinder((x + 0.05, y, z - 0.18), 0.16, 0.12, 12, "X"), beacon, col, 0.0))


def _build_frame(mats: dict[str, bpy.types.Material], col: bpy.types.Collection) -> list[bpy.types.Object]:
    concrete = mats["M_SDB_FicsitConcrete"]
    steel = mats["M_SDB_FicsitSteel"]
    dark = mats["M_SDB_DarkStructuralSteel"]
    grip = mats["M_SDB_GripMetalDeck"]
    hazard = mats["M_SDB_HazardStripes"]
    parts: list[bpy.types.Object] = []

    # 1. Main Approach Poured Concrete Bastion Slab (X=-12.00..-10.55, Y=-8.00..+8.00, Z=-0.50..+0.50)
    parts.append(dc.part("Approach_Slab", dc.bm_box((-11.28, 0.0, 0.0), (1.44, 16.00, 1.00)), concrete, col, 0.020))

    for sy in (-1.0, +1.0):
        tag = "L" if sy < 0 else "R"
        # Stepped concrete bastion footing & lower architectural tower Z=[0.50..6.40]
        parts.append(dc.part(f"Bastion_Foot_{tag}", dc.bm_box((-10.95, sy * 6.45, -0.05), (2.10, 3.10, 1.10)), concrete, col, 0.024))
        parts.append(dc.part(f"Tower_Plinth_{tag}", dc.bm_box((-11.00, sy * 6.42, 0.90), (2.22, 2.90, 0.80)), concrete, col, 0.020))
        parts.append(dc.part(f"Tower_Lower_{tag}", dc.bm_box((-11.00, sy * 6.42, 3.45), (1.96, 2.64, 5.90)), concrete, col, 0.022))
        parts.append(dc.part(f"Tower_CapSlab_{tag}", dc.bm_box((-11.00, sy * 6.42, 6.45), (2.28, 2.94, 0.42)), dark, col, 0.018))
        # Structural steel reinforcement collars + hazard clearance band facing track
        for bz in (2.30, 4.40, 6.08):
            parts.append(dc.part(f"Tower_Band_{tag}_{bz:.1f}", dc.bm_box((-11.00, sy * 6.42, bz), (2.06, 2.74, 0.16)), dark, col, 0.008))
        parts.append(dc.part(f"Tower_Hazard_{tag}", dc.bm_box((-9.98, sy * 6.42, 1.45), (0.06, 2.20, 0.44)), hazard, col, 0.005))

        # Riveted FICSIT Steel Upper Counterweight Gantry Tower Z=[6.65..13.50]
        for cx_off in (-0.72, +0.72):
            for cy_off in (-0.98, +0.98):
                parts.append(dc.part(
                    f"Gantry_Col_{tag}_{cx_off:+.1f}_{cy_off:+.1f}",
                    dc.bm_box((-11.00 + cx_off, sy * 6.42 + cy_off, 10.05), (0.34, 0.34, 6.80)),
                    steel, col, 0.010,
                ))
        for gz in (8.30, 10.20, 12.10, 13.30):
            parts.append(dc.part(f"Gantry_Girt_{tag}_{gz:.1f}", dc.bm_box((-11.00, sy * 6.42, gz), (1.68, 2.20, 0.24)), dark, col, 0.008))
        for z0, z1 in ((6.80, 8.30), (8.30, 10.20), (10.20, 12.10)):
            parts.append(dc.part(f"Gantry_BraceA_{tag}_{z0:.1f}", dc.bm_beam((-11.00, sy * 5.44, z0), (-11.00, sy * 7.40, z1), 0.14, 0.14), dark, col, 0.0))
            parts.append(dc.part(f"Gantry_BraceB_{tag}_{z0:.1f}", dc.bm_beam((-11.00, sy * 7.40, z0), (-11.00, sy * 5.44, z1), 0.14, 0.14), dark, col, 0.0))

        # Industrial FICSIT Hoist Gearbox Penthouse Cap Z=[13.45..14.40]
        parts.append(dc.part(f"Tower_Roof_{tag}", dc.bm_box((-11.00, sy * 6.42, 13.66), (2.18, 2.64, 0.44)), steel, col, 0.015))
        parts.append(dc.part(f"Tower_MotorPod_{tag}", dc.bm_box((-11.00, sy * 6.42, 14.18), (1.42, 1.76, 0.62)), dark, col, 0.014))
        parts.append(dc.part(f"Tower_BeaconMast_{tag}", dc.bm_cylinder((-11.00, sy * 6.42, 14.85), 0.06, 0.78, 8, "Z"), steel, col, 0.0))

        # Side Grip-Metal Maintenance Catwalk & Safety Railings along tower flank
        parts.append(dc.part(f"Catwalk_Deck_{tag}", dc.bm_box((-10.90, sy * 6.45, 0.52), (2.20, 2.75, 0.08)), grip, col, 0.006))
        parts.append(dc.part(f"Catwalk_RailTop_{tag}", dc.bm_box((-10.90, sy * 7.82, 1.55), (2.16, 0.09, 0.10)), steel, col, 0.005))
        parts.append(dc.part(f"Catwalk_RailMid_{tag}", dc.bm_box((-10.90, sy * 7.82, 1.05), (2.16, 0.07, 0.07)), dark, col, 0.004))
        for px in (-11.90, -10.90, -9.90):
            parts.append(dc.part(f"Catwalk_Post_{tag}_{px:.1f}", dc.bm_box((px, sy * 7.82, 1.04), (0.10, 0.10, 1.06)), dark, col, 0.004))

        # Heavy bearing journal pedestals for overhead winch shaft at Z = 11.40 m
        parts.append(dc.part(f"Hoist_Journal_{tag}", dc.bm_box((HOIST_X, sy * 5.25, HOIST_Z), (0.76, 0.56, 0.76)), dark, col, 0.012))

        # Portal Mode Status Signal Beacon (SOLE M_SDB_StatusBeacon user on Frame!)
        _add_portal_signal_beacon(f"Signal_{tag}", -10.30, sy * 5.05, 6.80, mats, col, parts)

        # Far-Bank Concrete & Steel Seat Piers (X=+11.40..+12.00, Y=+-4.35..+-7.90)
        parts.append(dc.part(f"FarSeat_Pier_{tag}", dc.bm_box((11.70, sy * 6.12, -0.02), (0.60, 3.55, 0.96)), concrete, col, 0.020))
        parts.append(dc.part(f"FarSeat_Bumper_{tag}", dc.bm_box((11.70, sy * 6.90, 0.92), (0.48, 0.54, 0.88)), dark, col, 0.012))
        parts.append(dc.part(f"FarSeat_Haz_{tag}", dc.bm_box((11.44, sy * 6.90, 0.92), (0.05, 0.44, 0.52)), hazard, col, 0.004))

    # 2. Overhead Monumental FICSIT Steel Portal Truss Lintel (Clear soffit Z = +11.10 m!)
    parts.append(dc.part("Lintel_BotChord", dc.bm_box((-11.00, 0.0, 11.24), (1.78, 11.20, 0.28)), steel, col, 0.010))
    parts.append(dc.part("Lintel_HazardF", dc.bm_box((-10.08, 0.0, 11.24), (0.06, 9.60, 0.24)), hazard, col, 0.004))
    parts.append(dc.part("Lintel_HazardB", dc.bm_box((-11.92, 0.0, 11.24), (0.06, 9.60, 0.24)), hazard, col, 0.004))
    parts.append(dc.part("Lintel_TopChord", dc.bm_box((-11.00, 0.0, 13.08), (1.84, 11.40, 0.34)), steel, col, 0.012))
    lintel_ys = [-5.0, -3.33, -1.67, 0.0, 1.67, 3.33, 5.0]
    for i, ly in enumerate(lintel_ys):
        parts.append(dc.part(f"Lintel_Vert_{i}", dc.bm_box((-11.00, ly, 12.16), (0.30, 0.24, 1.60)), dark, col, 0.008))
        if i + 1 < len(lintel_ys):
            ly2 = lintel_ys[i + 1]
            z_lo, z_hi = (11.35, 12.95) if (i % 2 == 0) else (12.95, 11.35)
            for fx in (-11.68, -10.32):
                parts.append(dc.part(f"Lintel_Diag_{i}_{fx:.1f}", dc.bm_beam((fx, ly, z_lo), (fx, ly2, z_hi), 0.14, 0.14), dark, col, 0.0))
    # Central FICSIT Overhead Control Box Module
    parts.append(dc.part("Lintel_ControlBox", dc.bm_box((-10.02, 0.0, 12.16), (0.18, 2.40, 1.12)), steel, col, 0.012))
    parts.append(dc.part("Lintel_ControlTrim", dc.bm_box((-9.91, 0.0, 12.16), (0.06, 1.80, 0.64)), dark, col, 0.008))

    # 3. Heavy Forged Steel Bascule Hinge Trunnions at (-10.60, Y, +0.20)
    for hy in (-4.15, -1.65, +1.65, +4.15):
        parts.append(dc.part(f"Hinge_Bracket_{hy:+.2f}", dc.bm_box((PIVOT_X - 0.12, hy, PIVOT_Z), (0.68, 0.56, 0.64)), dark, col, 0.012))
        parts.append(dc.part(f"Hinge_Pin_{hy:+.2f}", dc.bm_cylinder((PIVOT_X, hy, PIVOT_Z), 0.18, 0.78, 12, "Y"), steel, col, 0.0))

    # 4. Fixed 1.40m Approach Monorail Miter-Joint Apron (X=-12.00..-10.60, Z_base=+0.50m)
    _add_approach_monorail_miter(-12.00, -10.60, 0.50, mats, col, parts)
    return parts


def _build_leaf(mats: dict[str, bpy.types.Material], col: bpy.types.Collection) -> list[bpy.types.Object]:
    """
    Moving 22.60m FICSIT Steel Warren-Truss Railway Bascule Leaf (origin = hinge pivot (-10.60, 0, +0.20)).
    Central track bed channel (|Y|<=2.84m, Z_local>=+0.30m) is intentionally OPEN for the two runtime-mounted
    vanilla SM_TrainTrack_02 components (with MI_Tack_01_NoDeform)!
    """
    steel = mats["M_SDB_FicsitSteel"]
    dark = mats["M_SDB_DarkStructuralSteel"]
    grip = mats["M_SDB_GripMetalDeck"]
    hazard = mats["M_SDB_HazardStripes"]
    parts: list[bpy.types.Object] = []

    span = 22.60
    z_deck_top = 0.30  # Z_world = +0.50 m (exact base Z for SM_TrainTrack_02!)

    # 1. Heavy Under-Deck Steel Plate & Longitudinal Box Stringers (Z_local in [-0.50..+0.30])
    parts.append(dc.part("Leaf_DeckPlate", dc.bm_box((span * 0.5, 0.0, z_deck_top - 0.14), (span, 8.60, 0.28)), dark, col, 0.012))
    for gy in (-4.15, -2.60, -1.12, +1.12, +2.60, +4.15):
        parts.append(dc.part(f"Leaf_Stringer_{gy:+.2f}", dc.bm_box((span * 0.5, gy, -0.22), (span - 0.16, 0.30, 0.56)), dark, col, 0.010))
    for i in range(11):
        fx = 0.18 if i == 0 else (span - 0.18 if i == 10 else i * 2.26)
        parts.append(dc.part(f"Leaf_Floorbeam_{i}", dc.bm_box((fx, 0.0, -0.22), (0.28, 8.50, 0.52)), steel, col, 0.008))

    # 2. Side FICSIT Grip-Metal Inspection Walkways strictly OUTSIDE SM_TrainTrack_02 (|Y| > 2.86m!)
    for sy in (-1.0, +1.0):
        tag = "L" if sy < 0 else "R"
        parts.append(dc.part(f"Leaf_Walkway_{tag}", dc.bm_box((span * 0.5, sy * 3.38, z_deck_top + 0.08), (span - 0.20, 0.96, 0.14)), grip, col, 0.008))
        parts.append(dc.part(f"Leaf_TrackGuard_{tag}", dc.bm_box((span * 0.5, sy * 2.89, z_deck_top + 0.20), (span - 0.16, 0.10, 0.20)), dark, col, 0.005))

    # 3. Tapered Industrial FICSIT Steel Warren Truss Side Girders (Y = +-4.15 m, inner clearance 7.70 m!)
    bay_xs = [0.20, 3.10, 6.00, 8.90, 11.80, 14.50, 17.20, 19.90, 22.40]

    def _top_z(x: float) -> float:
        if x <= 11.80:
            return 3.25 - 0.15 * (x / 11.80)
        t = (x - 11.80) / (22.40 - 11.80)
        return 3.10 - 1.25 * t

    for sy in (-1.0, +1.0):
        tag = "L" if sy < 0 else "R"
        ty = sy * CABLE_Y
        parts.append(dc.part(f"Truss_BotChord_{tag}", dc.bm_box((span * 0.5, ty, z_deck_top + 0.18), (span, 0.42, 0.36)), steel, col, 0.010))
        for i, x0 in enumerate(bay_xs):
            z0 = _top_z(x0)
            post_h = z0 - (z_deck_top + 0.20)
            parts.append(dc.part(f"Truss_Post_{tag}_{i}", dc.bm_box((x0, ty, z_deck_top + 0.20 + post_h * 0.5), (0.28, 0.34, post_h)), steel, col, 0.008))
            parts.append(dc.part(f"Truss_Gusset_{tag}_{i}", dc.bm_box((x0, ty, z0 - 0.12), (0.58, 0.40, 0.44)), dark, col, 0.006))
            if i + 1 < len(bay_xs):
                x1 = bay_xs[i + 1]
                z1 = _top_z(x1)
                parts.append(dc.part(f"Truss_TopChord_{tag}_{i}", dc.bm_beam((x0, ty, z0), (x1, ty, z1), 0.34, 0.36), steel, col, 0.0))
                if i % 2 == 0:
                    parts.append(dc.part(f"Truss_Diag_{tag}_{i}", dc.bm_beam((x0, ty, z_deck_top + 0.25), (x1, ty, z1 - 0.12), 0.22, 0.22), dark, col, 0.0))
                else:
                    parts.append(dc.part(f"Truss_Diag_{tag}_{i}", dc.bm_beam((x0, ty, z0 - 0.12), (x1, ty, z_deck_top + 0.25), 0.22, 0.22), dark, col, 0.0))

        # Heavy Steel Wire-Rope Clevis Anchor at exact (LEAF_CABLE_X=11.80, +-4.15, LEAF_CABLE_Z=3.10)
        parts.append(dc.part(f"Cable_ClevisPlate_{tag}", dc.bm_box((LEAF_CABLE_X, ty, LEAF_CABLE_Z + 0.14), (0.88, 0.50, 0.56)), dark, col, 0.012))
        parts.append(dc.part(f"Cable_ClevisPin_{tag}", dc.bm_cylinder((LEAF_CABLE_X, ty, LEAF_CABLE_Z + 0.28), 0.16, 0.68, 12, "Y"), steel, col, 0.0))

    # 4. Far-Tip Hazard Locking Bar & Nose Bumper (X_local = +22.48 m)
    parts.append(dc.part("Leaf_TipLockBar", dc.bm_box((span - 0.12, 0.0, z_deck_top - 0.04), (0.24, 8.60, 0.24)), hazard, col, 0.008))
    return parts


def _build_hoist_drum(mats: dict[str, bpy.types.Material], col: bpy.types.Collection) -> list[bpy.types.Object]:
    """Overhead rotating industrial railway counterweight wire-rope hoist drum."""
    steel = mats["M_SDB_FicsitSteel"]
    dark = mats["M_SDB_DarkStructuralSteel"]
    rope = mats["M_SDB_SteelWireRope"]
    parts: list[bpy.types.Object] = []

    parts.append(dc.part("RHD_MainShaft", dc.bm_cylinder((0.0, 0.0, 0.0), 0.24, 10.90, 14, "Y"), dark, col, 0.0))
    for sy in (-1.0, +1.0):
        tag = "L" if sy < 0 else "R"
        # Grooved steel wire-rope spool drum centered at Y = +-CABLE_Y (+-4.15 m)
        parts.append(dc.part(f"RHD_Spool_{tag}", dc.bm_cylinder((0.0, sy * CABLE_Y, 0.0), 0.58, 1.15, 16, "Y"), rope, col, 0.0))
        for fy in (-0.58, +0.58):
            parts.append(dc.part(f"RHD_Flange_{tag}_{fy:+.2f}", dc.bm_cylinder((0.0, sy * CABLE_Y + fy, 0.0), 0.86, 0.14, 16, "Y"), dark, col, 0.0))
        # Monumental spoked FICSIT industrial bull gear at Y = +-4.92 m
        gy = sy * 4.92
        parts.append(dc.part(f"RHD_GearRim_{tag}", dc.bm_tube_ring((0.0, gy, 0.0), 1.12, 0.84, 0.22, 20, "Y"), steel, col, 0.0))
        parts.append(dc.part(f"RHD_GearHub_{tag}", dc.bm_cylinder((0.0, gy, 0.0), 0.36, 0.28, 12, "Y"), dark, col, 0.0))
        for k in range(6):
            ang = math.radians(k * 60.0)
            parts.append(dc.part(
                f"RHD_Spoke_{tag}_{k}",
                dc.bm_beam((0.28 * math.cos(ang), gy, 0.28 * math.sin(ang)), (0.94 * math.cos(ang), gy, 0.94 * math.sin(ang)), 0.10, 0.14),
                steel, col, 0.0,
            ))
        for k in range(12):
            ang = math.radians(k * 30.0)
            parts.append(dc.part(f"RHD_Tooth_{tag}_{k}", dc.bm_box((1.16 * math.cos(ang), gy, 1.16 * math.sin(ang)), (0.14, 0.20, 0.14)), dark, col, 0.0))
    parts.append(dc.part("RHD_CenterCollar", dc.bm_cylinder((0.0, 0.0, 0.0), 0.42, 0.90, 14, "Y"), dark, col, 0.0))
    return parts


def _build_wire_rope_cable(mats: dict[str, bpy.types.Material], col: bpy.types.Collection) -> list[bpy.types.Object]:
    """Heavy-gauge twin-parallel braided steel railway hoist cable from X=0..12.00 m."""
    rope = mats["M_SDB_SteelWireRope"]
    dark = mats["M_SDB_DarkStructuralSteel"]
    steel = mats["M_SDB_FicsitSteel"]
    parts: list[bpy.types.Object] = []

    for idx, dy in enumerate((-0.095, +0.095)):
        parts.append(dc.part(f"RCB_Rope_{idx}", dc.bm_cylinder((CABLE_BASE_LEN * 0.5, dy, 0.0), 0.068, CABLE_BASE_LEN - 0.50, 14, "X"), rope, col, 0.0))
    for cx in (2.50, 5.00, 7.50, 10.00):
        parts.append(dc.part(f"RCB_Clamp_{cx:.1f}", dc.bm_box((cx, 0.0, 0.0), (0.20, 0.34, 0.18)), dark, col, 0.008))
    parts.append(dc.part("RCB_ClevisStart", dc.bm_box((0.26, 0.0, 0.0), (0.52, 0.38, 0.30)), steel, col, 0.010))
    parts.append(dc.part("RCB_ClevisEnd", dc.bm_box((CABLE_BASE_LEN - 0.26, 0.0, 0.0), (0.52, 0.38, 0.30)), steel, col, 0.010))
    return parts


def _export_piece(mesh_name: str, builder, ucx_specs, tri_budget: int) -> None:
    col = dc.reset_scene()
    mats = dc.ensure_ficsit_materials()
    parts = builder(mats, col)
    dc.finalize_and_export(
        mesh_name=mesh_name,
        parts=parts,
        ucx_specs=ucx_specs,
        col=col,
        blend_out=BLEND_DIR / f"{mesh_name}.blend",
        fbx_out=dc.MESH_EXPORT_DIR / f"{mesh_name}.fbx",
        tri_budget=tri_budget,
        texels_per_meter=0.45,
    )


def _import_preview_vanilla_track(
    leaf_xf: Matrix,
    mats: dict[str, bpy.types.Material],
    col: bpy.types.Collection,
) -> list[bpy.types.Object]:
    """Import unpacked vanilla SM_TrainTrack_02.glb ONLY into the icon/look-dev composite preview scene."""
    if not VANILLA_TRACK_GLB.exists():
        return []
    out: list[bpy.types.Object] = []
    scale_x = 22.60 / 24.00  # Exact match to runtime C++ ScaleX = 0.9416667f
    for idx, x_off in enumerate((0.0, 11.30)):
        before = set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=str(VANILLA_TRACK_GLB))
        imported = [o for o in bpy.data.objects if o not in before]
        for o in imported:
            if o.type == "MESH":
                # Assign FICSIT steel material for clean Cycles studio preview if glb lacks textures
                o.data.materials.clear()
                o.data.materials.append(mats["M_SDB_DarkStructuralSteel"])
                local_xf = Matrix.Translation(Vector((x_off, 0.0, 0.30))) @ Matrix.Diagonal((scale_x, 1.0, 1.0, 1.0))
                o.matrix_world = leaf_xf @ local_xf @ o.matrix_world
                if o.name not in col.objects:
                    col.objects.link(o)
                out.append(o)
            else:
                bpy.data.objects.remove(o, do_unlink=True)
    return out


def _render_composite(preview_pitch_deg: float = 6.0) -> None:
    col = dc.reset_scene()
    mats = dc.ensure_ficsit_materials()
    all_objs: list[bpy.types.Object] = []

    def add_piece(builder, xf: Matrix) -> None:
        objs = builder(mats, col)
        for o in objs:
            dc.apply_box_uv(o.data, texels_per_meter=0.45)
            o.matrix_world = xf @ o.matrix_world
            all_objs.append(o)

    add_piece(_build_frame, Matrix.Identity(4))
    add_piece(_build_hoist_drum, Matrix.Translation(Vector((HOIST_X, 0.0, HOIST_Z))))

    rad = math.radians(preview_pitch_deg)
    leaf_xf = Matrix.Translation(Vector((PIVOT_X, 0.0, PIVOT_Z))) @ Euler((0.0, -rad, 0.0), "XYZ").to_matrix().to_4x4()
    add_piece(_build_leaf, leaf_xf)
    all_objs.extend(_import_preview_vanilla_track(leaf_xf, mats, col))

    anchor_x = PIVOT_X + LEAF_CABLE_X * math.cos(rad) - LEAF_CABLE_Z * math.sin(rad)
    anchor_z = PIVOT_Z + LEAF_CABLE_X * math.sin(rad) + LEAF_CABLE_Z * math.cos(rad)
    dx = anchor_x - HOIST_X
    dz = anchor_z - HOIST_Z
    cable_len = math.hypot(dx, dz)
    cable_pitch = math.atan2(dz, dx)
    scale_x = cable_len / CABLE_BASE_LEN
    for sy in (-1.0, +1.0):
        xf_c = (
            Matrix.Translation(Vector((HOIST_X, sy * CABLE_Y, HOIST_Z)))
            @ Euler((0.0, -cable_pitch, 0.0), "XYZ").to_matrix().to_4x4()
            @ Matrix.Diagonal((scale_x, 1.0, 1.0, 1.0))
        )
        add_piece(_build_wire_rope_cable, xf_c)

    dc.render_composite_icon("RailDrawbridge", all_objs, col, "T_Icon_RailDrawbridge", az_deg=38.0, el_deg=24.0, lens_mm=44.0, pad=1.15)


def main() -> int:
    frame_ucx = [
        ("UCX_SM_SDB_RailDrawbridge_Frame_01", (-11.28, 0.0, 0.0), (1.44, 16.00, 1.00)),
        ("UCX_SM_SDB_RailDrawbridge_Frame_02", (-11.00, -6.42, 7.00), (2.20, 2.85, 13.00)),
        ("UCX_SM_SDB_RailDrawbridge_Frame_03", (-11.00, +6.42, 7.00), (2.20, 2.85, 13.00)),
        ("UCX_SM_SDB_RailDrawbridge_Frame_04", (-11.00, 0.0, 12.15), (1.84, 11.40, 2.10)),
        ("UCX_SM_SDB_RailDrawbridge_Frame_05", (11.70, -6.12, -0.02), (0.60, 3.55, 0.96)),
        ("UCX_SM_SDB_RailDrawbridge_Frame_06", (11.70, +6.12, -0.02), (0.60, 3.55, 0.96)),
    ]
    _export_piece("SM_SDB_RailDrawbridge_Frame", _build_frame, frame_ucx, 25000)
    _export_piece("SM_SDB_RailDrawbridge_Leaf", _build_leaf, [], 25000)
    _export_piece("SM_SDB_RailDrawbridge_HoistDrum", _build_hoist_drum, [], 6000)
    _export_piece("SM_SDB_RailDrawbridge_Cable", _build_wire_rope_cable, [], 4000)

    _render_composite(preview_pitch_deg=6.0)
    print("Railway Bascule Drawbridge generation complete.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
