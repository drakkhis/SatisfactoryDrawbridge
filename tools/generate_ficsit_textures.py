#!/usr/bin/env python3
"""
Procedural 1024x1024 seamless vanilla-Satisfactory FICSIT PBR texture generator
for SatisfactoryDrawbridge.

Generates into assets/textures/ue_ready/:
  - T_SDB_FicsitSteel_{BC,N,ORM}.png
  - T_SDB_DarkStructuralSteel_{BC,N,ORM}.png
  - T_SDB_GripMetalDeck_{BC,N,ORM}.png
  - T_SDB_AsphaltRoad_{BC,N,ORM}.png
  - T_SDB_FicsitConcrete_{BC,N,ORM}.png
  - T_SDB_HazardStripes_{BC,N,ORM}.png
  - T_SDB_SteelWireRope_{BC,N,ORM}.png
  - MacroVariation_Linear.png

Conventions (UE 5.6.1-CSS DirectX PBR):
  - _BC.png : 8-bit sRGB RGB
  - _N.png  : 8-bit DirectX NormalDX (+X right, -Y green down/embossed, +Z up)
  - _ORM.png: 8-bit linear RGB (R = AO, G = Roughness, B = Metallic)
"""

from __future__ import annotations

import math
from pathlib import Path

import numpy as np
from PIL import Image

REPO_ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = REPO_ROOT / "assets" / "textures" / "ue_ready"
SIZE = 1024


def _tileable_noise(size: int, period: int, seed: int) -> np.ndarray:
    """Smooth bicubic-like tileable value noise in [0, 1] via periodic grid + smoothstep."""
    rng = np.random.default_rng(seed)
    grid = rng.random((period, period), dtype=np.float32)

    coords = np.linspace(0.0, float(period), size, endpoint=False, dtype=np.float32)
    xi = np.floor(coords).astype(np.int32)
    xf = coords - xi
    u = xf * xf * (3.0 - 2.0 * xf)

    x0 = xi % period
    x1 = (xi + 1) % period

    g00 = grid[np.ix_(x0, x0)]
    g10 = grid[np.ix_(x0, x1)]
    g01 = grid[np.ix_(x1, x0)]
    g11 = grid[np.ix_(x1, x1)]

    ux = u[None, :]
    uy = u[:, None]
    top = g00 * (1.0 - ux) + g10 * ux
    bot = g01 * (1.0 - ux) + g11 * ux
    return top * (1.0 - uy) + bot * uy


def _fbm(size: int, periods: tuple[int, ...], weights: tuple[float, ...], seed: int) -> np.ndarray:
    acc = np.zeros((size, size), dtype=np.float32)
    wsum = 0.0
    for idx, (p, w) in enumerate(zip(periods, weights)):
        acc += w * _tileable_noise(size, p, seed + idx * 97)
        wsum += w
    return acc / max(wsum, 1e-6)


def _height_to_normal_dx(height: np.ndarray, strength: float) -> np.ndarray:
    """Convert periodic heightfield [0, 1] -> UE5 DirectX Normal map (0..255 uint8 RGB)."""
    # Periodic central differences
    dx = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * 0.5 * strength
    dy = (np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * 0.5 * strength
    # DirectX normal: nx = -dh/dx, ny = +dh/dy (green points down in image Y+ for embossed bumps!)
    nx = -dx
    ny = dy
    nz = np.ones_like(height, dtype=np.float32)
    inv_len = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz + 1e-8)
    nx *= inv_len
    ny *= inv_len
    nz *= inv_len
    rgb = np.stack([nx * 0.5 + 0.5, ny * 0.5 + 0.5, nz * 0.5 + 0.5], axis=-1)
    return np.clip(rgb * 255.0 + 0.5, 0.0, 255.0).astype(np.uint8)


def _save_rgb(path: Path, arr_float01: np.ndarray) -> None:
    arr_u8 = np.clip(arr_float01 * 255.0 + 0.5, 0.0, 255.0).astype(np.uint8)
    Image.fromarray(arr_u8, mode="RGB").save(path)


