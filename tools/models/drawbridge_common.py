#!/usr/bin/env python3
"""
Shared Blender 5.3.0 modeling, FICSIT PBR material, dual-UV, Z-fighting fix,
UE5 FBX export, and Cycles studio icon rendering utilities for SatisfactoryDrawbridge.
"""

from __future__ import annotations

import math
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

REPO_ROOT = Path(__file__).resolve().parents[2]
TEX_DIR = REPO_ROOT / "assets" / "textures" / "ue_ready"
MESH_EXPORT_DIR = REPO_ROOT / "assets" / "exports" / "meshes"
ICON_DIR = REPO_ROOT / "assets" / "exports" / "icons"
COMPOSITE_DIR = REPO_ROOT / "build" / "icon_scenes"

SKILL_SCRIPTS_DIR = Path(
    "/home/drakkhis/.gemini/config/plugins/satisfactory-overhaul-kit/skills/satisfactory-mesh-icon-qa/scripts"
)
if str(SKILL_SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(SKILL_SCRIPTS_DIR))

import zfighting_fix  # noqa: E402


MATERIAL_SPECS: dict[str, tuple[str, str, str]] = {
    "M_SDB_FicsitSteel": (
        "T_SDB_FicsitSteel_BC.png",
        "T_SDB_FicsitSteel_N.png",
        "T_SDB_FicsitSteel_ORM.png",
    ),
    "M_SDB_DarkStructuralSteel": (
        "T_SDB_DarkStructuralSteel_BC.png",
        "T_SDB_DarkStructuralSteel_N.png",
        "T_SDB_DarkStructuralSteel_ORM.png",
    ),
    "M_SDB_GripMetalDeck": (
        "T_SDB_GripMetalDeck_BC.png",
        "T_SDB_GripMetalDeck_N.png",
        "T_SDB_GripMetalDeck_ORM.png",
    ),
    "M_SDB_AsphaltRoad": (
        "T_SDB_AsphaltRoad_BC.png",
        "T_SDB_AsphaltRoad_N.png",
        "T_SDB_AsphaltRoad_ORM.png",
    ),
    "M_SDB_FicsitConcrete": (
        "T_SDB_FicsitConcrete_BC.png",
        "T_SDB_FicsitConcrete_N.png",
        "T_SDB_FicsitConcrete_ORM.png",
    ),
    "M_SDB_HazardStripes": (
        "T_SDB_HazardStripes_BC.png",
        "T_SDB_HazardStripes_N.png",
        "T_SDB_HazardStripes_ORM.png",
    ),
    "M_SDB_SteelWireRope": (
        "T_SDB_SteelWireRope_BC.png",
        "T_SDB_SteelWireRope_N.png",
        "T_SDB_SteelWireRope_ORM.png",
    ),
}


def reset_scene() -> bpy.types.Collection:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 1.0

    col = bpy.data.collections.new("Export_Model")
    scene.collection.children.link(col)
    return col


def _load_image(path: Path, colorspace: str) -> bpy.types.Image:
    img = bpy.data.images.load(str(path), check_existing=True)
    img.colorspace_settings.name = colorspace
    return img


