#!/usr/bin/env python3
"""
Procedural Blender 5.3.0 Generator — Vanilla FICSIT-Style Vehicle Drawbridges (8m wide x 16m long).

Exports 6 FBX/Blend meshes + 2 composite scenes + 2 studio icon pairs (512/256):
  assets/blender/vehicle_drawbridges/
  assets/exports/meshes/
    - SM_SDB_Drawbridge_Steel_Frame.fbx
    - SM_SDB_Drawbridge_Steel_Leaf.fbx
    - SM_SDB_Drawbridge_Asphalt_Frame.fbx
    - SM_SDB_Drawbridge_Asphalt_Leaf.fbx
    - SM_SDB_VehicleDrawbridge_HoistDrum.fbx
    - SM_SDB_VehicleDrawbridge_Cable.fbx
  assets/exports/icons/
    - T_Icon_SteelDrawbridge_{512,256}.png
    - T_Icon_AsphaltDrawbridge_{512,256}.png

Coordinate Convention (Blender meters -> UE5 cm: ux=+100*bx, uy=-100*by, uz=+100*bz):
  - Footprint: X in [-8.00..+8.00] m (16m span), Y in [-4.00..+4.00] m (8m width),
               Foundation deck Z in [-0.50..+0.50] m (top flush at Z=+0.50m = +50cm).
  - Clear carriageway portal: |Y| < 3.44 m (6.88 m wide), Z < 6.10 m (5.60 m headroom).
  - Hinge pivot (Actor space): (-7.10, 0.00, +0.15) m.
  - Leaf mesh is exported in leaf-local space with origin (0,0,0) at the hinge pivot.
  - Hoist drum pivot (Actor space): (-7.35, 0.00, +7.25) m.
  - Wire-rope pulley anchor (Actor space): (-7.35, +-3.30, +7.25) m.
  - Leaf cable clevis (Leaf-local): (+7.10, +-3.30, +0.45) m.
  - Base cable mesh extends along +X from 0.00 to 10.00 m.

Run:
  /usr/bin/blender --background --python-exit-code 1 --python tools/models/build_vehicle_drawbridges.py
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

BLEND_DIR = dc.REPO_ROOT / "assets" / "blender" / "vehicle_drawbridges"

PIVOT_X = -7.10
PIVOT_Z = 0.15
HOIST_X = -7.35
HOIST_Z = 7.25
CABLE_Y = 3.30
LEAF_CABLE_X = 7.10
LEAF_CABLE_Z = 0.45
CABLE_BASE_LEN = 10.00


def _add_ficsit_status_beacon(
    prefix: str,
    x: float,
    y: float,
    z: float,
    mats: dict[str, bpy.types.Material],
    col: bpy.types.Collection,
    parts: list[bpy.types.Object],
) -> None:
    """FICSIT industrial LED status indicator pod (SOLE M_SDB_StatusBeacon user on Frame!)."""
    dark = mats["M_SDB_DarkStructuralSteel"]
    steel = mats["M_SDB_FicsitSteel"]
    beacon = mats["M_SDB_StatusBeacon"]

    # Wall-mounted steel housing bracket & chamfered shroud
    parts.append(dc.part(f"{prefix}_MountPlate", dc.bm_box((x - 0.16, y, z), (0.08, 0.28, 0.62)), dark, col, 0.008))
    parts.append(dc.part(f"{prefix}_HousingTop", dc.bm_box((x - 0.02, y, z + 0.26), (0.28, 0.26, 0.08)), steel, col, 0.006))
    parts.append(dc.part(f"{prefix}_HousingBot", dc.bm_box((x - 0.02, y, z - 0.26), (0.28, 0.26, 0.08)), steel, col, 0.006))
    parts.append(dc.part(f"{prefix}_SideL", dc.bm_box((x - 0.04, y - 0.12, z), (0.22, 0.05, 0.46)), dark, col, 0.005))
    parts.append(dc.part(f"{prefix}_SideR", dc.bm_box((x - 0.04, y + 0.12, z), (0.22, 0.05, 0.46)), dark, col, 0.005))
    # Glowing vertical FICSIT LED light bar (swapped at runtime: Amber/Green/Red)
    parts.append(dc.part(f"{prefix}_LED", dc.bm_box((x + 0.05, y, z), (0.10, 0.16, 0.42)), beacon, col, 0.008))


def _add_hinge_trunnions(
    prefix: str,
    mats: dict[str, bpy.types.Material],
    col: bpy.types.Collection,
    parts: list[bpy.types.Object],
) -> None:
    """5 heavy bolted FICSIT steel hinge trunnions along X=-7.10, Z=+0.15."""
    dark = mats["M_SDB_DarkStructuralSteel"]
    steel = mats["M_SDB_FicsitSteel"]
    for idx, hy in enumerate((-2.80, -1.40, 0.0, 1.40, 2.80)):
        parts.append(dc.part(f"{prefix}_Trunnion_{idx}", dc.bm_cylinder((PIVOT_X - 0.10, hy, PIVOT_Z), 0.18, 0.34, 12, "Y"), dark, col, 0.0))
        parts.append(dc.part(f"{prefix}_Pin_{idx}", dc.bm_cylinder((PIVOT_X, hy, PIVOT_Z), 0.095, 0.50, 10, "Y"), steel, col, 0.0))


def _add_motor_housing_pod(
    prefix: str,
    x: float,
    y_outer: float,
    z: float,
    mats: dict[str, bpy.types.Material],
    col: bpy.types.Collection,
    parts: list[bpy.types.Object],
) -> None:
    """FICSIT electric hoist drive motor nacelle mounted on outer -Y tower face (clear of lane)."""
    dark = mats["M_SDB_DarkStructuralSteel"]
    steel = mats["M_SDB_FicsitSteel"]
    hazard = mats["M_SDB_HazardStripes"]

    parts.append(dc.part(f"{prefix}_Gearbox", dc.bm_box((x, y_outer - 0.10, z), (0.64, 0.34, 0.68)), dark, col, 0.012))
    parts.append(dc.part(f"{prefix}_MotorBody", dc.bm_cylinder((x, y_outer - 0.38, z), 0.24, 0.44, 14, "Y"), steel, col, 0.0))
    # Cooling fins
    for fx in (-0.18, -0.06, 0.06, 0.18):
        parts.append(dc.part(f"{prefix}_Fin_{fx:+.2f}", dc.bm_box((x + fx, y_outer - 0.38, z), (0.04, 0.38, 0.52)), dark, col, 0.004))
    # Conduit pipe running up tower to overhead winch
    parts.append(dc.part(f"{prefix}_Conduit", dc.bm_cylinder((x - 0.26, y_outer - 0.08, (z + HOIST_Z) * 0.5), 0.055, HOIST_Z - z, 8, "Z"), dark, col, 0.0))
    parts.append(dc.part(f"{prefix}_SafetyPlate", dc.bm_box((x + 0.33, y_outer - 0.10, z), (0.04, 0.26, 0.50)), hazard, col, 0.004))


# =============================================================================
# 1. FICSIT STEEL VEHICLE DRAWBRIDGE — Frame + Leaf
# =============================================================================


def _build_steel_frame(mats: dict[str, bpy.types.Material], col: bpy.types.Collection) -> list[bpy.types.Object]:
    steel = mats["M_SDB_FicsitSteel"]
    dark = mats["M_SDB_DarkStructuralSteel"]
    grip = mats["M_SDB_GripMetalDeck"]
    hazard = mats["M_SDB_HazardStripes"]
    parts: list[bpy.types.Object] = []

    # 1. Fixed Steel Apron (X=[-8.00..-7.10], Y=[-4..4], Z=[-0.50..+0.50])
    parts.append(dc.part("SF_ApronBase", dc.bm_box((-7.55, 0.0, -0.14), (0.90, 8.00, 0.72)), dark, col, 0.014))
    parts.append(dc.part("SF_ApronDeck", dc.bm_box((-7.55, 0.0, 0.36), (0.90, 8.00, 0.28)), grip, col, 0.012))
    parts.append(dc.part("SF_ApronHazardLip", dc.bm_box((-7.14, 0.0, 0.485), (0.10, 6.84, 0.04)), hazard, col, 0.004))
    _add_hinge_trunnions("SF", mats, col, parts)

    # 2. Twin FICSIT Industrial Steel Box-Truss Gantry Towers (|Y| in [3.44..4.00], X in [-7.98..-6.80])
    for side in (-1.0, 1.0):
        s = "L" if side < 0 else "R"
        cy = side * 3.72
        # Heavy steel base plinth Z=[0.50..1.45]
        parts.append(dc.part(f"SF_Plinth_{s}", dc.bm_box((-7.40, cy, 0.975), (1.18, 0.56, 0.95)), dark, col, 0.014))
        parts.append(dc.part(f"SF_PlinthHazard_{s}", dc.bm_box((-6.79, cy, 0.98), (0.05, 0.48, 0.72)), hazard, col, 0.005))
        parts.append(dc.part(f"SF_PlinthCap_{s}", dc.bm_box((-7.40, cy, 1.50), (1.24, 0.60, 0.12)), steel, col, 0.010))

        # Paired vertical I-beam steel columns Z=[1.56..7.65]
        for px_lbl, px in (("Back", -7.82), ("Front", -6.98)):
            parts.append(dc.part(f"SF_Col_{s}_{px_lbl}", dc.bm_box((px, cy, 4.60), (0.28, 0.48, 6.08)), steel, col, 0.012))
            for cz in (2.50, 4.50, 6.40):
                parts.append(dc.part(f"SF_Flange_{s}_{px_lbl}_{cz}", dc.bm_box((px, cy, cz), (0.33, 0.53, 0.12)), dark, col, 0.005))

        # Horizontal steel girts + X-bracing struts
        for gz in (3.10, 5.15, 7.25):
            parts.append(dc.part(f"SF_Girt_{s}_{gz}", dc.bm_box((-7.40, cy, gz), (0.76, 0.36, 0.20)), dark, col, 0.008))
        parts.append(dc.part(f"SF_BraceA_{s}", dc.bm_beam((-7.76, cy, 1.68), (-7.04, cy, 3.00), 0.13, 0.22), dark, col, 0.006))
        parts.append(dc.part(f"SF_BraceB_{s}", dc.bm_beam((-7.04, cy, 1.68), (-7.76, cy, 3.00), 0.13, 0.22), dark, col, 0.006))
        parts.append(dc.part(f"SF_BraceC_{s}", dc.bm_beam((-7.76, cy, 3.20), (-7.04, cy, 5.04), 0.13, 0.22), dark, col, 0.006))
        parts.append(dc.part(f"SF_BraceD_{s}", dc.bm_beam((-7.04, cy, 3.20), (-7.76, cy, 5.04), 0.13, 0.22), dark, col, 0.006))

        # Chamfered FICSIT Top Motor Nacelle Cap Z=[7.64..8.22]
        cap_pts = [(-8.02, 7.64), (-6.78, 7.64), (-6.98, 8.20), (-7.82, 8.20)]
        parts.append(dc.part(f"SF_Cap_{s}", dc.bm_wedge_prism(cap_pts, cy - 0.32, cy + 0.32), steel, col, 0.012))
        parts.append(dc.part(f"SF_Antenna_{s}", dc.bm_cylinder((-7.40, cy, 8.46), 0.035, 0.52, 8, "Z"), dark, col, 0.0))

        # Pulley sheave housing at wire-rope line (X=-7.35, Y=+-3.30, Z=7.25)
        py = side * CABLE_Y
        parts.append(dc.part(f"SF_SheaveMount_{s}", dc.bm_box((HOIST_X, py + side * 0.12, HOIST_Z), (0.60, 0.28, 0.44)), dark, col, 0.008))
        parts.append(dc.part(f"SF_SheaveWheel_{s}", dc.bm_cylinder((HOIST_X, py, HOIST_Z), 0.25, 0.11, 14, "Y"), steel, col, 0.0))

        # FICSIT LED Status Beacon on front (+X) pier face
        _add_ficsit_status_beacon(f"SF_Beacon_{s}", -6.68, cy, 3.85, mats, col, parts)

    # Outer FICSIT electric drive motor pod on -Y tower
    _add_motor_housing_pod("SF_Motor", -7.40, -4.02, 2.75, mats, col, parts)

    # 3. Overhead FICSIT Box-Truss Lintel & Motorized Hoist Shroud (clear headroom Z >= 6.10 m!)
    parts.append(dc.part("SF_LintelLower", dc.bm_box((-7.40, 0.0, 6.46), (0.74, 7.40, 0.42)), steel, col, 0.014))
    parts.append(dc.part("SF_LintelHazard", dc.bm_box((-7.01, 0.0, 6.32), (0.05, 6.76, 0.16)), hazard, col, 0.004))
    parts.append(dc.part("SF_LintelHazardBack", dc.bm_box((-7.79, 0.0, 6.32), (0.05, 6.76, 0.16)), hazard, col, 0.004))
    parts.append(dc.part("SF_HoistShroudTop", dc.bm_box((-7.40, 0.0, 7.72), (0.86, 6.96, 0.24)), steel, col, 0.012))
    parts.append(dc.part("SF_HoistMotorCenter", dc.bm_box((-7.40, 0.0, 7.98), (0.64, 1.50, 0.34)), dark, col, 0.012))

    # Corner structural knee gussets (strictly |Y| > 2.85, Z > 5.65 -> full vehicle envelope clear)
    for side in (-1.0, 1.0):
        s = "L" if side < 0 else "R"
        parts.append(dc.part(f"SF_Knee_{s}", dc.bm_beam((-7.40, side * 3.44, 5.58), (-7.40, side * 2.68, 6.32), 0.24, 0.22), dark, col, 0.008))
    for ly in (-2.20, -1.10, 1.10, 2.20):
        parts.append(dc.part(f"SF_LintelRib_{ly:+.1f}", dc.bm_box((-7.40, ly, 6.46), (0.78, 0.12, 0.48)), dark, col, 0.005))

    # 4. Far-Bank Steel Landing Abutment (X=[+7.76..+8.00], Y=[-4..4], Z=[-0.50..+0.50])
    parts.append(dc.part("SF_FarBase", dc.bm_box((7.88, 0.0, -0.14), (0.24, 8.00, 0.72)), dark, col, 0.010))
    parts.append(dc.part("SF_FarDeck", dc.bm_box((7.88, 0.0, 0.36), (0.24, 8.00, 0.28)), grip, col, 0.010))
    parts.append(dc.part("SF_FarStriker", dc.bm_box((7.79, 0.0, 0.485), (0.08, 6.84, 0.04)), hazard, col, 0.004))
    for side in (-1.0, 1.0):
        s = "L" if side < 0 else "R"
        by = side * 3.74
        parts.append(dc.part(f"SF_Bollard_{s}", dc.bm_box((7.82, by, 0.96), (0.34, 0.36, 0.92)), steel, col, 0.012))
        parts.append(dc.part(f"SF_BollardBand_{s}", dc.bm_box((7.82, by, 1.18), (0.38, 0.40, 0.16)), hazard, col, 0.005))
        parts.append(dc.part(f"SF_BollardCap_{s}", dc.bm_box((7.82, by, 1.46), (0.30, 0.32, 0.08)), dark, col, 0.006))

    return parts


def _build_steel_leaf(mats: dict[str, bpy.types.Material], col: bpy.types.Collection) -> list[bpy.types.Object]:
    """SM_SDB_Drawbridge_Steel_Leaf: Origin at hinge (-7.10, 0, +0.15). X=[0..14.86], |Y|<=3.36, Z=[-0.52..+0.50]."""
    steel = mats["M_SDB_FicsitSteel"]
    dark = mats["M_SDB_DarkStructuralSteel"]
    grip = mats["M_SDB_GripMetalDeck"]
    hazard = mats["M_SDB_HazardStripes"]
    parts: list[bpy.types.Object] = []

    # 1. Flush FICSIT Grip-Metal Roadway Deck Panels (top Z_leaf = +0.35 -> Actor Z = +0.50 m!)
    bay_len = 14.86 / 6.0
    for i in range(6):
        cx = (i + 0.5) * bay_len
        parts.append(dc.part(f"SL_DeckBay_{i}", dc.bm_box((cx, 0.0, 0.17), (bay_len - 0.03, 6.46, 0.36)), grip, col, 0.012))
        if i > 0:
            sx = i * bay_len
            parts.append(dc.part(f"SL_JointPlate_{i}", dc.bm_box((sx, 0.0, 0.345), (0.12, 6.44, 0.025)), dark, col, 0.004))

    # 2. Chamfered FICSIT Steel Wheel-Guard Curbs & Side Box Girders (|Y| in [3.12..3.36])
    for side in (-1.0, 1.0):
        s = "L" if side < 0 else "R"
        cy = side * 3.24
        parts.append(dc.part(f"SL_SideGirder_{s}", dc.bm_box((7.43, cy, 0.04), (14.86, 0.24, 0.72)), steel, col, 0.012))
        parts.append(dc.part(f"SL_CurbCap_{s}", dc.bm_box((7.43, cy, 0.43), (14.82, 0.22, 0.10)), dark, col, 0.008))
        # Yellow-black hazard bumper inserts near both ends of curb
        for hx in (1.20, 13.65):
            parts.append(dc.part(f"SL_CurbHaz_{s}_{hx:.1f}", dc.bm_box((hx, cy - side * 0.125, 0.42), (1.80, 0.03, 0.14)), hazard, col, 0.003))
        for bx in (0.80, 3.00, 5.20, 7.10, 9.40, 11.80, 14.10):
            parts.append(dc.part(f"SL_Rib_{s}_{bx:.1f}", dc.bm_box((bx, cy, 0.10), (0.14, 0.28, 0.62)), dark, col, 0.005))

    # 3. Heavy Structural Steel Underside Chassis (reads like a FICSIT industrial blast door when raised!)
    parts.append(dc.part("SL_UnderPlate", dc.bm_box((7.43, 0.0, -0.06), (14.64, 6.26, 0.12)), steel, col, 0.008))
    for sy in (-2.55, -0.85, 0.85, 2.55):
        parts.append(dc.part(f"SL_Stringer_{sy:+.2f}", dc.bm_box((7.43, sy, -0.28), (14.70, 0.28, 0.42)), dark, col, 0.008))
    for jx in (0.50, 2.95, 5.40, 7.85, 10.30, 12.75, 14.35):
        parts.append(dc.part(f"SL_CrossBeam_{jx:.2f}", dc.bm_box((jx, 0.0, -0.26), (0.26, 6.46, 0.36)), dark, col, 0.008))
    # Central FICSIT industrial caution stencil plate on underside
    parts.append(dc.part("SL_UnderHazard", dc.bm_box((7.43, 0.0, -0.46), (1.80, 3.60, 0.05)), hazard, col, 0.005))

    # 4. Heavy Hinge Barrels & Structural Arms at X=0
    for idx, hy in enumerate((-2.80, -1.40, 0.0, 1.40, 2.80)):
        parts.append(dc.part(f"SL_HingeRing_{idx}", dc.bm_cylinder((0.0, hy, 0.0), 0.17, 0.24, 12, "Y"), dark, col, 0.0))
        parts.append(dc.part(f"SL_HingeArm_{idx}", dc.bm_box((0.76, hy, -0.46), (1.52, 0.22, 0.09)), dark, col, 0.005))

    # 5. Wire-Rope Clevis Anchor Brackets at (X=7.10, Y=+-3.30, Z=+0.45)
    for side in (-1.0, 1.0):
        s = "L" if side < 0 else "R"
        ay = side * CABLE_Y
        parts.append(dc.part(f"SL_ClevisBase_{s}", dc.bm_box((LEAF_CABLE_X, ay, 0.32), (0.72, 0.20, 0.46)), dark, col, 0.008))
        parts.append(dc.part(f"SL_ClevisEye_{s}", dc.bm_tube_ring((LEAF_CABLE_X, ay, LEAF_CABLE_Z + 0.05), 0.17, 0.10, 0.10, 14, "Y"), steel, col, 0.0))
        parts.append(dc.part(f"SL_ClevisPin_{s}", dc.bm_cylinder((LEAF_CABLE_X, ay, LEAF_CABLE_Z + 0.05), 0.065, 0.26, 10, "Y"), dark, col, 0.0))

    # 6. Far-End Beveled Hazard Nose Striker Lip
    parts.append(dc.part("SL_FarLip", dc.bm_box((14.87, 0.0, 0.32), (0.14, 6.68, 0.08)), hazard, col, 0.006))
    return parts


# =============================================================================
# 2. ASPHALT / CONCRETE ROAD VEHICLE DRAWBRIDGE — Frame + Leaf
# =============================================================================


def _build_asphalt_frame(mats: dict[str, bpy.types.Material], col: bpy.types.Collection) -> list[bpy.types.Object]:
    concrete = mats["M_SDB_FicsitConcrete"]
    asphalt = mats["M_SDB_AsphaltRoad"]
    steel = mats["M_SDB_FicsitSteel"]
    dark = mats["M_SDB_DarkStructuralSteel"]
    hazard = mats["M_SDB_HazardStripes"]
    parts: list[bpy.types.Object] = []

    # 1. Fixed Concrete & Asphalt Apron (X=[-8.00..-7.10], Y=[-4..4], Z=[-0.50..+0.50])
    parts.append(dc.part("AF_ApronConcrete", dc.bm_box((-7.55, 0.0, -0.15), (0.90, 8.00, 0.70)), concrete, col, 0.015))
    parts.append(dc.part("AF_ApronAsphalt", dc.bm_box((-7.55, 0.0, 0.35), (0.90, 6.88, 0.30)), asphalt, col, 0.012))
    for side in (-1.0, 1.0):
        s = "L" if side < 0 else "R"
        parts.append(dc.part(f"AF_ApronCurb_{s}", dc.bm_box((-7.55, side * 3.72, 0.36), (0.90, 0.56, 0.28)), concrete, col, 0.012))
    parts.append(dc.part("AF_ApronEdge", dc.bm_box((-7.13, 0.0, 0.485), (0.08, 6.84, 0.04)), dark, col, 0.004))
    _add_hinge_trunnions("AF", mats, col, parts)

    # 2. Architectural Poured Concrete Highway Gatehouse Piers + Dark Steel Upper Hoist Frame
    for side in (-1.0, 1.0):
        s = "L" if side < 0 else "R"
        cy = side * 3.72
        # Heavy poured concrete base & shaft Z=[0.50..6.20]
        parts.append(dc.part(f"AF_Plinth_{s}", dc.bm_box((-7.38, cy, 1.25), (1.26, 0.58, 1.50)), concrete, col, 0.018))
        parts.append(dc.part(f"AF_PlinthTrim_{s}", dc.bm_box((-7.38, cy, 2.02), (1.30, 0.60, 0.10)), dark, col, 0.008))
        parts.append(dc.part(f"AF_Shaft_{s}", dc.bm_box((-7.38, cy, 4.12), (1.16, 0.54, 4.12)), concrete, col, 0.016))
        # Recessed vertical steel accent straps on concrete piers
        for sz in (3.00, 4.80, 6.08):
            parts.append(dc.part(f"AF_Band_{s}_{sz:.1f}", dc.bm_box((-7.38, cy, sz), (1.20, 0.57, 0.14)), dark, col, 0.006))
        # Hazard warning stripe panel at bumper height facing roadway
        parts.append(dc.part(f"AF_RoadHaz_{s}", dc.bm_box((-6.74, cy, 1.15), (0.04, 0.48, 0.85)), hazard, col, 0.004))

        # Upper Dark Steel Hoist Headframe Z=[6.20..8.10]
        parts.append(dc.part(f"AF_UpperHead_{s}", dc.bm_box((-7.38, cy, 7.12), (1.18, 0.56, 1.84)), dark, col, 0.014))
        parts.append(dc.part(f"AF_UpperCap_{s}", dc.bm_box((-7.38, cy, 8.12), (1.28, 0.64, 0.18)), steel, col, 0.010))

        # Wire-rope pulley bracket at (X=-7.35, Y=+-3.30, Z=7.25)
        py = side * CABLE_Y
        parts.append(dc.part(f"AF_SheaveHousing_{s}", dc.bm_box((HOIST_X, py + side * 0.10, HOIST_Z), (0.62, 0.30, 0.46)), dark, col, 0.008))
        parts.append(dc.part(f"AF_SheaveWheel_{s}", dc.bm_cylinder((HOIST_X, py, HOIST_Z), 0.25, 0.11, 14, "Y"), steel, col, 0.0))

        # FICSIT LED Status Beacon on front (+X) concrete pier face
        _add_ficsit_status_beacon(f"AF_Beacon_{s}", -6.64, cy, 3.85, mats, col, parts)

    # Outer FICSIT electric hoist drive motor on -Y tower
    _add_motor_housing_pod("AF_Motor", -7.38, -4.04, 2.75, mats, col, parts)

    # 3. Overhead Concrete & Steel Highway Portal Beam (clear headroom Z >= 6.12 m!)
    parts.append(dc.part("AF_LintelConcrete", dc.bm_box((-7.38, 0.0, 6.68), (1.02, 7.00, 0.96)), concrete, col, 0.016))
    parts.append(dc.part("AF_LintelSteelBottom", dc.bm_box((-7.38, 0.0, 6.18), (0.94, 6.96, 0.16)), dark, col, 0.008))
    parts.append(dc.part("AF_LintelHazardF", dc.bm_box((-6.85, 0.0, 6.32), (0.04, 6.72, 0.18)), hazard, col, 0.004))
    parts.append(dc.part("AF_LintelHazardB", dc.bm_box((-7.91, 0.0, 6.32), (0.04, 6.72, 0.18)), hazard, col, 0.004))
    parts.append(dc.part("AF_TopGantry", dc.bm_box((-7.38, 0.0, 7.66), (0.90, 7.00, 0.38)), dark, col, 0.012))
    parts.append(dc.part("AF_DriveHousing", dc.bm_box((-7.38, 0.0, 7.98), (0.70, 1.80, 0.32)), steel, col, 0.012))
    for side in (-1.0, 1.0):
        s = "L" if side < 0 else "R"
        parts.append(dc.part(f"AF_Haunch_{s}", dc.bm_beam((-7.38, side * 3.44, 5.60), (-7.38, side * 2.72, 6.26), 0.36, 0.30), concrete, col, 0.012))

    # 4. Far-Bank Concrete & Asphalt Landing Abutment (X=[+7.76..+8.00])
    parts.append(dc.part("AF_FarConcrete", dc.bm_box((7.88, 0.0, -0.15), (0.24, 8.00, 0.70)), concrete, col, 0.010))
    parts.append(dc.part("AF_FarAsphalt", dc.bm_box((7.88, 0.0, 0.35), (0.24, 6.88, 0.30)), asphalt, col, 0.010))
    parts.append(dc.part("AF_FarStriker", dc.bm_box((7.78, 0.0, 0.485), (0.08, 6.84, 0.04)), dark, col, 0.004))
    for side in (-1.0, 1.0):
        s = "L" if side < 0 else "R"
        by = side * 3.72
        parts.append(dc.part(f"AF_FarPier_{s}", dc.bm_box((7.82, by, 0.98), (0.36, 0.48, 0.96)), concrete, col, 0.014))
        parts.append(dc.part(f"AF_FarCap_{s}", dc.bm_box((7.82, by, 1.50), (0.40, 0.52, 0.10)), dark, col, 0.008))
        parts.append(dc.part(f"AF_FarHaz_{s}", dc.bm_box((7.63, by, 1.08), (0.04, 0.38, 0.44)), hazard, col, 0.004))

    return parts


def _build_asphalt_leaf(mats: dict[str, bpy.types.Material], col: bpy.types.Collection) -> list[bpy.types.Object]:
    """SM_SDB_Drawbridge_Asphalt_Leaf: Smooth weathered asphalt roadway in structural steel/concrete chassis."""
    asphalt = mats["M_SDB_AsphaltRoad"]
    concrete = mats["M_SDB_FicsitConcrete"]
    steel = mats["M_SDB_FicsitSteel"]
    dark = mats["M_SDB_DarkStructuralSteel"]
    hazard = mats["M_SDB_HazardStripes"]
    parts: list[bpy.types.Object] = []

    # 1. Asphalt Roadway Slab Bays (top Z_leaf = +0.35 -> Actor Z = +0.50 m!)
    bay_len = 14.86 / 5.0
    for i in range(5):
        cx = (i + 0.5) * bay_len
        parts.append(dc.part(f"AL_AsphaltSlab_{i}", dc.bm_box((cx, 0.0, 0.17), (bay_len - 0.04, 6.24, 0.36)), asphalt, col, 0.012))
        if i > 0:
            sx = i * bay_len
            parts.append(dc.part(f"AL_ExpJoint_{i}", dc.bm_box((sx, 0.0, 0.24), (0.10, 6.32, 0.24)), dark, col, 0.005))

    # 2. Structural Steel Side Girders & Architectural Concrete Road Curbs (|Y| in [3.10..3.36])
    for side in (-1.0, 1.0):
        s = "L" if side < 0 else "R"
        cy = side * 3.23
        parts.append(dc.part(f"AL_SideGirder_{s}", dc.bm_box((7.43, cy, -0.04), (14.86, 0.26, 0.68)), dark, col, 0.010))
        parts.append(dc.part(f"AL_RoadCurb_{s}", dc.bm_box((7.43, cy, 0.40), (14.74, 0.24, 0.20)), concrete, col, 0.012))
        for bx in (0.85, 3.10, 5.30, 7.10, 9.50, 11.90, 14.10):
            parts.append(dc.part(f"AL_CurbClamp_{s}_{bx:.1f}", dc.bm_box((bx, cy, 0.41), (0.14, 0.28, 0.23)), dark, col, 0.005))
        parts.append(dc.part(f"AL_CurbHaz_{s}", dc.bm_box((13.90, cy - side * 0.125, 0.40), (1.30, 0.03, 0.14)), hazard, col, 0.003))

    # 3. Structural Steel Underside Chassis
    parts.append(dc.part("AL_UnderPlate", dc.bm_box((7.43, 0.0, -0.08), (14.64, 6.26, 0.14)), steel, col, 0.008))
    for sy in (-2.55, -0.85, 0.85, 2.55):
        parts.append(dc.part(f"AL_Beam_{sy:+.2f}", dc.bm_box((7.43, sy, -0.30), (14.70, 0.28, 0.40)), dark, col, 0.008))
    for jx in (0.50, 2.95, 5.40, 7.85, 10.30, 12.75, 14.35):
        parts.append(dc.part(f"AL_CrossGirder_{jx:.2f}", dc.bm_box((jx, 0.0, -0.28), (0.26, 6.46, 0.36)), dark, col, 0.008))
    parts.append(dc.part("AL_UnderStripe", dc.bm_box((7.43, 0.0, -0.47), (1.60, 4.20, 0.05)), hazard, col, 0.005))

    # 4. Hinge Barrels & Arms at X=0
    for idx, hy in enumerate((-2.80, -1.40, 0.0, 1.40, 2.80)):
        parts.append(dc.part(f"AL_HingeRing_{idx}", dc.bm_cylinder((0.0, hy, 0.0), 0.17, 0.24, 12, "Y"), dark, col, 0.0))
        parts.append(dc.part(f"AL_HingeArm_{idx}", dc.bm_box((0.80, hy, -0.48), (1.60, 0.24, 0.09)), dark, col, 0.005))

    # 5. Wire-Rope Clevis Anchor Brackets at (X=7.10, Y=+-3.30, Z=+0.45)
    for side in (-1.0, 1.0):
        s = "L" if side < 0 else "R"
        ay = side * CABLE_Y
        parts.append(dc.part(f"AL_ClevisBase_{s}", dc.bm_box((LEAF_CABLE_X, ay, 0.34), (0.72, 0.20, 0.46)), dark, col, 0.008))
        parts.append(dc.part(f"AL_ClevisEye_{s}", dc.bm_tube_ring((LEAF_CABLE_X, ay, LEAF_CABLE_Z + 0.05), 0.18, 0.11, 0.10, 14, "Y"), steel, col, 0.0))
        parts.append(dc.part(f"AL_ClevisPin_{s}", dc.bm_cylinder((LEAF_CABLE_X, ay, LEAF_CABLE_Z + 0.05), 0.065, 0.26, 10, "Y"), dark, col, 0.0))

    # 6. Far-End Beveled Steel Expansion Lip
    parts.append(dc.part("AL_FarLip", dc.bm_box((14.87, 0.0, 0.32), (0.14, 6.68, 0.08)), hazard, col, 0.006))
    return parts


# =============================================================================
# 3. SHARED ANIMATED HARDWARE — Motorized Grooved Hoist Drum + Braided Steel Wire-Rope Cable
# =============================================================================


def _build_hoist_drum(mats: dict[str, bpy.types.Material], col: bpy.types.Collection) -> list[bpy.types.Object]:
    """SM_SDB_VehicleDrawbridge_HoistDrum: Centered at (0,0,0), spans Y=[-3.52..+3.52], rotates around Y."""
    steel = mats["M_SDB_FicsitSteel"]
    dark = mats["M_SDB_DarkStructuralSteel"]
    rope = mats["M_SDB_SteelWireRope"]
    parts: list[bpy.types.Object] = []

    parts.append(dc.part("HD_Axle", dc.bm_cylinder((0.0, 0.0, 0.0), 0.12, 7.08, 12, "Y"), dark, col, 0.0))
    parts.append(dc.part("HD_Tube", dc.bm_cylinder((0.0, 0.0, 0.0), 0.20, 6.20, 12, "Y"), steel, col, 0.0))
    for side in (-1.0, 1.0):
        s = "L" if side < 0 else "R"
        # Wound wire-rope spool drum at Y = +-3.30
        parts.append(dc.part(f"HD_SpoolRope_{s}", dc.bm_cylinder((0.0, side * CABLE_Y, 0.0), 0.29, 0.38, 16, "Y"), rope, col, 0.0))
        parts.append(dc.part(f"HD_FlangeIn_{s}", dc.bm_cylinder((0.0, side * (CABLE_Y - 0.21), 0.0), 0.39, 0.06, 16, "Y"), dark, col, 0.0))
        parts.append(dc.part(f"HD_FlangeOut_{s}", dc.bm_cylinder((0.0, side * (CABLE_Y + 0.21), 0.0), 0.39, 0.06, 16, "Y"), dark, col, 0.0))
        # Industrial spur-gear drive collar
        parts.append(dc.part(f"HD_GearHub_{s}", dc.bm_cylinder((0.0, side * 2.82, 0.0), 0.34, 0.14, 14, "Y"), steel, col, 0.0))
        for k in range(8):
            ang = k * (math.pi / 4.0)
            parts.append(dc.part(f"HD_Tooth_{s}_{k}", dc.bm_box((0.37 * math.cos(ang), side * 2.82, 0.37 * math.sin(ang)), (0.09, 0.12, 0.09)), dark, col, 0.0))
    for cy in (-1.50, 0.0, 1.50):
        parts.append(dc.part(f"HD_Coupler_{cy:+.1f}", dc.bm_cylinder((0.0, cy, 0.0), 0.24, 0.16, 12, "Y"), dark, col, 0.0))
    return parts


def _build_wire_rope_cable(mats: dict[str, bpy.types.Material], col: bpy.types.Collection) -> list[bpy.types.Object]:
    """SM_SDB_VehicleDrawbridge_Cable: Taut twin-parallel braided steel wire-rope hoist cable from X=0..10.00m."""
    rope = mats["M_SDB_SteelWireRope"]
    dark = mats["M_SDB_DarkStructuralSteel"]
    steel = mats["M_SDB_FicsitSteel"]
    parts: list[bpy.types.Object] = []

    # Dual parallel high-tensile steel wire ropes (visually readable at distance!)
    for idx, dy in enumerate((-0.055, +0.055)):
        parts.append(dc.part(f"CB_Rope_{idx}", dc.bm_cylinder((CABLE_BASE_LEN * 0.5, dy, 0.0), 0.042, CABLE_BASE_LEN - 0.30, 12, "X"), rope, col, 0.0))
    # Periodic industrial cable spreader clamps
    for cx in (2.50, 5.00, 7.50):
        parts.append(dc.part(f"CB_Clamp_{cx:.1f}", dc.bm_box((cx, 0.0, 0.0), (0.14, 0.20, 0.12)), dark, col, 0.006))
    # Swaged steel thimble & clevis ferrules at both ends
    parts.append(dc.part("CB_FerruleStart", dc.bm_box((0.18, 0.0, 0.0), (0.36, 0.22, 0.18)), steel, col, 0.008))
    parts.append(dc.part("CB_FerruleEnd", dc.bm_box((CABLE_BASE_LEN - 0.18, 0.0, 0.0), (0.36, 0.22, 0.18)), steel, col, 0.008))
    return parts


def _frame_ucx(mesh_name: str) -> list[tuple[str, tuple[float, float, float], tuple[float, float, float]]]:
    """7-hull convex UCX strictly leaving |Y| < 3.44m, Z < 6.10m carriageway 100% open."""
    return [
        (f"UCX_{mesh_name}_01", (-7.55, 0.0, 0.0), (0.90, 8.00, 1.00)),
        (f"UCX_{mesh_name}_02", (-7.38, -3.72, 4.35), (1.22, 0.56, 7.70)),
        (f"UCX_{mesh_name}_03", (-7.38, 3.72, 4.35), (1.22, 0.56, 7.70)),
        (f"UCX_{mesh_name}_04", (-7.38, 0.0, 7.15), (1.06, 7.00, 2.00)),
        (f"UCX_{mesh_name}_05", (7.88, 0.0, 0.0), (0.24, 8.00, 1.00)),
        (f"UCX_{mesh_name}_06", (7.82, -3.74, 1.00), (0.38, 0.46, 1.00)),
        (f"UCX_{mesh_name}_07", (7.82, 3.74, 1.00), (0.38, 0.46, 1.00)),
    ]


def _leaf_ucx(mesh_name: str) -> list[tuple[str, tuple[float, float, float], tuple[float, float, float]]]:
    return [
        (f"UCX_{mesh_name}_01", (7.43, 0.0, -0.08), (14.86, 6.72, 0.86)),
    ]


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
        texels_per_meter=0.50,
    )


def _build_and_render_composite(
    comp_name: str,
    icon_base: str,
    frame_builder,
    leaf_builder,
    preview_lift_deg: float = 9.0,
) -> None:
    col = dc.reset_scene()
    mats = dc.ensure_ficsit_materials()
    all_objs: list[bpy.types.Object] = []

    def add_piece(builder, xf: Matrix) -> None:
        objs = builder(mats, col)
        for o in objs:
            dc.apply_box_uv(o.data, texels_per_meter=0.50)
            o.matrix_world = xf @ o.matrix_world
            all_objs.append(o)

    add_piece(frame_builder, Matrix.Identity(4))
    add_piece(_build_hoist_drum, Matrix.Translation(Vector((HOIST_X, 0.0, HOIST_Z))))

    rad = math.radians(preview_lift_deg)
    rot_leaf = Euler((0.0, -rad, 0.0), "XYZ").to_matrix().to_4x4()
    add_piece(leaf_builder, Matrix.Translation(Vector((PIVOT_X, 0.0, PIVOT_Z))) @ rot_leaf)

    anchor_x = PIVOT_X + LEAF_CABLE_X * math.cos(rad) - LEAF_CABLE_Z * math.sin(rad)
    anchor_z = PIVOT_Z + LEAF_CABLE_X * math.sin(rad) + LEAF_CABLE_Z * math.cos(rad)
    dx = anchor_x - HOIST_X
    dz = anchor_z - HOIST_Z
    cable_len = math.hypot(dx, dz)
    cable_pitch = math.atan2(dz, dx)
    scale_x = cable_len / CABLE_BASE_LEN
    for side in (-1.0, 1.0):
        xf_cable = (
            Matrix.Translation(Vector((HOIST_X, side * CABLE_Y, HOIST_Z)))
            @ Euler((0.0, -cable_pitch, 0.0), "XYZ").to_matrix().to_4x4()
            @ Matrix.Diagonal((scale_x, 1.0, 1.0, 1.0))
        )
        add_piece(_build_wire_rope_cable, xf_cable)

    dc.render_composite_icon(comp_name, all_objs, col, icon_base, az_deg=38.0, el_deg=24.0, lens_mm=44.0, pad=1.15)


def main() -> int:
    _export_piece("SM_SDB_Drawbridge_Steel_Frame", _build_steel_frame, _frame_ucx("SM_SDB_Drawbridge_Steel_Frame"), 14000)
    _export_piece("SM_SDB_Drawbridge_Steel_Leaf", _build_steel_leaf, _leaf_ucx("SM_SDB_Drawbridge_Steel_Leaf"), 10000)
    _export_piece("SM_SDB_Drawbridge_Asphalt_Frame", _build_asphalt_frame, _frame_ucx("SM_SDB_Drawbridge_Asphalt_Frame"), 14000)
    _export_piece("SM_SDB_Drawbridge_Asphalt_Leaf", _build_asphalt_leaf, _leaf_ucx("SM_SDB_Drawbridge_Asphalt_Leaf"), 10000)
    _export_piece("SM_SDB_VehicleDrawbridge_HoistDrum", _build_hoist_drum, [], 4000)
    _export_piece("SM_SDB_VehicleDrawbridge_Cable", _build_wire_rope_cable, [], 2500)

    _build_and_render_composite("SteelDrawbridge", "T_Icon_SteelDrawbridge", _build_steel_frame, _build_steel_leaf, preview_lift_deg=9.0)
    _build_and_render_composite("AsphaltDrawbridge", "T_Icon_AsphaltDrawbridge", _build_asphalt_frame, _build_asphalt_leaf, preview_lift_deg=9.0)
    print("Vehicle Drawbridges generation complete.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