def _save_pbr_set(
    prefix: str,
    base_color: np.ndarray,
    height: np.ndarray,
    normal_strength: float,
    ao: np.ndarray,
    roughness: np.ndarray,
    metallic: np.ndarray,
) -> None:
    _save_rgb(OUT_DIR / f"{prefix}_BC.png", base_color)
    norm = _height_to_normal_dx(height, normal_strength)
    Image.fromarray(norm, mode="RGB").save(OUT_DIR / f"{prefix}_N.png")
    orm = np.stack([ao, roughness, metallic], axis=-1)
    _save_rgb(OUT_DIR / f"{prefix}_ORM.png", orm)
    print(f"[TEX OK] {prefix}_{{BC,N,ORM}}.png")


def _uv_grids(size: int) -> tuple[np.ndarray, np.ndarray]:
    t = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)
    return np.meshgrid(t, t)


def gen_ficsit_steel() -> None:
    """Neutral light-slate industrial painted steel plate (Customizer-paintable)."""
    u, v = _uv_grids(SIZE)
    grain_x = _fbm(SIZE, (8, 32, 128), (0.35, 0.35, 0.30), seed=101)
    fine_brush = _tileable_noise(SIZE, 256, seed=109) * 0.5 + _tileable_noise(SIZE, 64, seed=113) * 0.5
    # Subtle horizontal brushed streak
    brush = 0.7 * fine_brush + 0.3 * np.roll(fine_brush, 2, axis=1)

    # 2x2 modular FICSIT industrial panel seams
    pu = (u * 2.0) % 1.0
    pv = (v * 2.0) % 1.0
    du = np.minimum(pu, 1.0 - pu)
    dv = np.minimum(pv, 1.0 - pv)
    seam_d = np.minimum(du, dv)
    seam = np.clip(1.0 - seam_d / 0.011, 0.0, 1.0)
    seam = seam * seam

    # Corner recessed rivets/bolts inside each panel
    rivets = np.zeros_like(u)
    for ru in (0.06, 0.50, 0.94):
        for rv in (0.06, 0.94):
            dist = np.sqrt((pu - ru) ** 2 + (pv - rv) ** 2)
            rivets = np.maximum(rivets, np.clip(1.0 - dist / 0.014, 0.0, 1.0))

    height = 0.55 + 0.06 * grain_x + 0.04 * brush - 0.32 * seam + 0.14 * rivets
    # Neutral light steel #9DA3AA so Customizer paint swatches apply cleanly
    base = np.zeros((SIZE, SIZE, 3), dtype=np.float32)
    shade = 0.94 + 0.09 * (grain_x - 0.5) + 0.04 * (brush - 0.5) - 0.22 * seam + 0.04 * rivets
    base[..., 0] = 0.615 * shade
    base[..., 1] = 0.638 * shade
    base[..., 2] = 0.667 * shade

    ao = np.clip(1.0 - 0.42 * seam - 0.08 * (1.0 - grain_x) - 0.10 * rivets * (1.0 - rivets) * 4.0, 0.35, 1.0)
    rough = np.clip(0.41 + 0.08 * (grain_x - 0.5) + 0.14 * seam - 0.06 * rivets, 0.28, 0.65)
    metal = np.clip(0.62 + 0.12 * rivets - 0.20 * seam, 0.35, 0.85)
    _save_pbr_set("T_SDB_FicsitSteel", base, height, 6.5, ao, rough, metal)