def ensure_ficsit_materials() -> dict[str, bpy.types.Material]:
    """Create Blender Cycles preview materials matching our cooked UE5 M_SDB_* materials."""
    mats: dict[str, bpy.types.Material] = {}
    for mat_name, (bc_f, n_f, orm_f) in MATERIAL_SPECS.items():
        mat = bpy.data.materials.get(mat_name)
        if mat is None:
            mat = bpy.data.materials.new(name=mat_name)
        mat.use_nodes = True
        mat.use_fake_user = True
        nt = mat.node_tree
        nt.nodes.clear()

        out = nt.nodes.new("ShaderNodeOutputMaterial")
        out.location = (600, 0)
        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
        bsdf.location = (280, 0)

        tex_bc = nt.nodes.new("ShaderNodeTexImage")
        tex_bc.location = (-420, 260)
        tex_bc.image = _load_image(TEX_DIR / bc_f, "sRGB")

        tex_orm = nt.nodes.new("ShaderNodeTexImage")
        tex_orm.location = (-420, 0)
        tex_orm.image = _load_image(TEX_DIR / orm_f, "Non-Color")

        sep = nt.nodes.new("ShaderNodeSeparateColor")
        sep.location = (-120, 0)
        nt.links.new(tex_orm.outputs["Color"], sep.inputs["Color"])

        # Multiply BC * AO for Cycles preview realism
        mix_ao = nt.nodes.new("ShaderNodeMix")
        mix_ao.data_type = "RGBA"
        mix_ao.blend_type = "MULTIPLY"
        mix_ao.inputs["Factor"].default_value = 0.65
        mix_ao.location = (40, 220)
        nt.links.new(tex_bc.outputs["Color"], mix_ao.inputs["A"])
        nt.links.new(sep.outputs["Red"], mix_ao.inputs["B"])
        nt.links.new(mix_ao.outputs["Result"], bsdf.inputs["Base Color"])

        nt.links.new(sep.outputs["Green"], bsdf.inputs["Roughness"])
        nt.links.new(sep.outputs["Blue"], bsdf.inputs["Metallic"])

        # DirectX Normal -> flip G for Blender OpenGL NormalMap preview
        tex_n = nt.nodes.new("ShaderNodeTexImage")
        tex_n.location = (-580, -280)
        tex_n.image = _load_image(TEX_DIR / n_f, "Non-Color")

        sep_n = nt.nodes.new("ShaderNodeSeparateColor")
        sep_n.location = (-320, -280)
        inv_g = nt.nodes.new("ShaderNodeMath")
        inv_g.operation = "SUBTRACT"
        inv_g.inputs[0].default_value = 1.0
        inv_g.location = (-160, -310)
        comb_n = nt.nodes.new("ShaderNodeCombineColor")
        comb_n.location = (-10, -280)
        nmap = nt.nodes.new("ShaderNodeNormalMap")
        nmap.location = (130, -280)
        nmap.inputs["Strength"].default_value = 1.0

        nt.links.new(tex_n.outputs["Color"], sep_n.inputs["Color"])
        nt.links.new(sep_n.outputs["Red"], comb_n.inputs["Red"])
        nt.links.new(sep_n.outputs["Green"], inv_g.inputs[1])
        nt.links.new(inv_g.outputs["Value"], comb_n.inputs["Green"])
        nt.links.new(sep_n.outputs["Blue"], comb_n.inputs["Blue"])
        nt.links.new(comb_n.outputs["Color"], nmap.inputs["Color"])
        nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])

        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
        mats[mat_name] = mat

    # Emissive FICSIT Status LED Beacon (swapped at runtime: Amber=Auto, Green=Open, Red=Closed)
    beacon = bpy.data.materials.get("M_SDB_StatusBeacon") or bpy.data.materials.new("M_SDB_StatusBeacon")
    beacon.use_nodes = True
    beacon.use_fake_user = True
    nt = beacon.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = (0.14, 0.08, 0.02, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.20
    if "Emission Color" in bsdf.inputs:
        bsdf.inputs["Emission Color"].default_value = (1.0, 0.58, 0.08, 1.0)
    if "Emission Strength" in bsdf.inputs:
        bsdf.inputs["Emission Strength"].default_value = 7.5
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    mats["M_SDB_StatusBeacon"] = beacon
    return mats


# =============================================================================
# BMesh Primitives
# =============================================================================


def bm_box(center: tuple[float, float, float], size: tuple[float, float, float]) -> bmesh.types.BMesh:
    bm = bmesh.new()
    mat = Matrix.Translation(Vector(center)) @ Matrix.Diagonal((size[0], size[1], size[2], 1.0))
    bmesh.ops.create_cube(bm, size=1.0, matrix=mat)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def bm_cylinder(
    center: tuple[float, float, float],
    radius: float,
    depth: float,
    segments: int = 16,
    axis: str = "Z",
    radius2: float | None = None,
) -> bmesh.types.BMesh:
    bm = bmesh.new()
    r2 = radius if radius2 is None else radius2
    bmesh.ops.create_cone(
        bm,
        cap_ends=True,
        cap_tris=False,
        segments=segments,
        radius1=radius,
        radius2=r2,
        depth=depth,
    )
    rot = Matrix.Identity(4)
    if axis == "X":
        rot = Euler((0.0, math.pi * 0.5, 0.0), "XYZ").to_matrix().to_4x4()
    elif axis == "Y":
        rot = Euler((math.pi * 0.5, 0.0, 0.0), "XYZ").to_matrix().to_4x4()
    bmesh.ops.transform(bm, matrix=Matrix.Translation(Vector(center)) @ rot, verts=bm.verts)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def bm_beam(
    p0: tuple[float, float, float],
    p1: tuple[float, float, float],
    w: float,
    h: float,
) -> bmesh.types.BMesh:
    """Create a rectangular structural strut spanning from p0 to p1."""
    v0 = Vector(p0)
    v1 = Vector(p1)
    diff = v1 - v0
    length = diff.length
    if length < 1e-5:
        return bm_box(p0, (w, w, h))
    mid = (v0 + v1) * 0.5
    q = Vector((1.0, 0.0, 0.0)).rotation_difference(diff.normalized())
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0, matrix=Matrix.Diagonal((length, w, h, 1.0)))
    bmesh.ops.transform(bm, matrix=Matrix.Translation(mid) @ q.to_matrix().to_4x4(), verts=bm.verts)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def bm_tube_ring(
    center: tuple[float, float, float],
    outer_r: float,
    inner_r: float,
    depth: float,
    segments: int = 16,
    axis: str = "Z",
) -> bmesh.types.BMesh:
    """Create a closed hollow cylindrical ring (gear rim, flange, bearing collar)."""
    bm = bmesh.new()
    half = depth * 0.5
    o_bot, o_top, i_bot, i_top = [], [], [], []
    for k in range(segments):
        ang = (2.0 * math.pi * k) / segments
        ca, sa = math.cos(ang), math.sin(ang)
        o_bot.append(bm.verts.new((outer_r * ca, outer_r * sa, -half)))
        o_top.append(bm.verts.new((outer_r * ca, outer_r * sa, half)))
        i_bot.append(bm.verts.new((inner_r * ca, inner_r * sa, -half)))
        i_top.append(bm.verts.new((inner_r * ca, inner_r * sa, half)))
    for k in range(segments):
        kn = (k + 1) % segments
        bm.faces.new((o_bot[k], o_bot[kn], o_top[kn], o_top[k]))
        bm.faces.new((i_bot[kn], i_bot[k], i_top[k], i_top[kn]))
        bm.faces.new((o_top[k], o_top[kn], i_top[kn], i_top[k]))
        bm.faces.new((i_bot[k], i_bot[kn], o_bot[kn], o_bot[k]))
    rot = Matrix.Identity(4)
    if axis == "X":
        rot = Euler((0.0, math.pi * 0.5, 0.0), "XYZ").to_matrix().to_4x4()
    elif axis == "Y":
        rot = Euler((math.pi * 0.5, 0.0, 0.0), "XYZ").to_matrix().to_4x4()
    bmesh.ops.transform(bm, matrix=Matrix.Translation(Vector(center)) @ rot, verts=bm.verts)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def bm_wedge_prism(corners_xz: list[tuple[float, float]], y_min: float, y_max: float) -> bmesh.types.BMesh:
    bm = bmesh.new()
    v_lo = [bm.verts.new((x, y_min, z)) for x, z in corners_xz]
    v_hi = [bm.verts.new((x, y_max, z)) for x, z in corners_xz]
    n = len(corners_xz)
    bm.faces.new(list(reversed(v_lo)))
    bm.faces.new(v_hi)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((v_lo[i], v_lo[j], v_hi[j], v_hi[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def part(
    name: str,
    bm: bmesh.types.BMesh,
    mat: bpy.types.Material,
    col: bpy.types.Collection,
    bevel: float = 0.012,
    smooth: bool = True,
) -> bpy.types.Object:
    """Create a beveled hard-surface mesh object linked into col."""
    if bevel > 0.0:
        bmesh.ops.bevel(
            bm,
            geom=list(bm.edges),
            offset=bevel,
            offset_type="OFFSET",
            segments=1,
            profile=0.5,
            affect="EDGES",
            clamp_overlap=True,
        )
    # Triangulate any n-gons cleanly (quads/tris only -> zero n-gon warnings)
    ngons = [f for f in bm.faces if len(f.verts) > 4]
    if ngons:
        bmesh.ops.triangulate(bm, faces=ngons)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()

    mesh.materials.append(mat)
    if smooth:
        mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))

    obj = bpy.data.objects.new(name, mesh)
    col.objects.link(obj)
    return obj


# =============================================================================
# UV0 Box Projection, UV1 Lightmap Pack, Weighted Normals & Export
# =============================================================================


def apply_box_uv(mesh: bpy.types.Mesh, texels_per_meter: float = 0.50, uv_name: str = "UVMap") -> None:
    bm = bmesh.new()
    bm.from_mesh(mesh)
    uv_layer = bm.loops.layers.uv.get(uv_name) or bm.loops.layers.uv.new(uv_name)
    scale = float(texels_per_meter)
    for f in bm.faces:
        n = f.normal
        ax, ay, az = abs(n.x), abs(n.y), abs(n.z)
        for loop in f.loops:
            co = loop.vert.co
            if az >= ax and az >= ay:
                u, v = co.x * scale, co.y * scale
            elif ax >= ay:
                u, v = co.y * scale, co.z * scale
            else:
                u, v = co.x * scale, co.z * scale
            loop[uv_layer].uv = (u, v)
    bm.to_mesh(mesh)
    bm.free()


def build_lightmap_uv1(obj: bpy.types.Object) -> None:
    mesh = obj.data
    if "UVMap_Lightmap" not in mesh.uv_layers:
        mesh.uv_layers.new(name="UVMap_Lightmap")
    mesh.uv_layers.active = mesh.uv_layers["UVMap_Lightmap"]
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66.0), island_margin=0.02, area_weight=0.0, scale_to_bounds=True)
    bpy.ops.object.mode_set(mode="OBJECT")
    mesh.uv_layers.active = mesh.uv_layers["UVMap"]


