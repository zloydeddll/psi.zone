# HUD brain icon (side view), drawn procedurally. Writes PsiZone/data/psi_brain_ca.png (white silhouette with
# the folds cut half-transparent: the script tints it) and psi_brain_outline_ca.png (contour + folds).
# Convert both to .paa with tools/convert_textures.bat.
import os, math
from PIL import Image, ImageDraw, ImageFilter, ImageChops

S = 1024           # drawn big, then reduced
OUT = 256
HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.join(HERE, "..", "PsiZone", "data")


def ell(d, cx, cy, rx, ry, fill):
    d.ellipse([cx - rx, cy - ry, cx + rx, cy + ry], fill=fill)


def silhouette():
    m = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(m)
    # cerebrum: a union of lobes
    ell(d, 500, 430, 330, 250, 255)   # main
    ell(d, 300, 470, 190, 200, 255)   # frontal
    ell(d, 690, 420, 200, 200, 255)   # parietal/occipital
    ell(d, 560, 560, 270, 140, 255)   # temporal
    ell(d, 420, 300, 200, 130, 255)   # top front
    ell(d, 640, 310, 180, 120, 255)   # top back
    # cerebellum
    ell(d, 720, 650, 140, 95, 255)
    # brain stem
    d.polygon([(560, 600), (640, 600), (650, 820), (590, 840), (560, 760)], fill=255)
    m = m.filter(ImageFilter.GaussianBlur(10)).point(lambda v: 255 if v > 128 else 0)
    return m


def folds():
    f = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(f)
    W = 16

    def curve(pts, w=W):
        d.line(pts, fill=255, width=w, joint="curve")
        for x, y in (pts[0], pts[-1]):
            ell(d, x, y, w / 2, w / 2, 255)

    def wave(x0, y0, x1, y1, amp, n, w=W):
        pts = []
        for i in range(41):
            t = i / 40
            x = x0 + (x1 - x0) * t
            y = y0 + (y1 - y0) * t
            nx, ny = -(y1 - y0), (x1 - x0)
            l = math.hypot(nx, ny) or 1
            o = math.sin(t * math.pi * n) * amp
            pts.append((x + nx / l * o, y + ny / l * o))
        curve(pts, w)

    # central sulcus and lateral fissure
    wave(540, 200, 470, 520, 22, 3, 20)
    wave(250, 560, 700, 520, 18, 4, 22)
    # frontal folds
    wave(200, 420, 420, 300, 20, 3)
    wave(170, 520, 400, 430, 18, 3)
    wave(330, 230, 380, 420, 14, 2)
    # parietal / occipital
    wave(600, 220, 650, 470, 18, 3)
    wave(700, 260, 840, 420, 16, 2)
    wave(660, 480, 860, 470, 14, 3)
    # temporal
    wave(340, 620, 660, 610, 14, 4)
    # cerebellum stripes
    for i in range(4):
        y = 610 + i * 26
        wave(610, y, 840, y + 10, 6, 5, 10)
    return f


def main():
    sil = silhouette()
    fl = folds()
    inner = sil.filter(ImageFilter.MinFilter(41))       # folds stop short of the edge
    fl = ImageChops.multiply(fl, inner)

    # fill: white, folds at 25 % alpha
    alpha = ImageChops.subtract(sil, fl.point(lambda v: v * 0.75))
    fill = Image.merge("RGBA", (Image.new("L", (S, S), 255),) * 3 + (alpha,))

    # outline: contour + folds
    edge = ImageChops.subtract(sil.filter(ImageFilter.MaxFilter(9)), sil.filter(ImageFilter.MinFilter(17)))
    lines = ImageChops.lighter(edge, fl.point(lambda v: v * 0.7))
    outline = Image.merge("RGBA", (Image.new("L", (S, S), 255),) * 3 + (lines,))

    # square canvas with a margin, power of two
    for img, name in ((fill, "psi_brain_ca.png"), (outline, "psi_brain_outline_ca.png")):
        bbox = sil.getbbox()
        cx = (bbox[0] + bbox[2]) / 2
        cy = (bbox[1] + bbox[3]) / 2
        half = max(bbox[2] - bbox[0], bbox[3] - bbox[1]) / 2 * 1.06
        crop = img.crop((int(cx - half), int(cy - half), int(cx + half), int(cy + half)))
        crop = crop.resize((OUT, OUT), Image.LANCZOS)
        crop.save(os.path.join(DATA, name))

    # preview: how the HUD looks at 60 %
    pv = Image.new("RGBA", (OUT * 3, OUT), (30, 32, 30, 255))
    f = Image.open(os.path.join(DATA, "psi_brain_ca.png"))
    o = Image.open(os.path.join(DATA, "psi_brain_outline_ca.png"))
    for i, (lvl, col) in enumerate(((0.25, (150, 105, 255)), (0.6, (255, 150, 50)), (0.9, (255, 40, 25)))):
        back = Image.new("RGBA", (OUT, OUT), (20, 18, 28, 0))
        back.putalpha(f.getchannel("A").point(lambda v: v * 0.55))
        tint = Image.new("RGBA", (OUT, OUT), col + (0,))
        a = f.getchannel("A")
        cut = int(OUT * (1 - lvl))
        mask = Image.new("L", (OUT, OUT), 0)
        ImageDraw.Draw(mask).rectangle([0, cut, OUT, OUT], fill=255)
        tint.putalpha(ImageChops.multiply(a, mask))
        ol = Image.new("RGBA", (OUT, OUT), (230, 220, 255, 0))
        ol.putalpha(o.getchannel("A").point(lambda v: v * 0.85))
        tile = Image.alpha_composite(Image.alpha_composite(back, tint), ol)
        pv.alpha_composite(tile, (i * OUT, 0))
    os.makedirs(os.path.join(HERE, "preview"), exist_ok=True)
    pv.convert("RGB").save(os.path.join(HERE, "preview", "hud_brain.png"))


main()
