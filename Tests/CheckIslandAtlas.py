"""Check the orientation, coverage and colour of the terrain layer.
The map is projected to 1536 x 1024 plan units, stored in a square UI texture.
"""
import argparse
from pathlib import Path

import numpy as np
from PIL import Image


def transitions(image):
    # Align many scanlines on the curved climate boundaries in Terrain.h.
    # Reject a single colour step, while tolerating fields and individual trees.
    plan = np.asarray(image.resize((1536, 1024), Image.Resampling.BOX))
    cuts = (
        ("canyon to dunes", 133, 330, lambda y: 970 + 30*np.sin(y/35), False, (0, 1, 0)),
        ("wood to farms", 522, 758, lambda y: 981 + 32*np.cos(y/38), False, (1, 0, 0)),
        ("dunes to farms", 1088, 1359, lambda x: 416 - 31*np.cos(x/94), True, (1, 0, -1)),
        ("canyon to wood", 576, 812, lambda x: 416 - 31*np.cos(x/94), True, (1, -1, 0)),
    )
    for name, start, end, seam, vertical, component in cuts:
        lines = np.arange(start, end)[:, None]
        cross = np.rint(seam(lines) + np.arange(-60, 61)).astype(int)
        pixels = plan[cross, lines] if vertical else plan[lines, cross]
        colour = np.median(pixels, axis=0) @ component
        first, last = colour[:22].mean(), colour[-22:].mean()
        assert abs(last - first) > 15, (name, first, last)
        fraction = (colour - first) / (last - first)
        centre = fraction[20:-20]
        steps = np.count_nonzero((centre > .2) & (centre < .8))
        jump = np.max(np.abs(fraction[24:-16] - fraction[16:-24]))
        assert steps >= 12 and jump < .72, (name, steps, jump)
        print(f"{name}: {steps} intermediate samples, largest 8-unit change {jump:.2f}")


def navigation(image, folder):
    # Both overview shots focus on the middle of the navigation chart.
    # The racer first zooms in at step 22, then zooms out at step 23.
    # The officer zooms straight to the lower limit.
    for shot, zoom in (("MapWide", 1.24 * 1.63 * .24), ("PoliceMap", .48)):
        with Image.open(folder / (shot + ".png")) as frame:
            assert frame.size == (1920, 1080)
            actual = np.asarray(frame.convert("RGB"), dtype=np.float32)
        scale = zoom * 1.5
        size = (round(1536 * scale), round(1024 * scale))
        reference = np.asarray(image.resize(size, Image.Resampling.LANCZOS), dtype=np.float32)
        left, top = round(620 * 1.5 - 768 * scale), round(354 * 1.5 - 512 * scale)
        # Sample land, excluding the top bar and filter ribbon.
        y, x = np.nonzero((reference.min(axis=2) > 18) & (reference.max(axis=2) > 40))
        inside = (y + top > 125) & (y + top < 900)
        x, y = x[inside][::19], y[inside][::19]
        assert x.size > 25000, (shot, x.size)
        source = reference[y, x]

        def residual(dx, dy):
            # Cancel the constant interface tint and cap outliers at icons.
            delta = source - actual[y + top + dy, x + left + dx]
            delta -= np.median(delta, axis=0)
            return np.abs(delta).clip(max=26).mean()

        samples = [(residual(i, j), i, j) for i in range(-4, 5) for j in range(-4, 5)]
        error, dx, dy = min(samples)
        assert max(abs(dx), abs(dy)) <= 1 and error < 12, (shot, error, dx, dy)
        print(f"{shot}: {x.size} land samples, terrain offset {(dx, dy)} px")


def rendered(image, folder):
    # Project to the reference UI in Showcase. Check both the aerial view and
    # the zoomed four-biome junction independently of the navigation overlay.
    for shot, x, y, zoom in (("Aerial", 768, 468, .69), ("BiomeJunction", 980, 411, .69*3.5)):
        with Image.open(folder / (shot + ".png")) as frame:
            assert frame.size == (1920, 1080)
            width, height = 480, 270
            scale = zoom * width / 1280
            u = x + (np.arange(width) + .5 - width*.5) / scale
            v = y + (np.arange(height) + .5 - height*.5) / scale
            inside = (u > 8) & (u < 1528)
            rows = (v > 8) & (v < 933)
            actual = np.asarray(frame.convert("RGB").resize((width, height), Image.Resampling.BOX))
            # Downsample first to suppress the expected differences between
            # a source RGB file and bilinear filtering of the in-game mips.
            reference = image.resize((round(1536*scale), round(1024*scale)), Image.Resampling.BOX)
            col = np.floor(u[inside] / 1536 * reference.width).astype(int)
            row = np.floor(v[rows] / 1024 * reference.height).astype(int)
            ref = np.asarray(reference)[row[:, None], col].astype(float)
            dest = actual[rows][:, inside].astype(float)
            delta = np.abs(dest-ref).mean()
            corr = np.corrcoef(ref.ravel(), dest.ravel())[0, 1]
            assert delta < 14 and corr > .94, (shot, delta, corr)
            print(f"{shot}: error {delta:.2f}/255, correlation {corr:.3f}")


def inspect(path, views=None):
    with Image.open(path) as image:
        assert image.size == (4096, 4096) and image.mode == "RGB", (image.size, image.mode)

        def region(x0, y0, x1, y1):
            box = (round(x0 / .375), y0 * 4, round(x1 / .375), y1 * 4)
            data = np.asarray(image.crop(box))
            return np.median(data, axis=(0, 1)), np.percentile(data.mean(axis=2), (3, 97))

        # These six large footprints catch a mirrored or stretched projection,
        # missing tiles, a stale monochrome relief, or water painted over land.
        lake, water = region(375, 118, 468, 166)
        _, mountain = region(129, 145, 329, 392)
        canyon, _ = region(565, 164, 851, 334)
        dunes, _ = region(1123, 141, 1388, 302)
        forest, _ = region(375, 529, 709, 696)
        fields, _ = region(1137, 532, 1361, 693)
        assert lake[2] > lake[0] + 14 and water[0] > 14, (lake, water)
        assert mountain[1] > 166 and mountain[1]-mountain[0] > 76, mountain
        assert canyon[0] > canyon[1] + 28 and canyon[1] > canyon[2], canyon
        assert dunes[1] > canyon[1] + 22 and dunes[0] > dunes[2] + 45, dunes
        assert forest[1] > max(forest[0], forest[2]) + 7, forest
        assert fields[1] > fields[2] + 25 and fields[0] > forest[0] + 30, fields
        transitions(image)
        if views:
            rendered(image, views)
            navigation(image, views)
        # A dark ocean fades seamlessly into the opaque canvas behind the map.
        for x in (0, image.width - 1):
            for y in (0, image.height - 1):
                assert max(image.getpixel((x, y))) < 20
    print("Island atlas PASS | 4096 x 4096 | lake, snow, canyon, desert, forest and fields")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("texture", type=Path, nargs="?", default=Path("Saved/T_IslandAtlas.tga"))
    parser.add_argument("--views", type=Path, help="Directory of 1080p -RivWayShowcase captures")
    args = parser.parse_args()
    inspect(args.texture, args.views)
