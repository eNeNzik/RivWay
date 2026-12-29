"""Compare two matched, uncropped Garage reels (reference first, then softened).

Run with the same GPU, resolution, quality and frame count. Use
-RivWayFocusReference on the first run. No on-screen debug text.
"""
from pathlib import Path
import sys
import numpy as np
from PIL import Image


def read(path):
    with Image.open(path) as pic:
        return np.asarray(pic.convert("RGB"), dtype=np.float32)


def crop(image, rect):
    h, w, _ = image.shape
    x, y, right, bottom = rect
    return image[round(h*y):round(h*bottom), round(w*x):round(w*right)]


def detail(patch):
    # Second differences respond to fine edges without counting illumination
    # gradients. Use both axes for the sill and the vertical mullions.
    y = patch @ np.array([.2126, .7152, .0722], np.float32)
    return np.hypot(np.diff(y, 2, axis=0)[:, 1:-1],
                    np.diff(y, 2, axis=1)[1:-1, :]).mean()


def check(raw, active):
    cases = {
        "Studio": ((.123,.015,.301,.193), (.317,.502,.581,.756)),
        "Trooper": ((.329,.059,.623,.196), (.385,.431,.652,.655)),
        "Deployment": ((.337,.311,.628,.413), (.374,.574,.582,.741)),
    }
    for shot,(glass,car) in cases.items():
        a, b = [read(folder/(shot+".png")) for folder in (raw,active)]
        assert a.shape == b.shape and a.shape[0]>=720 and abs(a.shape[1]/a.shape[0]-16/9)<.005
        for name,rect in (("glass", glass), ("vehicle", car)):
            sa, sb = crop(a,rect), crop(b,rect)
            da, db = detail(sa), detail(sb)
            ratio = db/max(da,1e-6)
            mae = np.abs(sb-sa).mean()
            print(f"{shot:12} {name:8} detail {da:5.3f} -> {db:5.3f} "
                  f"({ratio:4.1%}), mean delta {mae:.3f}/255")
            if not np.isfinite(ratio) or da < .06:
                raise AssertionError(f"{shot} {name}: no readable reference detail")
            if name=="glass" and (ratio>.91 or ratio<.09):
                raise AssertionError(f"{shot}: no gentle reduction of background detail")
            if name=="vehicle" and (abs(ratio-1.) > .067 or mae>2.):
                raise AssertionError(f"{shot}: foreground moved or went out of focus")
        if shot!="Studio":
            window = crop(b,glass).mean(axis=(0,1))
            red,green,blue = window
            if not (red < green < blue and 7. < blue-red and blue<108 and b.mean()<44):
                raise AssertionError(f"{shot}: expected a dark cabin with cool windows, got {window}")
            # No luminous screens or backlit lettering on the far wall.
            if np.percentile(crop(b,glass),99.5)>139:
                raise AssertionError(f"{shot}: lights on in mobile unit")
    print("RIVWAY GARAGE IMAGE PASS")


if __name__ == "__main__":
    if len(sys.argv)!=3:
        sys.exit("Usage: python Tests/CheckGarage.py REFERENCE_VIEWS SOFTENED_VIEWS")
    check(*map(Path,sys.argv[1:]))
