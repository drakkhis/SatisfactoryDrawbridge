#!/usr/bin/env python3
"""
Normalizes SatisfactoryDrawbridge square RGBA icons (512px & 256px) to vanilla
Satisfactory hotbar/build-menu parity:
  - Dominant-axis fill in [0.89..0.95] (target 0.915)
  - Vertical optical center biased slightly upward (cy ~ 0.46) to clear stack counts
  - Strictly 0 clipped non-transparent border pixels
"""

from __future__ import annotations

import sys
from pathlib import Path

import numpy as np
from PIL import Image

REPO_ROOT = Path(__file__).resolve().parent.parent
ICON_DIR = REPO_ROOT / "assets" / "exports" / "icons"
ICON_BASES = ("T_Icon_SteelDrawbridge", "T_Icon_AsphaltDrawbridge", "T_Icon_RailDrawbridge")


def normalize_pair(base: str, target_fill: float = 0.915, target_cy: float = 0.465) -> None:
    src_512 = ICON_DIR / f"{base}_512.png"
    dst_256 = ICON_DIR / f"{base}_256.png"
    im = Image.open(src_512).convert("RGBA")
    arr = np.asarray(im)
    alpha = arr[..., 3]
    ys, xs = np.where(alpha > 8)
    if len(xs) == 0:
        raise RuntimeError(f"Icon {src_512} is completely empty!")
    x0, x1 = int(xs.min()), int(xs.max()) + 1
    y0, y1 = int(ys.min()), int(ys.max()) + 1
    crop = im.crop((x0, y0, x1, y1))

    cw, ch = crop.size
    out_size = 512
    scale = (out_size * target_fill) / float(max(cw, ch))
    nw = max(1, int(round(cw * scale)))
    nh = max(1, int(round(ch * scale)))
    resized = crop.resize((nw, nh), Image.Resampling.LANCZOS)

    canvas = Image.new("RGBA", (out_size, out_size), (0, 0, 0, 0))
    px = int(round((out_size - nw) * 0.5))
    py = int(round(out_size * target_cy - nh * 0.5))
    # Clamp strictly inside [6 .. out_size - 6] so 0 border pixels ever clip
    px = max(6, min(out_size - nw - 6, px))
    py = max(6, min(out_size - nh - 6, py))
    canvas.paste(resized, (px, py), resized)

    canvas.save(src_512)
    canvas.resize((256, 256), Image.Resampling.LANCZOS).save(dst_256)


def audit_icons() -> int:
    ok = True
    for base in ICON_BASES:
        for res in (512, 256):
            p = ICON_DIR / f"{base}_{res}.png"
            im = Image.open(p).convert("RGBA")
            if im.size != (res, res):
                print(f"[FAIL] {p.name}: expected {res}x{res}, got {im.size}")
                ok = False
                continue
            arr = np.asarray(im)
            alpha = arr[..., 3]
            ys, xs = np.where(alpha > 8)
            w_fill = (xs.max() - xs.min() + 1) / float(res)
            h_fill = (ys.max() - ys.min() + 1) / float(res)
            dom = max(w_fill, h_fill)
            cy = ((ys.min() + ys.max()) * 0.5) / float(res)
            clipped = int(
                (alpha[0, :] > 8).sum()
                + (alpha[-1, :] > 8).sum()
                + (alpha[:, 0] > 8).sum()
                + (alpha[:, -1] > 8).sum()
            )
            status = "PASS" if (0.88 <= dom <= 0.96 and clipped == 0) else "FAIL"
            if status != "PASS":
                ok = False
            print(f"[{status}] {p.name}: fill={dom:.3f} (w={w_fill:.3f}, h={h_fill:.3f}), cy={cy:.3f}, clipped={clipped}")
    return 0 if ok else 1


def main() -> int:
    if "--audit-only" not in sys.argv:
        for base in ICON_BASES:
            normalize_pair(base)
    return audit_icons()


if __name__ == "__main__":
    raise SystemExit(main())
