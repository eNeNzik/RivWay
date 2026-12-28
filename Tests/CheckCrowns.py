"""Measure projected foliage in the offscreen Crowns and Passing galleries.

Run on the PNGs produced by -RivWayGallery=Crowns+Passing, passing the same
hold count for the moving camera. Each species is its own reference. Compare
projected area in square metres, so moving away should not cause a large dip
when the raster LOD, Nanite cluster or texture mip changes.
"""
import argparse
import math
from pathlib import Path

import numpy as np
from PIL import Image

SPECIES = (
    ("Fir", 19), ("Spruce", 22), ("Cedar", 16), ("Larch", 17),
    ("Pine", 18), ("Redwood", 29), ("Juniper", 7.6), ("Cypress", 13),
    ("Oak", 13), ("Birch", 14), ("Maple", 12), ("Aspen", 16),
    ("Beech", 15), ("Willow", 12), ("Alder", 9.2), ("Palm", 10),
)
RANGES = (68, 85, 110, 150, 198, 255, 343, 480, 720)


def silhouette(im, row, col, distance):
    """Compare the crown to sky samples from the same scanlines on both sides."""
    h, w = im.shape[:2]
    focal = .5 * w / math.tan(math.radians(35.5))
    scale = focal / math.hypot(distance, 3.02)
    centre = w / 2 + (col - 1.5) * 22 * scale
    height = SPECIES[row * 4 + col][1]
    focus = 14.8 if row == 1 else 10.6
    # Omit the roots and trunk foot. Low hanging branches still count.
    top = int(h / 2 - (height * 1.17 - focus) * scale)
    base = math.ceil(h / 2 - (.22 * height - focus) * scale)
    a, b = round(centre - 10.8 * scale), round(centre + 10.8 * scale)
    assert 0 <= top < base <= h and 0 <= a < b <= w
    crop = im[top:base, a:b].astype(np.float32)
    margin = max(1, int(1.56 * scale))
    left = np.median(crop[:, :margin], axis=1, keepdims=True)
    right = np.median(crop[:, -margin:], axis=1, keepdims=True)
    sky = left + (right - left) * np.linspace(0, 1, b - a)[None, :, None]
    delta = np.abs(crop - sky).max(axis=2)
    # A narrow ramp retains partial coverage from temporal anti-aliasing
    # while excluding minor sky gradients and 8-bit quantization.
    coverage = np.clip((delta - 9) / 31, 0, 1)
    return coverage.sum() / scale**2


def survey(folder, level, hold, moving):
    area = np.zeros((len(SPECIES), len(RANGES)))
    reel = "Passing" if moving else "Crowns"
    for index in range(len(RANGES) * len(SPECIES) // 4):
        row, step = divmod(index, len(RANGES))
        distance = RANGES[step]
        if moving and step + 1 < len(RANGES):
            distance += (RANGES[step + 1] - distance) * (hold - 6) / hold
        with Image.open(folder / f"{reel}{level}_{index:02}.png") as shot:
            img = np.asarray(shot.convert("RGB"))
            for col in range(4):
                area[row * 4 + col, step] = silhouette(img, row, col, distance)
    return area


def leaf_detail(folder, level):
    """Compare across and along the wind at the two nearest hardwood stations.

    A voxel writing velocity for a vertex that never moved can still fill the
    entire silhouette. Its trails remove much more high frequency contrast
    along the wind than perpendicular to it. Derivatives are relative, so
    they also work on the dimmer, backlit crowns.
    """
    ratios = []
    for row in (2, 3):
        key = row * len(RANGES)
        with Image.open(folder / f"Crowns{level}_{key:02}.png") as frame:
            luminance = np.asarray(frame.convert("L"), dtype=np.float32)
        h, w = luminance.shape
        scale = w / (2 * math.tan(math.radians(35.5)) * math.hypot(RANGES[0], 3.02))
        for column in range(4 if row == 2 else 3):  # Palm fronds grow horizontally.
            x = w / 2 + (column - 1.5) * 22 * scale
            leaves = luminance[round(.46*h):round(.59*h), round(x-4*scale):round(x+4*scale)]
            dx = np.abs(np.diff(leaves, axis=1)).mean()
            dy = np.abs(np.diff(leaves, axis=0)).mean()
            assert min(dx, dy) > .3, f"Empty crown {SPECIES[4*row+column][0]}"
            ratios.append(dx / dy)
    return np.asarray(ratios)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("level", type=int, choices=range(4))
    parser.add_argument("--hold", type=int, default=32)
    parser.add_argument("--detail", action="store_true")
    parser.add_argument("--wind-control", type=Path,
                        help="same Crowns gallery at 68 m with -RivWayNoWind")
    args = parser.parse_args()
    assert 18 <= args.hold <= 120
    still = survey(args.folder, args.level, args.hold, False)
    moving = survey(args.folder, args.level, args.hold, True)
    reference = still[:, :2].mean(axis=1)
    assert (reference > 1).all(), "empty near view"
    failed = []
    for name, areas in [("still", still), ("moving", moving)]:
        ratio = areas / reference[:, None]
        print(f"{name} {args.level}  worst coverage {ratio.min():.1%}, median {np.median(ratio):.1%}")
        for i, (tree, _) in enumerate(SPECIES):
            if args.detail or ratio[i].min() < .70:
                print(f"{tree:9} {reference[i]:5.1f} m2", *(f"{x:4.0%}" for x in ratio[i]))
            if ratio[i].min() < .65:
                failed.append(f"{name} {tree} at {RANGES[ratio[i].argmin()]} m")
        if not .90 <= np.median(ratio) <= 1.12:
            failed.append(f"{name} median {np.median(ratio):.1%}")
    if failed:
        raise SystemExit("Lost crown coverage in " + ", ".join(failed))
    if args.wind_control:
        ratio = leaf_detail(args.folder, args.level) / leaf_detail(args.wind_control, args.level)
        print(f"Leaf detail vs calm air  median {np.median(ratio):.1%}  worst {ratio.min():.1%}")
        if np.median(ratio) < .86 or ratio.min() < .70:
            raise SystemExit("Check motion trails on Nanite crowns")
    print(f"Crown coverage PASS {still.size + moving.size} projections")


if __name__ == "__main__":
    main()
