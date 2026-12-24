"""Appens ikon: en gräsand som lyfter ur vassen mot soluppgången.

    python prov_spel.py order "bild host-ikon"    anden, ritad av spelet självt utan bakgrund
    python bygg_ikon.py <bild på anden>           ikon.png, ikon_fram.png och ikon_bak.png i verktyg/android

Allt räknas i dubbel storlek och krymps, så att kanterna blir mjuka.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

UT = Path(__file__).resolve().parent / "android"
N = 2048  # hela ytan, 108 delar. Det som säkert syns är en cirkel på 66 delar i mitten.


def bakgrund():
    y, x = np.mgrid[0:N, 0:N].astype(np.float32) / N
    steg = [(0.0, (22, 38, 74)), (.30, (74, 70, 118)), (.47, (214, 112, 92)), (.60, (252, 176, 92)), (.70, (255, 214, 140)), (1.0, (255, 226, 160))]
    bild = np.stack([np.interp(y, [s[0] for s in steg], [s[1][k] for s in steg]) for k in range(3)], -1)
    r = np.hypot(x - .5, y - .60)
    glod = np.exp(-(r / .26) ** 2)[..., None]
    bild = bild * (1 - .45 * glod) + np.array([255, 224, 150]) * .45 * glod
    sol = np.clip((.205 - r) * N / 3, 0, 1)[..., None]
    bild = bild * (1 - sol) + (np.array([255, 243, 205]) - np.clip((y - .45)[..., None] * 2.4, 0, 1) * np.array([0, 40, 80])) * sol
    im = Image.fromarray(np.clip(bild, 0, 255).astype(np.uint8), "RGB")
    # vattnet: solens stråk
    d = ImageDraw.Draw(im, "RGBA")
    r_ = np.random.default_rng(5)
    d.rectangle([0, int(.715 * N), N, N], fill=(58, 48, 74, 255))
    for i in range(150):
        yy = .722 + .20 * r_.random() ** 1.3
        b = (.02 + .10 * r_.random()) * (1 + (yy - .72) * 3)
        xx = .5 + (r_.random() - .5) * (.20 + (yy - .72) * 1.3)
        d.rounded_rectangle([(xx - b / 2) * N, yy * N, (xx + b / 2) * N, yy * N + 5 + 9 * r_.random()], 6, fill=(255, 190, 110, int(90 + 130 * r_.random())))
    # skogsbrynet långt bort
    kant = .705 - .030 * np.abs(np.sin(np.arange(0, 1, 1 / 64) * 21.0)) - .022 * r_.random(64)
    pts = [(0, .72 * N)] + [(i / 63 * N, k * N) for i, k in enumerate(kant)] + [(N, .72 * N)]
    skog = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    ImageDraw.Draw(skog).polygon(pts, fill=(104, 62, 84, 235))
    im.paste(skog.filter(ImageFilter.GaussianBlur(5)), (0, 0), skog.filter(ImageFilter.GaussianBlur(5)))
    # vassen närmast
    v = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    d = ImageDraw.Draw(v)
    for i in range(120):
        x0 = r_.random()
        lang = (.10 + .20 * abs(x0 - .5) * 2 + .07 * r_.random())
        lut = (r_.random() - .45) * .10
        f = (30 + int(16 * r_.random()), 26 + int(10 * r_.random()), 40)
        q = [((x0 + lut * t * t) * N, (1.01 - (lang + .06) * t) * N) for t in np.linspace(0, 1, 12)]
        for a, b, t in zip(q, q[1:], np.linspace(1, .25, 11)):
            d.line([a, b], fill=f, width=max(3, int(13 * t)))
        if r_.random() < .55:  # vippan
            for k in range(9):
                t = k / 8
                px, py = q[-1][0] + (lut * 1.2 - .004) * N * t * .3, q[-1][1] - .045 * N * t + 20
                s = 13 * (1 - abs(t - .35))
                d.ellipse([px - s * .8, py - s * 1.6, px + s * .8, py + s * 1.6], fill=f)
    im.paste(v, (0, 0), v)
    return im


def anden(fil, bredd):
    a = Image.open(fil).convert("RGBA")
    a = a.crop(a.getchannel("A").point(lambda q: 255 if q > 12 else 0).getbbox())
    s = bredd * N / max(a.size)
    return a.resize((int(a.width * s), int(a.height * s)), Image.LANCZOS)


def lagg(yta, a, mitt):
    # en ljus kant runt anden gör att den syns även i liten storlek
    x, y = int(mitt[0] * N - a.width / 2), int(mitt[1] * N - a.height / 2)
    hel = Image.new("L", (N, N), 0)
    hel.paste(a.getchannel("A"), (x, y))
    kant = hel.filter(ImageFilter.MaxFilter(13)).filter(ImageFilter.GaussianBlur(4))
    ljus = Image.new("RGBA", (N, N), (255, 238, 205, 0))
    ljus.putalpha(kant.point(lambda q: int(q * .85)))
    yta.alpha_composite(ljus)
    yta.alpha_composite(a, (x, y))


def main(fil):
    bak = bakgrund()
    fram = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    lagg(fram, anden(fil, .53), (.505, .485))  # hela anden ska få plats i cirkeln
    hel = bak.convert("RGBA")
    lagg(hel, anden(fil, .60), (.5, .475))
    k = int(N * 15 / 108)
    hel = hel.crop((k, k, N - k, N - k))
    mask = Image.new("L", hel.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, hel.width - 1, hel.height - 1], int(hel.width * .22), fill=255)
    hel.putalpha(mask)
    for namn, im, n in (("ikon_bak", bak, 432), ("ikon_fram", fram, 432), ("ikon", hel, 512)):
        im.resize((n, n), Image.LANCZOS).save(UT / f"{namn}.png", optimize=True)
        print(f"{namn}.png {n} x {n}")


if __name__ == "__main__":
    main(sys.argv[1])