def gen_dark_structural_steel() -> None:
    """Heavy dark gunmetal/carbon steel structural beams, girders, hoist drums."""
    u, v = _uv_grids(SIZE)
    macro = _fbm(SIZE, (6, 18, 64, 192), (0.30, 0.30, 0.25, 0.15), seed=201)
    # Subtle rolled-steel directional mill marks
    streaks = _tileable_noise(SIZE, 128, seed=211)
    streaks = (streaks + np.roll(streaks, 1, axis=1) + np.roll(streaks, -1, axis=1)) / 3.0

    # Faint flange weld/bolt lines
    pv = (v * 4.0) % 1.0
    seam = np.clip(1.0 - np.minimum(pv, 1.0 - pv) / 0.010, 0.0, 1.0) ** 2

    height = 0.50 + 0.08 * macro + 0.05 * streaks - 0.22 * seam
    shade = 0.92 + 0.14 * (macro - 0.5) + 0.05 * (streaks - 0.5) - 0.18 * seam
    base = np.zeros((SIZE, SIZE, 3), dtype=np.float32)
    base[..., 0] = 0.225 * shade
    base[..., 1] = 0.245 * shade
    base[..., 2] = 0.275 * shade

    ao = np.clip(1.0 - 0.35 * seam - 0.10 * (1.0 - macro), 0.45, 1.0)
    rough = np.clip(0.38 + 0.10 * (macro - 0.5) + 0.12 * seam, 0.26, 0.58)
    metal = np.clip(0.86 - 0.14 * seam, 0.65, 0.92)
    _save_pbr_set("T_SDB_DarkStructuralSteel", base, height, 5.5, ao, rough, metal)


def gen_grip_metal_deck() -> None:
    """Vanilla-matching FICSIT diamond-plate industrial tread steel deck."""
    u, v = _uv_grids(SIZE)
    cells = 16.0
    cu = (u * cells) % 1.0 - 0.5
    cv = (v * cells) % 1.0 - 0.5
    iu = np.floor(u * cells).astype(np.int32)
    iv = np.floor(v * cells).astype(np.int32)
    parity = (iu + iv) % 2

    # Rotate 45 deg or 135 deg by checkerboard parity for classic diamond-plate lugs
    c45 = math.sqrt(0.5)
    rx0 = (cu + cv) * c45
    ry0 = (-cu + cv) * c45
    rx1 = (-cu + cv) * c45
    ry1 = (-cu - cv) * c45
    rx = np.where(parity == 0, rx0, rx1)
    ry = np.where(parity == 0, ry0, ry1)

    # Elongated oval lozenge tread lug
    ell = np.sqrt((rx / 0.36) ** 2 + (ry / 0.115) ** 2)
    lug = np.clip(1.0 - ell, 0.0, 1.0)
    lug = np.sqrt(np.clip(lug * 1.4, 0.0, 1.0))  # domed steel lug crown

    wear = _fbm(SIZE, (4, 16, 64), (0.4, 0.35, 0.25), seed=307)
    height = 0.30 + 0.52 * lug + 0.06 * wear

    # Bright polished tips on diamond lugs, darker recessed plate valley
    shade = 0.84 + 0.28 * lug + 0.12 * (wear - 0.5)
    base = np.zeros((SIZE, SIZE, 3), dtype=np.float32)
    base[..., 0] = 0.305 * shade
    base[..., 1] = 0.330 * shade
    base[..., 2] = 0.365 * shade

    lug_ring = np.clip(1.0 - np.abs(ell - 1.05) / 0.22, 0.0, 1.0)
    ao = np.clip(0.92 + 0.08 * lug - 0.32 * lug_ring - 0.08 * (1.0 - wear), 0.45, 1.0)
    rough = np.clip(0.47 - 0.15 * lug + 0.08 * (wear - 0.5), 0.25, 0.62)
    metal = np.clip(0.76 + 0.14 * lug, 0.65, 0.92)
    _save_pbr_set("T_SDB_GripMetalDeck", base, height, 11.0, ao, rough, metal)