def apply_weighted_normals(obj: bpy.types.Object, sharp_angle_deg: float = 42.0) -> None:
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj

    # Mark sharp edges cleanly above threshold so WeightedNormal keeps crisp chamfers
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    thresh = math.radians(sharp_angle_deg)
    for e in bm.edges:
        if len(e.link_faces) == 2:
            e.smooth = e.calc_face_angle(0.0) < thresh
        else:
            e.smooth = False
    bm.to_mesh(obj.data)
    bm.free()

    wn = obj.modifiers.new(name="WeightedNormal", type="WEIGHTED_NORMAL")
    wn.keep_sharp = True
    wn.weight = 50
    bpy.ops.object.modifier_apply(modifier=wn.name)


def join_parts(parts: list[bpy.types.Object], final_name: str, col: bpy.types.Collection) -> bpy.types.Object:
    bpy.ops.object.select_all(action="DESELECT")
    for o in parts:
        o.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    if len(parts) > 1:
        bpy.ops.object.join()
    hero = bpy.context.view_layer.objects.active
    hero.name = final_name
    hero.data.name = final_name
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    if hero.name not in col.objects:
        col.objects.link(hero)
    return hero


def create_ucx_boxes(
    ucx_specs: list[tuple[str, tuple[float, float, float], tuple[float, float, float]]],
    col: bpy.types.Collection,
) -> list[bpy.types.Object]:
    out: list[bpy.types.Object] = []
    for uname, center, size in ucx_specs:
        bm = bm_box(center, size)
        mesh = bpy.data.meshes.new(uname)
        bm.to_mesh(mesh)
        bm.free()
        obj = bpy.data.objects.new(uname, mesh)
        obj.display_type = "WIRE"
        col.objects.link(obj)
        out.append(obj)
    return out


