"""Målar spelets bilder: ikoner, partiklar, vågor, vapnens ytor, mark och typsnitt -> spel/data

    python bygg_bilder.py [ikoner|spegling|partiklar|brus|ytor|vapenytor|typsnitt …]

Ytorna kommer från Poly Haven (CC0) och typsnittet är Aileron (CC0). Resten är målat här.
Skvätt och änderna målas av kod/bygge/skvatt.cpp och anderna.cpp (python bygg_modeller.py djur).
"""
import io
import sys
import zipfile
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HAR = Path(__file__).resolve().parent
DATA = HAR.parent / "spel" / "data"
KALLOR = Path.home() / ".andjakt" / "kallor"
PH = KALLOR / "ph"
VISA = Path.home() / ".andjakt" / "bygge" / "bilder"
rng = np.random.default_rng(11)


def steg(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def brus(h, b, skala, oktaver=4, fro=0):
    """Mjukt brus -1..1 som går ihop i kanterna."""
    r = np.random.default_rng(fro + 100)
    ut, amp, tot = np.zeros((h, b), np.float32), 1., 0.
    for o in range(oktaver):
        n = max(2, int(round(skala * 2 ** o)))
        m = max(2, int(round(n * h / b)))
        g = r.normal(size=(m, n)).astype(np.float32)
        g = np.pad(g, ((2, 2), (2, 2)), "wrap")
        im = Image.fromarray(g).resize((int(b * (n + 4) / n), int(h * (m + 4) / m)), Image.BICUBIC)
        ox, oy = int(round(b * 2 / n)), int(round(h * 2 / m))
        ut += amp * np.asarray(im)[oy:oy + h, ox:ox + b]
        tot += amp * amp
        amp *= .55
    return ut / np.sqrt(tot) * .6


def oskarp(a, r):
    """Mjukar upp en flyttalsbild (Gauss) med faltning led för led."""
    n = int(r * 3)
    k = np.exp(-.5 * (np.arange(-n, n + 1) / r) ** 2)
    k /= k.sum()
    for led in (0, 1):
        p = np.pad(a, [(n, n) if i == led else (0, 0) for i in range(2)], "edge")
        a = sum(np.take(p, np.arange(j, j + a.shape[led]), led) * k[j] for j in range(2 * n + 1))
    return a.astype(np.float32)


def spara(namn, a, q=92, visa=True):
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA" if a.shape[2] == 4 else "RGB")
    im.save(DATA / f"{namn}.dat", "WEBP", quality=q, method=5, exact=True)
    if visa:
        VISA.mkdir(parents=True, exist_ok=True)
        im.convert("RGB").save(VISA / f"{namn}.png")
    print(f"  {namn}: {im.width} x {im.height}, {(DATA / f'{namn}.dat').stat().st_size / 1e3:.0f} kB", flush=True)


# ---------------------------------------------------------------- partiklar

def partiklar():
    C = 256
    ut = np.zeros((C * 4, C * 4, 4), np.float32)
    y, x = np.mgrid[0:C, 0:C].astype(np.float32)
    x, y = (x + .5) / C * 2 - 1, (y + .5) / C * 2 - 1
    r, v = np.hypot(x, y), np.arctan2(y, x)

    def lagg(i, vit, alfa):
        q = np.zeros((C, C, 4), np.float32)
        q[..., :3] = (np.asarray(vit)[..., None] if np.ndim(vit) else vit) * 255
        kant = steg(1., .93, np.maximum(np.abs(x), np.abs(y)))
        q[..., 3] = np.clip(alfa, 0, 1) * kant * 255
        ut[(i // 4) * C:(i // 4 + 1) * C, (i % 4) * C:(i % 4 + 1) * C] = q

    n1, n2 = brus(C, C, 5, 4, 21), brus(C, C, 9, 4, 22)
    for k in range(2):  # fjädrar: skaft, fan och slitna kanter
        t = (y + .86) / 1.72  # 0 spetsen, 1 foten
        mx = x - .16 * np.sin(t * 2.4) * (1 if k else -1) + .06
        b = .30 * np.sqrt(np.clip(np.sin(np.pi * np.clip(t, 0, 1) ** .72), 0, 1)) * (1 - .45 * t)
        fan = steg(b, b - .05, np.abs(mx) + .025 * n2)
        spr = steg(.05, .12, np.abs(np.sin((y * 1.1 + np.abs(mx) * 1.7) * 19 + k)) + .9 * (np.abs(mx) < b * .62))
        dun = steg(.62, .85, t) * np.exp(-(np.abs(mx) / .24) ** 2) * (.4 + .6 * steg(-.1, .4, np.sin((np.abs(mx) * 2.2 - y) * 40 + n1 * 5)))
        skaft = steg(.020, .010, np.abs(mx)) * (t > .05) * (t < 1.)
        rander = .84 + .10 * np.sin((y + np.abs(mx) * 1.4) * 95)
        lagg(k, np.clip(np.where(skaft > .5, 1., rander) * (1 - .28 * steg(.25, .02, t)), 0, 1), np.maximum(np.maximum(fan * spr * (t < .8), dun * .85), skaft))
    d = np.zeros((C, C), np.float32)  # dun
    for i in range(46):
        a = i * 2.4 + rng.uniform(-.2, .2)
        L = rng.uniform(.4, .85)
        kr = rng.uniform(-.7, .7)
        rr = np.clip(r / L, 0, 1)
        dv = np.angle(np.exp(1j * (v - a - kr * rr)))
        d = np.maximum(d, np.exp(-(dv * r / .016) ** 2) * (1 - rr ** 2) * (r < L))
        d = np.maximum(d, .5 * np.exp(-(dv * r / .06) ** 2) * (1 - rr) * (.5 + .5 * np.sin(r * 90)))
    lagg(2, .97, np.maximum(d, np.exp(-(r / .13) ** 2)))
    for k in range(2):  # rök
        n = brus(C, C, 3.5, 5, 30 + k)
        kant = steg(1., .15, r + .42 * n + .10 * brus(C, C, 12, 3, 40 + k))
        lagg(3 + k, np.clip(.80 + .20 * steg(.6, -.8, y + .5 * n), 0, 1), kant ** 1.3 * (.70 + .3 * n))
    ljus = np.exp(-((x + .22) ** 2 + (y + .28) ** 2) / .03)  # droppe
    lagg(5, np.clip(.62 + .38 * steg(-.2, .9, y) + ljus, 0, 1), steg(.62, .54, r) * (.30 + .70 * steg(.25, .58, r) + ljus))
    for k in range(2):  # plask: tunna strålar uppåt med droppar
        a = np.zeros((C, C), np.float32)
        for i in range(26):
            u = rng.uniform(-1, 1)
            L = (1.65 - .9 * abs(u)) * rng.uniform(.45, 1.)
            t = np.clip((.92 - y) / L, 0, 1)
            cx = u * .20 + u * .55 * t ** 1.25 + .02 * np.sin(t * 9 + i)
            w = .050 * (1 - t) ** .6 + .010
            a = np.maximum(a, np.exp(-((x - cx) / w) ** 2) * (y < .92) * steg(1., .75, t) * (.6 + .4 * np.sin(t * 25 + i * 2) ** 2))
            for _ in range(3):
                px, py = u * .3 + u * .55 + rng.uniform(-.1, .1), .92 - L * rng.uniform(.7, 1.12)
                a = np.maximum(a, steg(1., .4, np.hypot(x - px, (y - py) * .8) / rng.uniform(.012, .034)))
        a = np.maximum(a, np.exp(-((y - .86) / .10) ** 2) * steg(.62, .2, np.abs(x) + .1 * n1) * .8)
        lagg(6 + k, np.clip(.86 + .14 * n2, 0, 1), a * .92)
    lagg(8, 1., steg(1., 0., r) ** 2)
    st = np.zeros((C, C), np.float32)  # mynningsstjärna
    for i in range(7):
        a, L, w = i * 2 * np.pi / 7 + rng.uniform(-.25, .25), rng.uniform(.6, .95), rng.uniform(.10, .19)
        dv = np.angle(np.exp(1j * (v - a)))
        st = np.maximum(st, np.exp(-(dv / (w * (1 - np.clip(r / L, 0, .98)) + .01)) ** 2) * steg(L, L * .35, r))
    lagg(9, 1., np.clip(np.maximum(st, np.exp(-(r / .27) ** 2) * 1.2), 0, 1) * (.8 + .2 * n1))
    lagg(10, 1., np.exp(-(r / .30) ** 2) + .25 * steg(1., 0., r))  # glöd
    t = (x + .9) / 1.8  # strå
    lagg(11, np.clip(.8 + .2 * np.sin(y * 200), 0, 1), steg(.055, .035, np.abs(y - .10 * np.sin(t * 3))) * (np.abs(x) < .9))
    lagg(12, .9, steg(1., .2, r + .38 * brus(C, C, 6, 4, 51)) * .7)  # damm
    s4 = np.exp(-np.abs(x) * 26) * steg(.95, 0, np.abs(y)) + np.exp(-np.abs(y) * 26) * steg(.95, 0, np.abs(x))
    lagg(13, 1., np.clip(s4 + np.exp(-(r / .13) ** 2), 0, 1))  # gnista
    lagg(14, 1., np.exp(-((r - .80) / .055) ** 2))  # ring
    lagg(15, 1., steg(.95, .88, r))  # skiva
    for i in range(16):  # sprid färgen till de genomskinliga delarna
        q = ut[(i // 4) * C:(i // 4 + 1) * C, (i % 4) * C:(i % 4 + 1) * C]
        w = q[..., 3:] / 255 + 1e-4
        f = np.stack([oskarp(q[..., j] * w[..., 0], 5) for j in range(3)], -1)
        fw = oskarp(w[..., 0], 5)[..., None]
        q[..., :3] = np.where(q[..., 3:] > 24, q[..., :3], f / fw)
    spara("partiklar", ut, 93)


# ---------------------------------------------------------------- brus, vågor och päls

def vagor(n, topp, bredd, riktning, fro):
    """Lutningen hos en vattenyta som går ihop i kanterna."""
    r = np.random.default_rng(fro)
    k = np.fft.fftfreq(n) * n
    kx, ky = np.meshgrid(k, k)
    kk = np.hypot(kx, ky) + 1e-6
    amp = np.exp(-((np.log(kk) - np.log(topp)) / bredd) ** 2) / kk ** 1.0
    amp *= .35 + .65 * np.clip((kx * np.cos(riktning) + ky * np.sin(riktning)) / kk, 0, 1) ** 2 + .1
    f = amp * np.exp(1j * r.uniform(0, 2 * np.pi, (n, n)))
    sx, sy = np.fft.ifft2(1j * kx * f).real, np.fft.ifft2(1j * ky * f).real
    s = np.sqrt((sx ** 2 + sy ** 2).mean())
    return sx / s, sy / s


def bruset():
    n = 512
    a = vagor(n, 16, .75, .5, 1)
    b = vagor(n, 26, .55, 1.2, 2)
    spara("vagor", np.stack([a[0], a[1], b[0], b[1]], -1) * 36 + 127.5, 96)
    f = [brus(n, n, 4, 6, 60), brus(n, n, 32, 4, 61), brus(n, n, 3, 4, 62), brus(n, n, 128, 2, 63)]
    spara("brus", np.stack([np.clip(v * 85 + 127.5, 0, 255) for v in f], -1), 96)


# ---------------------------------------------------------------- ytor

def oppna(id_, namn, st):
    return np.asarray(Image.open(PH / id_ / namn).convert("RGB").resize((st, st), Image.LANCZOS), np.float32)


def hitta(id_, *ord_):
    for p in sorted((PH / id_).rglob("*.*")):
        if p.suffix in (".jpg", ".png") and all(o.lower() in p.name.lower() for o in ord_):
            return p.relative_to(PH / id_)
    raise FileNotFoundError((id_, ord_))


def packad(id_, st, farg=("diff",), nor=("nor",), rough=None):
    """Färg och, i en egen bild, lutning (RG) och matthet (B)."""
    f = oppna(id_, hitta(id_, *farg), st)
    def valfri(ord_, annars):
        try:
            return oppna(id_, hitta(id_, *ord_), st)
        except FileNotFoundError:
            return np.full_like(f, annars)

    n, r = valfri(nor, 127.5), valfri(rough or ("rough",), 200.)
    return f, np.stack([n[..., 0], n[..., 1], r[..., 1 if rough and "arm" in rough else 0]], -1)


def valnot(n):
    """Oljad valnöt med ådringen i sidled. Går ihop i kanterna."""
    r = np.random.default_rng(12)

    def strackt(fx, fy):  # brus som är draget i träets riktning
        g = np.pad(r.normal(size=(fy, fx)).astype(np.float32), 2, "wrap")
        im = np.asarray(Image.fromarray(g).resize((int(n * (fx + 4) / fx), int(n * (fy + 4) / fy)), Image.BICUBIC))
        ox, oy = int(round(n * 2 / fx)), int(round(n * 2 / fy))
        return im[oy:oy + n, ox:ox + n]

    v = np.arange(n, dtype=np.float32)[:, None] / n
    fas = 7 * v + .55 * strackt(2, 3) + .22 * strackt(4, 7)
    ring = .5 + .5 * np.sin(2 * np.pi * fas)
    fin = .5 + .5 * np.sin(2 * np.pi * (34 * v + 3.2 * strackt(3, 4) + .5 * strackt(6, 16)))
    t = .50 - .34 * ring ** 5 + .10 * (fin - .5) + .13 * strackt(3, 5) + .055 * strackt(5, 90) + .035 * strackt(12, 220)
    por = np.zeros((n, n), np.float32)
    for _ in range(int(n * n / 90)):  # porerna: korta mörka streck
        x, y, l = int(r.integers(n)), int(r.integers(n)), int(r.integers(n // 60, n // 18))
        por[y, np.arange(x, x + l) % n] = r.uniform(.05, .20)
    t = np.clip(t - por, 0, 1)[..., None]
    mork, mitt, ljus = np.array([40, 24, 16.]), np.array([98, 60, 36.]), np.array([158, 108, 66.])
    return np.where(t < .5, mork + (mitt - mork) * t * 2, mitt + (ljus - mitt) * (t * 2 - 1))


def gravyr(n):
    """Slingrande blad och en flygande and, som graverat i mässing. Ger lutning."""
    from math import cos, pi, sin
    im = Image.new("L", (n * 2, n * 2), 128)
    d = ImageDraw.Draw(im)
    s = n * 2 / 512
    r = np.random.default_rng(4)
    for gx in range(-1, 3):
        for gy in range(-1, 3):
            for sp in (1, -1):
                cx, cy = (gx + .25 + .5 * (sp < 0)) * 256 * s, (gy + .5) * 256 * s
                p = [(cx + sp * (4 + t * 2.6) * s * cos(t * .33), cy + (4 + t * 2.6) * s * sin(t * .33)) for t in np.linspace(0, 36, 90)]
                d.line(p, 60, int(4 * s), "curve")
                for t in range(8, 36, 3):
                    a = t * .33 + (.9 if sp > 0 else -.9)
                    x, y = cx + sp * (4 + t * 2.6) * s * cos(t * .33), cy + (4 + t * 2.6) * s * sin(t * .33)
                    L = (9 + t * .7) * s
                    e = (x + sp * L * cos(a), y + L * sin(a))
                    m = ((x + e[0]) / 2 + L * .28 * sin(a), (y + e[1]) / 2 - L * .28 * cos(a) * sp)
                    d.polygon([(x, y), m, e], 78)
                    d.line([(x, y), e], 40, max(1, int(1.6 * s)))
    for i in range(0, n * 2, int(7 * s)):  # fint skrafferad botten
        d.line([(i, 0), (i + n * 2, n * 2)], 122, 1)
        d.line([(i - n * 2, 0), (i, n * 2)], 122, 1)
    del r, pi
    h = np.asarray(im.filter(ImageFilter.GaussianBlur(1.4 * s)).resize((n, n), Image.LANCZOS), np.float32) / 255
    gx_, gy_ = np.roll(h, -1, 1) - np.roll(h, 1, 1), np.roll(h, -1, 0) - np.roll(h, 1, 0)
    return np.stack([127.5 + gx_ * 420, 127.5 + gy_ * 420, h * 255], -1)


def gras_uppifran(n=1024, fro=11):
    """Kort gräs sett uppifrån: tiotusentals strån i lager, mörkast längst ner. Kanterna går ihop runt om."""
    r, S = np.random.default_rng(fro), n * 2
    lag = brus(64, 64, 4, 3, fro + 1)  # tuvor och glesare fläckar
    lag = (lag - lag.min()) / (np.ptp(lag) + 1e-6)
    ton_ = brus(64, 64, 3, 3, fro + 2)
    ton_ = (ton_ - ton_.min()) / (np.ptp(ton_) + 1e-6)
    im = Image.new("RGB", (S, S), (26, 27, 15))
    d = ImageDraw.Draw(im)
    N = 46000
    x, y, v = r.uniform(0, S, N), r.uniform(0, S, N), r.uniform(0, 2 * np.pi, N)
    L, B, boj = r.uniform(34, 104, N) * S / 2048, r.uniform(2.6, 6.2, N) * S / 2048, r.normal(0, .45, N)
    sort = r.random(N)
    for k in range(N):
        h = k / N
        ix, iy = int(x[k] / S * 64) % 64, int(y[k] / S * 64) % 64
        if h > .66 + .45 * lag[iy, ix]:
            continue
        lj = (.30 + .82 * h ** .8) * (.80 + .4 * sort[k]) * (.90 + .20 * lag[iy, ix])
        q = ton_[iy, ix]
        if sort[k] < .07:
            c0, c1 = (112, 92, 52), (176, 150, 92)  # torrt
        elif sort[k] < .30:
            c0, c1 = (62, 80, 34), (128, 146, 66)
        else:
            c0, c1 = (48, 72 + 8 * q, 28), (98 + 34 * q, 134, 52)
        ca, cb = tuple(int(min(255, w * lj * .72)) for w in c0), tuple(int(min(255, w * lj)) for w in c1)
        a = v[k]
        ex, ey = np.cos(a), np.sin(a)
        fx, fy = np.cos(a + boj[k]), np.sin(a + boj[k])
        b = B[k] / 2
        for ox in ((0, -S) if x[k] > S - 110 else (0, S) if x[k] < 110 else (0,)):
            for oy in ((0, -S) if y[k] > S - 110 else (0, S) if y[k] < 110 else (0,)):
                px, py = x[k] + ox, y[k] + oy
                mx, my = px + ex * L[k] * .5, py + ey * L[k] * .5
                tx, ty = mx + fx * L[k] * .5, my + fy * L[k] * .5
                d.polygon([(px - ey * b, py + ex * b), (px + ey * b, py - ex * b), (mx + ey * b, my - ex * b), (mx - ey * b, my + ex * b)], ca)
                d.polygon([(mx - ey * b, my + ex * b), (mx + ey * b, my - ex * b), (tx, ty)], cb)
    return np.asarray(im.resize((n, n), Image.LANCZOS), np.float32)


def ytor():
    f, n = packad("modular_wooden_pier", 2048, ("planks", "diff"), ("planks", "nor"), ("planks", "arm"))
    f = f * .92 + f.mean((0, 1)) * .08
    spara("golv_farg", f, 90, False)
    spara("golv_yta", n, 92, False)
    f, n = packad("weathered_planks", 1024)
    spara("plank_farg", f, 90)
    spara("plank_yta", n, 92, False)
    f, n = packad("rock_moss_set_01", 1024)
    spara("sten_farg", f, 90, False)
    spara("mark_gras", gras_uppifran(), 90, False)
    c, _ = packad("brown_mud_leaves_01", 1024)
    g = c.mean(-1, keepdims=True)
    spara("mark_lera", (c * .45 + g * .55) * np.array([.80, .72, .60]), 88, False)


def vasskamo(n, ss=3):
    """Halvautomatens mönster: vissna vasstrån och starr kors och tvärs över mörk botten. Går ihop i kanterna."""
    r = np.random.default_rng(23)
    N = n * ss
    botten = np.array([58, 48, 36.]) * (1 + .55 * brus(n, n, 5, 4, 71)[..., None])
    im = Image.fromarray(np.clip(botten, 0, 255).astype(np.uint8)).resize((N, N), Image.BICUBIC)
    d = ImageDraw.Draw(im)
    toner = np.array([(172, 148, 108), (196, 174, 130), (120, 94, 62), (92, 90, 58), (142, 118, 80), (70, 55, 38), (110, 108, 72)], float)

    def blad(x, y, v, l, b, boj, f):
        t = np.linspace(0, 1, 14)
        w = v + boj * (t - .5)
        px, py = x + np.cumsum(np.cos(w)) * l / 14, y + np.cumsum(np.sin(w)) * l / 14
        h = b * np.minimum(1, t * 6) * (1 - t ** 3)
        nx, ny = -np.sin(w), np.cos(w)
        for ox in (-N, 0, N):
            for oy in (-N, 0, N):
                if px.max() + ox < -b or px.min() + ox > N + b or py.max() + oy < -b or py.min() + oy > N + b:
                    continue

                def yta(a, e, farg):
                    pts = [(px[i] + nx[i] * h[i] * a + ox, py[i] + ny[i] * h[i] * a + oy) for i in range(14)]
                    pts += [(px[i] + nx[i] * h[i] * e + ox, py[i] + ny[i] * h[i] * e + oy) for i in range(13, -1, -1)]
                    d.polygon(pts, fill=tuple(int(np.clip(q, 0, 255)) for q in farg))

                yta(1.0, 1.9, (26, 21, 16))  # skuggan intill
                yta(-1, 1, f)
                yta(-1, -.35, f * 1.16)
                yta(.45, 1, f * .74)

    antal = 330
    for i in range(antal):
        djup = i / antal  # de sista ligger överst och är ljusast
        f = toner[r.integers(len(toner))] * (.50 + .50 * djup) * r.uniform(.88, 1.10)
        lut = r.normal(0, .30) if r.random() < .8 else r.uniform(-1.4, 1.4)
        blad(r.uniform(0, N), r.uniform(0, N), lut + (np.pi if r.random() < .5 else 0), N * r.uniform(.22, .75), N * r.uniform(.0035, .0125) * (1.25 - .4 * djup), r.normal(0, .5), f)
    a = np.asarray(im.resize((n, n), Image.LANCZOS), np.float32)
    return a * (1 + .10 * brus(n, n, 60, 2, 72)[..., None])


def vapenytor():
    """Vapnens ytor, 512 x 512 i rad: valnöt, läder, gravyr, väv, vasskamouflage."""
    ladr = oppna("brown_leather", hitta("brown_leather", "diff"), 512)
    ladr = ladr / ladr.mean((0, 1)) * 128
    y, x = np.mgrid[0:512, 0:512]
    vav = 118 + 34 * np.where(((x // 8) + (y // 8)) % 2, np.sin(x * np.pi / 8) ** 2, np.sin(y * np.pi / 8) ** 2) + 14 * brus(512, 512, 40, 3, 80)
    spara("vapenytor", np.concatenate([valnot(512), ladr, gravyr(512), np.repeat(vav[..., None], 3, -1), vasskamo(512)], 0), 94)


def typsnitt():
    z = zipfile.ZipFile(KALLOR / "typsnitt" / "aileron.zip")
    namn = z.namelist()
    for ut, sok in (("fet", "Aileron-Heavy.otf"), ("normal", "Aileron-SemiBold.otf")):
        t = next(n for n in namn if n.endswith(sok))
        d = z.read(t)
        from PIL import ImageFont
        f = ImageFont.truetype(io.BytesIO(d), 40)
        for c in "åäöÅÄÖé–…×%·":
            assert f.getmask(c).getbbox(), f"{sok} saknar {c}"
        (DATA / f"{ut}.dat").write_bytes(d)
        print(f"  {ut}: {t}, {len(d) / 1e3:.0f} kB")


# ---------------------------------------------------------------- resultattavlans figurer och speglingen

def ikoner():
    n = 1024  # ritas stort och krymps
    R, G = Image.new("L", (n * 4, n), 0), Image.new("L", (n * 4, n), 0)
    r, g = ImageDraw.Draw(R), ImageDraw.Draw(G)

    def p(k, *xy):
        return [((k + x) * n, y * n) for x, y in xy]

    kropp = Image.new("L", (n, n), 0)
    ImageDraw.Draw(kropp).ellipse([.24 * n, .47 * n, .74 * n, .71 * n], fill=255)
    R.paste(kropp.rotate(9, center=(.49 * n, .59 * n), resample=Image.BICUBIC), (0, 0))
    r.polygon(p(0, (.58, .50), (.78, .335), (.86, .40), (.70, .62)), fill=255)  # hals
    r.ellipse([.755 * n, .30 * n, .885 * n, .425 * n], fill=255)
    r.polygon(p(0, (.87, .335), (.965, .375), (.96, .395), (.865, .405)), fill=255)  # näbb
    r.polygon(p(0, (.30, .56), (.10, .55), (.07, .60), (.16, .64), (.32, .70)), fill=255)  # stjärt
    r.polygon(p(0, (.40, .55), (.29, .36), (.21, .10), (.26, .09), (.28, .15), (.32, .08), (.35, .16), (.40, .11), (.42, .20), (.47, .18), (.49, .28), (.54, .30), (.62, .56)), fill=255)
    g.line(p(0, (.40, .56), (.50, .60), (.62, .55)), 255, int(.018 * n), "curve")
    g.line(p(0, (.36, .32), (.48, .50)), 255, int(.010 * n))
    g.line(p(0, (.43, .32), (.54, .50)), 255, int(.010 * n))
    g.ellipse([.822 * n, .342 * n, .846 * n, .366 * n], fill=255)
    r.rounded_rectangle([1.34 * n, .10 * n, 1.66 * n, .70 * n], .04 * n, fill=255)  # patron
    r.rectangle([1.34 * n, .64 * n, 1.66 * n, .86 * n], fill=255)
    r.rounded_rectangle([1.30 * n, .85 * n, 1.70 * n, .91 * n], .015 * n, fill=255)
    g.rectangle([1.34 * n, .635 * n, 1.66 * n, .665 * n], fill=255)
    r.ellipse([2.06 * n, .34 * n, 2.94 * n, .70 * n], fill=255)  # lerduva
    r.ellipse([2.20 * n, .27 * n, 2.80 * n, .50 * n], fill=255)
    g.arc([2.20 * n, .27 * n, 2.80 * n, .50 * n], 0, 180, 255, int(.016 * n))
    g.arc([2.12 * n, .36 * n, 2.88 * n, .64 * n], 10, 170, 255, int(.012 * n))
    a = np.pi / 5  # stjärna
    r.polygon([((3.5 + (.44 if i % 2 == 0 else .185) * np.sin(i * a)) * n, (.53 - (.44 if i % 2 == 0 else .185) * np.cos(i * a)) * n) for i in range(10)], fill=255)
    m = (1024, 256)
    q = np.stack([np.asarray(i.resize(m, Image.LANCZOS), np.float32) for i in (R, G)] + [np.zeros((256, 1024), np.float32)], -1)
    spara("ikoner", q, 95)


def spegling():
    """Himlen och skogen i mindre format, för vattnet."""
    for m in ("gryning", "dag", "solnedgang", "host"):
        im = Image.open(DATA / f"{m}_himmel.dat").convert("RGB")
        spara(m + "_spegling", np.asarray(im.resize((2048, 534), Image.LANCZOS), np.float32), 90, False)


ALLT = {"ikoner": ikoner, "spegling": spegling, "partiklar": partiklar, "brus": bruset, "ytor": ytor, "vapenytor": vapenytor,
        "typsnitt": typsnitt}

if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    DATA.mkdir(parents=True, exist_ok=True)
    for k in sys.argv[1:] or ALLT:
        ALLT[k]()