def gen_asphalt_road() -> None:
    """Vanilla-matching dark weathered asphalt roadway surface."""
    macro = _fbm(SIZE, (4, 12, 32), (0.45, 0.35, 0.20), seed=401)
    gravel = _fbm(SIZE, (64, 128, 256), (0.35, 0.35, 0.30), seed=419)
    rng = np.random.default_rng(431)
    speckle = rng.random((SIZE, SIZE), dtype=np.float32)
    pebble = (speckle > 0.88).astype(np.float32) * (0.4 + 0.6 * rng.random((SIZE, SIZE), dtype=np.float32))

    height = 0.42 + 0.18 * macro + 0.26 * gravel + 0.14 * pebble
    # Dark neutral charcoal asphalt (#2C3035) with light mineral aggregate flecks
    shade = 0.82 + 0.22 * (macro - 0.5) + 0.22 * (gravel - 0.5) + 0.32 * pebble
    base = np.zeros((SIZE, SIZE, 3), dtype=np.float32)
    base[..., 0] = 0.178 * shade
    base[..., 1] = 0.190 * shade
    base[..., 2] = 0.206 * shade

    ao = np.clip(0.84 + 0.16 * gravel - 0.12 * (1.0 - macro), 0.55, 1.0)
    rough = np.clip(0.83 + 0.09 * (gravel - 0.5) - 0.06 * (macro - 0.5), 0.70, 0.94)
    metal = np.zeros((SIZE, SIZE), dtype=np.float32)
    _save_pbr_set("T_SDB_AsphaltRoad", base, height, 10.5, ao, rough, metal)


def gen_ficsit_concrete() -> None:
    """Vanilla-matching architectural poured concrete with formwork seams & tie-holes."""
    u, v = _uv_grids(SIZE)
    macro = _fbm(SIZE, (4, 12, 36, 128), (0.35, 0.30, 0.20, 0.15), seed=503)
    fine = _fbm(SIZE, (96, 256), (0.55, 0.45), seed=521)

    # 2x2 architectural concrete formwork panel seams
    pu = (u * 2.0) % 1.0
    pv = (v * 2.0) % 1.0
    seam_d = np.minimum(np.minimum(pu, 1.0 - pu), np.minimum(pv, 1.0 - pv))
    seam = np.clip(1.0 - seam_d / 0.012, 0.0, 1.0) ** 2

    # Architectural formwork tie-rod dimples
    holes = np.zeros_like(u)
    for hu in (0.18, 0.82):
        for hv in (0.18, 0.82):
            dist = np.sqrt((pu - hu) ** 2 + (pv - hv) ** 2)
            holes = np.maximum(holes, np.clip(1.0 - dist / 0.020, 0.0, 1.0))

    # Subtle micro-pitting
    pits = np.clip((0.28 - fine) * 3.0, 0.0, 1.0)

    height = 0.56 + 0.10 * macro + 0.08 * fine - 0.34 * seam - 0.28 * holes - 0.10 * pits
    shade = 0.94 + 0.14 * (macro - 0.5) + 0.06 * (fine - 0.5) - 0.24 * seam - 0.22 * holes - 0.08 * pits
    base = np.zeros((SIZE, SIZE, 3), dtype=np.float32)
    base[..., 0] = 0.608 * shade
    base[..., 1] = 0.616 * shade
    base[..., 2] = 0.622 * shade

    ao = np.clip(1.0 - 0.46 * seam - 0.42 * holes - 0.12 * pits - 0.08 * (1.0 - macro), 0.35, 1.0)
    rough = np.clip(0.79 + 0.10 * (macro - 0.5) + 0.08 * seam + 0.06 * pits, 0.66, 0.94)
    metal = np.zeros((SIZE, SIZE), dtype=np.float32)
    _save_pbr_set("T_SDB_FicsitConcrete", base, height, 8.0, ao, rough, metal)