def finalize_and_export(
    mesh_name: str,
    parts: list[bpy.types.Object],
    ucx_specs: list[tuple[str, tuple[float, float, float], tuple[float, float, float]]],
    col: bpy.types.Collection,
    blend_out: Path,
    fbx_out: Path,
    tri_budget: int,
    texels_per_meter: float = 0.50,
) -> None:
    hero = join_parts(parts, mesh_name, col)

    # Ensure every individual part remains cleanly closed (avoid post-join remove_doubles creating non-manifold shared edges)
    bm = bmesh.new()
    bm.from_mesh(hero.data)
    ngons = [f for f in bm.faces if len(f.verts) > 4]
    if ngons:
        bmesh.ops.triangulate(bm, faces=ngons)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(hero.data)
    bm.free()

    apply_box_uv(hero.data, texels_per_meter=texels_per_meter, uv_name="UVMap")
    build_lightmap_uv1(hero)
    apply_weighted_normals(hero, sharp_angle_deg=42.0)

    # Resolve any accidental coplanar Z-fighting triangles automatically
    zfighting_fix.resolve_zfighting(col)

    tris = sum(max(len(p.vertices) - 2, 1) for p in hero.data.polygons)
    print(f"[{mesh_name}] Final tris={tris} (budget {tri_budget}), mats={[m.name for m in hero.data.materials]}")
    if tris > tri_budget:
        raise RuntimeError(f"{mesh_name} tri count {tris} exceeds budget {tri_budget}!")

    ucx_objs = create_ucx_boxes(ucx_specs, col)

    blend_out.parent.mkdir(parents=True, exist_ok=True)
    fbx_out.parent.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(blend_out))

    bpy.ops.object.select_all(action="DESELECT")
    hero.select_set(True)
    for u in ucx_objs:
        u.select_set(True)
    bpy.context.view_layer.objects.active = hero

    bpy.ops.export_scene.fbx(
        filepath=str(fbx_out),
        use_selection=True,
        global_scale=1.0,
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_NONE",
        axis_forward="-Z",
        axis_up="Y",
        use_mesh_modifiers=True,
        mesh_smooth_type="FACE",
        use_tspace=True,
        add_leaf_bones=False,
        bake_anim=False,
        path_mode="AUTO",
    )
    print(f"[EXPORT OK] {fbx_out.name}")


# =============================================================================
# Composite Scene Framing & Cycles Studio Icon Rendering
# =============================================================================


def _point_at(obj: bpy.types.Object, target: Vector) -> None:
    direction = target - obj.location
    obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()


def render_composite_icon(
    composite_name: str,
    objs: list[bpy.types.Object],
    col: bpy.types.Collection,
    icon_base_name: str,
    az_deg: float = 38.0,
    el_deg: float = 24.0,
    lens_mm: float = 44.0,
    pad: float = 1.15,
) -> Path:
    """Save assembled composite .blend (with SM_ name for 4-panel look-dev) & render 512/256 transparent icons."""
    # Join into one SM_ composite object so ue5_aaa_lookdev_check.py isolates it cleanly!
    comp_obj = join_parts(objs, f"SM_SDB_{composite_name}_Composite", col)
    apply_weighted_normals(comp_obj, sharp_angle_deg=42.0)

    bpy.context.view_layer.update()
    mins = Vector((float("inf"), float("inf"), float("inf")))
    maxs = Vector((float("-inf"), float("-inf"), float("-inf")))
    for c in comp_obj.bound_box:
        wc = comp_obj.matrix_world @ Vector(c)
        mins.x, mins.y, mins.z = min(mins.x, wc.x), min(mins.y, wc.y), min(mins.z, wc.z)
        maxs.x, maxs.y, maxs.z = max(maxs.x, wc.x), max(maxs.y, wc.y), max(maxs.z, wc.z)
    target = (mins + maxs) * 0.5
    radius = max((maxs - mins).length * 0.5, 1.0)

    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 48
    scene.cycles.use_denoising = True
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "AgX"

    # Subtle neutral studio world
    world = bpy.data.worlds.new("Icon_World")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs["Color"].default_value = (0.35, 0.42, 0.52, 1.0)
        bg.inputs["Strength"].default_value = 0.45

    cam_data = bpy.data.cameras.new("Icon_Cam")
    cam_data.lens = lens_mm
    cam_data.clip_end = 500.0
    cam = bpy.data.objects.new("Icon_Cam", cam_data)
    scene.collection.objects.link(cam)
    scene.camera = cam

    fov_half = math.atan(18.0 / lens_mm)
    dist = (radius / math.sin(fov_half)) * pad
    az = math.radians(az_deg)
    el = math.radians(el_deg)
    cam_dir = Vector((math.cos(el) * math.cos(az), -math.cos(el) * math.sin(az), math.sin(el)))
    cam.location = target + cam_dir * dist
    _point_at(cam, target)

    # 3-point scale-aware studio lighting
    def add_area(lname: str, offset: Vector, energy_scale: float, size_f: float, color: tuple[float, float, float]) -> None:
        ld = bpy.data.lights.new(lname, type="AREA")
        ld.size = radius * size_f
        ld.color = color
        pos = target + offset * (radius * 2.2)
        d_sq = (pos - target).length ** 2
        ld.energy = energy_scale * d_sq
        lo = bpy.data.objects.new(lname, ld)
        scene.collection.objects.link(lo)
        lo.location = pos
        _point_at(lo, target)

    add_area("KeyLight", Vector((0.85, -0.85, 1.10)), 22.0, 0.9, (1.0, 0.96, 0.90))
    add_area("FillLight", Vector((-0.90, -0.60, 0.60)), 9.5, 1.2, (0.82, 0.90, 1.0))
    add_area("RimLight", Vector((-0.65, 1.05, 0.95)), 14.0, 0.8, (0.92, 0.96, 1.0))

    COMPOSITE_DIR.mkdir(parents=True, exist_ok=True)
    ICON_DIR.mkdir(parents=True, exist_ok=True)
    comp_blend = COMPOSITE_DIR / f"Composite_{composite_name}.blend"
    bpy.ops.wm.save_as_mainfile(filepath=str(comp_blend))

    for res in (512, 256):
        scene.render.resolution_x = res
        scene.render.resolution_y = res
        scene.render.resolution_percentage = 100
        out_png = ICON_DIR / f"{icon_base_name}_{res}.png"
        scene.render.filepath = str(out_png)
        bpy.ops.render.render(write_still=True)
        print(f"[ICON OK] {out_png.name}")

    return comp_blend