def gen_hazard_stripes() -> None:
    """Classic FICSIT diagonal yellow-and-black industrial safety caution striping."""
    u, v = _uv_grids(SIZE)
    wear = _fbm(SIZE, (8, 32, 128), (0.4, 0.35, 0.25), seed=607)
    fine = _tileable_noise(SIZE, 256, seed=617)

    # 4 crisp diagonal yellow/black pairs per tile (seamless across U and V!)
    phase = ((u + v) * 4.0) % 1.0
    # Slight anti-aliased transition at stripe boundaries
    edge = np.minimum(np.abs(phase - 0.5), np.minimum(phase, 1.0 - phase))
    is_yellow = np.clip((0.5 - phase) * 80.0 + 0.5, 0.0, 1.0)

    # Subtle industrial scuff wear
    scuff = np.clip((wear - 0.68) * 2.5, 0.0, 0.25)
    y_col = np.array([0.895, 0.625, 0.085], dtype=np.float32)  # FICSIT safety amber-yellow
    b_col = np.array([0.115, 0.122, 0.136], dtype=np.float32)  # charcoal black
    metal_scuff = np.array([0.42, 0.44, 0.47], dtype=np.float32)

    base = is_yellow[..., None] * y_col + (1.0 - is_yellow[..., None]) * b_col
    base = base * (0.93 + 0.12 * (wear - 0.5) + 0.04 * (fine - 0.5))[..., None]
    base = base * (1.0 - scuff[..., None]) + metal_scuff * scuff[..., None]

    # Slight paint-thickness relief along stripe edges
    height = 0.50 + 0.05 * is_yellow + 0.05 * wear + 0.03 * fine
    ao = np.clip(0.95 - 0.08 * (1.0 - wear) - 0.05 * (edge < 0.015), 0.72, 1.0)
    rough = np.clip(0.48 + 0.08 * (wear - 0.5) - 0.10 * scuff, 0.32, 0.62)
    metal = np.clip(0.08 + 0.55 * scuff, 0.05, 0.65)
    _save_pbr_set("T_SDB_HazardStripes", base, height, 4.0, ao, rough, metal)


def gen_steel_wire_rope() -> None:
    """Braided galvanized steel hoist wire rope (helical diagonal steel strands)."""
    u, v = _uv_grids(SIZE)
    micro = _fbm(SIZE, (16, 64, 192), (0.35, 0.35, 0.30), seed=701)

    # 6 major helical cable strands + fine secondary wire grooves
    strand_phase = (u * 8.0 + v * 6.0) * (2.0 * math.pi)
    wire_phase = (u * 24.0 - v * 12.0) * (2.0 * math.pi)
    strand = 0.5 + 0.5 * np.cos(strand_phase)
    strand_dome = np.sqrt(np.clip(strand, 0.0, 1.0))
    fine_wire = 0.5 + 0.5 * np.cos(wire_phase)

    height = 0.15 + 0.68 * strand_dome + 0.12 * fine_wire + 0.05 * micro
    shade = 0.65 + 0.42 * strand_dome + 0.08 * (fine_wire - 0.5) + 0.08 * (micro - 0.5)
    base = np.zeros((SIZE, SIZE, 3), dtype=np.float32)
    base[..., 0] = 0.445 * shade
    base[..., 1] = 0.468 * shade
    base[..., 2] = 0.498 * shade

    ao = np.clip(0.38 + 0.62 * strand_dome, 0.32, 1.0)
    rough = np.clip(0.42 - 0.13 * strand_dome + 0.06 * (micro - 0.5), 0.24, 0.52)
    metal = np.clip(0.84 + 0.10 * strand_dome, 0.78, 0.95)
    _save_pbr_set("T_SDB_SteelWireRope", base, height, 12.0, ao, rough, metal)


def gen_macro_variation() -> None:
    """Shared linear anti-tiling MacroVariation texture for 5-sampler PBR shader graph."""
    macro = _fbm(SIZE, (4, 8, 16, 32), (0.40, 0.30, 0.20, 0.10), seed=907)
    # Softly centered around 0.5 in [0.22..0.78] for subtle non-blotchy world variation
    val = np.clip(0.5 + (macro - 0.5) * 0.85, 0.15, 0.85)
    rgb = np.stack([val, val, val], axis=-1)
    _save_rgb(OUT_DIR / "MacroVariation_Linear.png", rgb)
    print("[TEX OK] MacroVariation_Linear.png")


def main() -> int:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    gen_ficsit_steel()
    gen_dark_structural_steel()
    gen_grip_metal_deck()
    gen_asphalt_road()
    gen_ficsit_concrete()
    gen_hazard_stripes()
    gen_steel_wire_rope()
    gen_macro_variation()
    print(f"Generated all 7 FICSIT PBR texture sets + MacroVariation in {OUT_DIR}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
