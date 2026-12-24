"""Bakar landskapet: ritar av träd, buskar och vass, planterar skogen och ljussätter allt med himlens riktiga sol.

    python bygg_landskap.py vaxter [namn …]     modeller -> bilder (tar några minuter)
    python bygg_landskap.py miljo [namn …]      himmel + skog + atlas för varje miljö -> spel/data

Källor: Poly Haven (CC0), se hamta_ph.py. Björken, vassen och det höga gräset odlas här nedanför.
"""
import json
import struct
import subprocess
import sys
import zlib
from pathlib import Path

import numpy as np
from PIL import Image

HAR = Path(__file__).resolve().parent
sys.path.insert(0, str(HAR))
import bygg_kod as bk  # noqa: E402
from varsam import kor  # noqa: E402

REPO = HAR.parent
PH = Path.home() / ".andjakt" / "kallor" / "ph"
UT = bk.BYGGE / "landskap"
RAA = UT / "raa"
SPR = UT / "bilder"
rng = np.random.default_rng(7)


def bygg_exe(namn="landskap", extra=()):
    """Kompilerar ett av programmen i kod/bygge. Länkas utan flaggor, så att kompilatorns färdiga standardbibliotek duger."""
    UT.mkdir(parents=True, exist_ok=True)
    m = bk.MAL["windows"]
    exe, objekt = UT / f"{namn}.exe", []
    for kalla in [REPO / "kod" / "bygge" / f"{namn}.cpp", *(REPO / "kod" / "src" / e for e in extra)]:
        obj = UT / f"{kalla.stem}.o"
        objekt.append(obj)
        if not obj.exists() or obj.stat().st_mtime < max(p.stat().st_mtime for p in bk.beroenden(kalla)):
            kod, text = kor([*m["cxx"], *bk.GEMENSAMT, *m["flaggor"], "-O3", "-ffast-math", "-c", kalla, "-o", obj], fram=True)
            if text:
                print(text[:3000])
            if kod:
                sys.exit(1)
    if not exe.exists() or exe.stat().st_mtime < max(o.stat().st_mtime for o in objekt):
        kod, text = kor([*m["cxx"], *objekt, "-o", exe], fram=True)
        if kod:
            sys.exit(text[:3000])
    return exe


# ---------------------------------------------------------------- modeller från Poly Haven

def raabild(farg, alfa, namn, tint=None):
    """Färg och genomskinlighet i samma råa fil, som C++-delen läser."""
    mal = RAA / f"{namn}.rgba"
    im = Image.open(farg).convert("RGB")
    if not mal.exists():
        a = np.asarray(im)
        if alfa:
            al = Image.open(alfa)
            al = np.asarray(al)
            al = al if al.ndim == 2 else al[..., 0]
            al = (al.astype(np.float32) / (65535 if al.dtype == np.uint16 or al.max() > 255 else 255) * 255).astype(np.uint8)
            if al.shape != a.shape[:2]:
                al = np.asarray(Image.fromarray(al).resize(im.size))
        else:
            al = np.full(a.shape[:2], 255, np.uint8)
        np.dstack([a, al]).tofile(mal)
    return mal, im.size


def las_gltf(id_, nat=None, puff=.45, tint=(1, 1, 1)):
    """Rader till receptet: en per del av modellen. nat = vilka nät som ska med."""
    g = json.loads((PH / id_ / f"{id_}.gltf").read_text(encoding="utf-8"))
    bin_ = PH / id_ / g["buffers"][0]["uri"]
    alfor = list((PH / id_ / "textures").glob("*alpha*"))
    ut = []

    def acc(i):
        a = g["accessors"][i]
        v = g["bufferViews"][a["bufferView"]]
        return v.get("byteOffset", 0) + a.get("byteOffset", 0), v.get("byteStride", 0), a["count"], a["componentType"]

    for i, m in enumerate(g["meshes"]):
        if nat is not None and i not in nat:
            continue
        for p in m["primitives"]:
            mat = g["materials"][p["material"]]
            t = mat["pbrMetallicRoughness"]["baseColorTexture"]
            tr = t.get("extensions", {}).get("KHR_texture_transform", {})
            uri = g["images"][g["textures"][t["index"]]["source"]]["uri"] if t["index"] < len(g["textures"]) else g["images"][1]["uri"]
            genom = mat.get("alphaMode", "OPAQUE") != "OPAQUE"
            raa, st = raabild(PH / id_ / uri, alfor[0] if genom and alfor else None, Path(uri).stem + ("_a" if genom else ""))
            po, no, uo = acc(p["attributes"]["POSITION"]), acc(p["attributes"]["NORMAL"]), acc(p["attributes"]["TEXCOORD_0"]) if "TEXCOORD_0" in p["attributes"] else acc(p["attributes"]["NORMAL"])
            ix = acc(p["indices"])
            o, s = tr.get("offset", [0, 0]), tr.get("scale", [1, 1])
            ut.append((i, f"{bin_.as_posix()} {po[0]} {po[1] or 12} {no[0]} {no[1] or 12} {uo[0]} {uo[1] or 8} {po[2]} {ix[0]} {ix[3]} {ix[2]} {raa.as_posix()} {st[0]} {st[1]} "
                          f"{o[0]:.5f} {o[1]:.5f} {s[0]:.5f} {s[1]:.5f} {tint[0]} {tint[1]} {tint[2]} {puff if genom else 0}"))
    return ut


# ---------------------------------------------------------------- egna växter

class Nat:
    def __init__(self):
        self.p, self.n, self.u, self.i, self.k = [], [], [], [], 0

    def lagg(self, p, n, u, i):
        self.p.append(np.asarray(p, np.float32).reshape(-1, 3))
        self.n.append(np.asarray(n, np.float32).reshape(-1, 3))
        self.u.append(np.asarray(u, np.float32).reshape(-1, 2))
        self.i.append(np.asarray(i, np.uint32).reshape(-1) + self.k)
        self.k += len(self.p[-1])

    def ror(self, pts, rad, sidor, rad_v, u0=0., u1=1.):
        """Ett böjt rör genom punkterna."""
        pts = np.asarray(pts, float)
        rad = np.broadcast_to(rad, len(pts))
        d = np.gradient(pts, axis=0)
        d /= np.linalg.norm(d, axis=1, keepdims=True) + 1e-9
        ref = np.array([0, 0, 1.]) if abs(d[0][2]) < .9 else np.array([1., 0, 0])
        a = np.cross(d, ref)
        a /= np.linalg.norm(a, axis=1, keepdims=True) + 1e-9
        b = np.cross(d, a)
        v = np.linspace(0, 2 * np.pi, sidor + 1)
        n = a[:, None] * np.cos(v)[None, :, None] + b[:, None] * np.sin(v)[None, :, None]
        p = pts[:, None] + n * rad[:, None, None]
        uu = np.linspace(u0, u1, len(pts))[:, None].repeat(sidor + 1, 1)
        vv = np.broadcast_to(np.linspace(0, 1, sidor + 1) if rad_v is None else rad_v, uu.shape)
        r = np.arange(len(pts) - 1)[:, None] * (sidor + 1) + np.arange(sidor)[None]
        t = np.stack([r, r + 1, r + sidor + 1, r + 1, r + sidor + 2, r + sidor + 1], -1)
        self.lagg(p, n, np.stack([uu, vv], -1), t)

    def band(self, bas, rikt, sida, langd, bredd, hang, rad_v, seg=7, spets=1.0, vagg=0.):
        """Många blad på en gång: bas (n,3), startriktning, sidled, längd, bredd och hur mycket de hänger."""
        n = len(bas)
        t = np.linspace(0, 1, seg + 1)[None, :, None]
        L = np.asarray(langd).reshape(-1, 1, 1)
        H = np.asarray(hang).reshape(-1, 1, 1)
        c = bas[:, None] + rikt[:, None] * L * t * (1 - .15 * H * t) + np.array([0, -1., 0]) * L * H * t ** 2 * .75
        d = np.gradient(c, axis=1)
        d /= np.linalg.norm(d, axis=2, keepdims=True) + 1e-9
        s = sida[:, None] + vagg * np.sin(t * 5 + np.arange(n)[:, None, None]) * np.array([0, 1., 0])
        s = s / (np.linalg.norm(s, axis=2, keepdims=True) + 1e-9)
        w = np.asarray(bredd).reshape(-1, 1, 1) * np.minimum(1, t * 7 + .35) * (1 - t ** 2.2 * spets) * .5
        nr = np.cross(s, d)
        nr /= np.linalg.norm(nr, axis=2, keepdims=True) + 1e-9
        p = np.stack([c - s * w, c + s * w], 2)
        nn = np.stack([nr - s * .35, nr + s * .35], 2)
        uu = np.broadcast_to(t[..., None, :], (n, seg + 1, 2, 1))
        vv = np.broadcast_to(np.asarray(rad_v).reshape(-1, 1, 1, 1), uu.shape)
        r = (np.arange(n)[:, None] * (seg + 1) + np.arange(seg)[None]) * 2
        self.lagg(p, nn, np.concatenate([uu, vv], -1), np.stack([r, r + 1, r + 2, r + 1, r + 3, r + 2], -1))

    def spara(self, namn):
        p, n, u, i = (np.concatenate(x) for x in (self.p, self.n, self.u, self.i))
        f = RAA / f"{namn}.bin"
        f.write_bytes(p.tobytes() + n.tobytes() + u.tobytes() + i.tobytes())
        k = len(p)
        return f"{f.as_posix()} 0 12 {k * 12} 12 {k * 24} 8 {k} {k * 32} 5125 {len(i)}"


def palett(namn, rader):
    """Liten bild där varje rad är en färgskala från fäste till spets."""
    h = 8
    a = np.zeros((len(rader) * h, 64, 4), np.uint8)
    for k, r in enumerate(rader):
        r = np.array(r, float)
        for c in range(3):
            a[k * h:(k + 1) * h, :, c] = np.interp(np.linspace(0, 1, 64), np.linspace(0, 1, len(r)), r[:, c])
    a[..., 3] = 255
    (RAA / f"{namn}.rgba").write_bytes(a.tobytes())
    return f"{(RAA / f'{namn}.rgba').as_posix()} 64 {len(rader) * h} 0 0 0.98 1 1 1 1"


def enhet(v):
    return v / (np.linalg.norm(v, axis=-1, keepdims=True) + 1e-9)


def bjork(namn, hojd, stammar, gul):
    stam, lov = Nat(), Nat()
    for s in range(stammar):
        H = hojd * (1 - .16 * s) * rng.uniform(.95, 1.05)
        lut = rng.uniform(-.09, .09, 2) + (np.array([.10, .03]) * (s * 2 - 1) if stammar > 1 else 0)
        t = np.linspace(0, 1, 26)
        slang = .012 * H
        x = lut[0] * H * t ** 1.3 + slang * np.sin(t * 5 + s) * t + (s * .35)
        z = lut[1] * H * t ** 1.3 + slang * np.cos(t * 4 + 2 * s) * t
        ax = np.stack([x, t * H, z], 1)
        r0 = .0105 * H
        stam.ror(ax, r0 * (1 - t) ** .8 + .006 + .35 * r0 * np.exp(-t * 40), 10, None, 0, H / 2.2)
        n = int(52 * H / 14)
        for k in range(n):
            u = .20 + .78 * (k + rng.uniform(0, 1)) / n
            b = np.array([np.interp(u, t, ax[:, j]) for j in range(3)])
            v = k * 2.4 + rng.uniform(-.5, .5)
            L = H * .23 * (np.sin(np.pi * min(1, (u - .08) * 1.02)) ** .8 + .12) * rng.uniform(.7, 1.15)
            up = rng.uniform(.75, 1.25) + .4 * u
            d = enhet(np.array([np.cos(v), up, np.sin(v)]))
            q = np.linspace(0, 1, 9)[:, None]
            gren = b + d * L * q + np.array([0, -1., 0]) * L * .62 * q ** 2.4
            stam.ror(gren, np.linspace(.011, .003, 9) * H / 14 * (1.2 - .5 * u), 4, .98, 0, .1)
            m = int(6 + 15 * L / 3)  # hängande kvistar med löv
            for _ in range(m):
                w = rng.uniform(.22, 1)
                g = np.array([np.interp(w, q[:, 0], gren[:, j]) for j in range(3)])
                l = rng.uniform(.35, 1.15) * (H / 14) * (.6 + .6 * w)
                r = enhet(np.array([rng.normal() * .5 + d[0] * .5, -1.05, rng.normal() * .5 + d[2] * .5]))
                kv = g + r * l * np.linspace(0, 1, 5)[:, None] + np.array([d[0], .25, d[2]]) * .18 * l * np.sin(np.linspace(0, np.pi, 5))[:, None]
                stam.ror(kv, .0022, 3, .98, .1, .2)
                c = int(l * 30)
                w2 = rng.uniform(0, 1, c)
                p = np.stack([np.interp(w2, np.linspace(0, 1, 5), kv[:, j]) for j in range(3)], 1) + rng.normal(0, .035, (c, 3))
                rr = enhet(rng.normal(0, .8, (c, 3)) + np.array([0, -.9, 0]))
                sd = enhet(np.cross(rr, rng.normal(0, 1, (c, 3))))
                lov.band(p, rr, sd, rng.uniform(.055, .085, c), rng.uniform(.042, .062, c), np.full(c, .2), (rng.integers(0, 6, c) + .5) / 6, 2, .95)
    gr = [[(52, 84, 22), (86, 122, 34)], [(60, 96, 26), (98, 136, 40)], [(44, 74, 20), (74, 108, 30)], [(70, 104, 30), (112, 146, 48)], [(56, 88, 26), (84, 116, 36)], [(48, 80, 24), (90, 128, 38)]]
    gu = [[(190, 134, 20), (222, 168, 34)], [(206, 150, 24), (232, 184, 48)], [(170, 104, 18), (208, 140, 28)], [(214, 160, 30), (236, 196, 62)], [(150, 128, 32), (196, 160, 44)], [(196, 118, 20), (224, 150, 30)]]
    # Näver: vit med mörka tvärstreck, svart och skrovlig nederst
    h, b = 512, 256
    y = np.linspace(0, 1, b)[None, :]
    rn = rng.uniform(0, 1, (h // 8, b // 2)).repeat(8, 0).repeat(2, 1)
    f = np.ones((h, b, 3)) * np.array([214, 206, 194.]) * (.9 + .16 * rn[..., None])
    for _ in range(420):
        x0, y0, l, hh = rng.integers(0, b), rng.integers(0, h), rng.integers(1, 4), rng.integers(10, 90)
        f[np.arange(y0, y0 + hh) % h, x0:x0 + l] *= rng.uniform(.25, .7)
    for _ in range(26):
        x0, y0 = rng.integers(0, b), rng.integers(0, h)
        yy, xx = np.mgrid[0:h, 0:b]
        dd = ((yy - y0) / rng.uniform(20, 60)) ** 2 + ((xx - x0) / rng.uniform(4, 12)) ** 2
        f *= 1 - .8 * np.exp(-dd)[..., None]
    f[:, :14] = f[:, :14] * .25 + 12  # rad 0..14 = fästet: mörk skorpbark
    f[-24:] = (62, 46, 40)  # kvistar
    im = np.dstack([np.clip(f, 0, 255), np.full((h, b), 255)]).astype(np.uint8)
    (RAA / f"{namn}_bark.rgba").write_bytes(im.tobytes())
    del y
    return [stam.spara(namn + "_stam") + f" {(RAA / f'{namn}_bark.rgba').as_posix()} {b} {h} 0.06 0 1 0.95 1 1 1 0",
            lov.spara(namn + "_lov") + " " + palett(namn + "_pal", gu if gul else gr) + " 0.5"]


def vass(namn, antal, bredd, hojd, vippor, host, djup=.22):
    k = Nat()
    x0 = rng.uniform(-.5, .5, antal) * bredd
    z0 = rng.uniform(-djup, djup, antal)
    # stråna: gröna, torra från i fjol, vippor
    gr = [[(120, 116, 62), (118, 128, 54), (132, 134, 66)], [(172, 150, 104), (186, 164, 116), (190, 168, 122)], [(66, 92, 30), (92, 122, 40), (128, 140, 62)],
          [(78, 104, 36), (108, 136, 48), (150, 150, 78)], [(168, 144, 92), (190, 166, 112), (200, 178, 128)], [(112, 80, 66), (140, 106, 86), (160, 128, 104)], [(150, 124, 96), (176, 150, 118), (196, 172, 140)]]
    ho = [[(168, 134, 74), (186, 152, 84), (196, 162, 96)], [(182, 154, 104), (198, 170, 118), (204, 178, 128)], [(150, 126, 50), (186, 150, 62), (206, 166, 82)],
          [(176, 136, 58), (204, 160, 74), (214, 174, 96)], [(188, 156, 98), (206, 176, 120), (214, 186, 134)], [(134, 104, 82), (160, 130, 104), (186, 156, 128)], [(170, 144, 112), (196, 172, 138), (212, 190, 160)]]
    for i in range(antal):
        H = hojd * rng.uniform(.70, 1.06)
        torr = rng.uniform() < (.22 if not host else .5)
        b = rng.uniform(.02, .20) * H
        t = np.linspace(0, 1, 10)
        ax = np.stack([x0[i] + rng.normal(0, .06) * t * H + b * t ** 2.2, t * H, z0[i] + rng.normal(0, .05) * t * H], 1)
        k.ror(ax, np.linspace(.0052, .0022, 10), 4, (1.5 if torr else .5) / 7)
        m = rng.integers(7, 12) if not torr else rng.integers(2, 6)
        u = np.sort(rng.uniform(.14, .93, m))
        p = np.stack([np.interp(u, t, ax[:, j]) for j in range(3)], 1)
        sd = np.where(rng.uniform(0, 1, m) < .72, 1., -1.)
        r = enhet(np.stack([sd * rng.uniform(.45, .95, m), rng.uniform(.75, 1.25, m), rng.normal(0, .45, m)], 1))
        tv = enhet(np.cross(r, enhet(rng.normal(0, 1, (m, 3)) + np.array([0, .2, 1.6]))))
        L = rng.uniform(.24, .52, m) * (1.15 - .5 * np.abs(u - .55)) * hojd / 2.2
        rad = np.where(torr | (rng.uniform(0, 1, m) < .12 + .5 * (u < .3)), 4.5, rng.integers(2, 4, m) + .5) / 7
        k.band(p, r, tv, L, rng.uniform(.015, .026, m), rng.uniform(.25, 1.1, m), rad, 8, 1., .15)
        if rng.uniform() < vippor and H > hojd * .78:  # vippan hänger åt vindens håll
            n = 85
            u = rng.uniform(0, 1, n)
            tp = ax[-1]
            sk = tp + np.stack([u * .10 + .035 * u ** 2, u * .27, np.zeros(n)], 1) * hojd / 2.2
            r = enhet(np.stack([rng.normal(.55, .42, n), rng.normal(.85, .3, n) - u * .4, rng.normal(0, .35, n)], 1))
            k.band(sk, r, enhet(np.cross(r, rng.normal(0, 1, (n, 3)))), (.115 * (1 - u * .62)) * rng.uniform(.6, 1.1, n), np.full(n, .0065), rng.uniform(.2, .9, n),
                   np.where(rng.uniform(0, 1, n) < .5, 5.5, 6.5) / 7, 3, .7)
    return [k.spara(namn) + " " + palett(namn + "_pal", ho if host else gr) + " 0.12"]


def gras(namn, antal, bredd, hojd, ax_, host, djup=.16):
    k = Nat()
    gr = [[(52, 72, 24), (84, 110, 36), (126, 138, 62)], [(60, 84, 28), (96, 124, 42), (142, 150, 74)], [(120, 112, 60), (156, 144, 86), (178, 164, 108)], [(128, 104, 66), (156, 130, 86), (172, 148, 104)]]
    ho = [[(112, 100, 44), (156, 134, 62), (186, 160, 88)], [(134, 112, 50), (178, 146, 70), (202, 172, 100)], [(150, 126, 72), (186, 160, 98), (204, 180, 122)], [(122, 94, 58), (150, 120, 78), (170, 142, 98)]]
    p = np.stack([rng.uniform(-.5, .5, antal) * bredd, np.zeros(antal), rng.uniform(-djup, djup, antal)], 1)
    r = enhet(np.stack([rng.normal(.12, .30, antal), np.ones(antal), rng.normal(0, .28, antal)], 1))
    kant = 1 - .45 * np.abs(p[:, 0] / bredd * 2) ** 2
    L = hojd * rng.uniform(.45, 1.05, antal) * kant
    k.band(p, r, enhet(np.cross(r, rng.normal(0, 1, (antal, 3)) + np.array([0, 0, 1.2]))), L, rng.uniform(.0045, .009, antal), rng.uniform(.1, .9, antal), (np.where(rng.uniform(0, 1, antal) < (.18 if not host else .5), 2, rng.integers(0, 2, antal)) + .5) / 4, 8)
    n = int(antal * ax_)
    for i in range(n):  # strån med ax
        b = np.array([rng.uniform(-.42, .42) * bredd, 0, rng.uniform(-djup, djup)])
        H = hojd * rng.uniform(1.0, 1.4)
        t = np.linspace(0, 1, 8)
        q = b + np.stack([.16 * H * t ** 2 + rng.normal(0, .05) * t, t * H, rng.normal(0, .05) * t], 1)
        k.ror(q, .0014, 3, 2.5 / 4)
        m = 26
        u = rng.uniform(.80, 1.0, m)
        s = np.stack([np.interp(u, t, q[:, j]) for j in range(3)], 1)
        d = enhet(np.stack([rng.normal(.3, .5, m), rng.uniform(.5, 1.3, m), rng.normal(0, .5, m)], 1))
        k.band(s, d, enhet(np.cross(d, rng.normal(0, 1, (m, 3)))), rng.uniform(.018, .040, m), np.full(m, .0036), np.full(m, .3), np.full(m, 3.5 / 4), 2, .7)
    return [k.spara(namn) + " " + palett(namn + "_pal", ho if host else gr) + " 0.1"]


# ---------------------------------------------------------------- recepten

def recept(vill):
    for d in (RAA, SPR):
        d.mkdir(parents=True, exist_ok=True)
    R = {}

    def modell(namn, ppm, vrid, delar, platser=((0, 0, 0, 0, 1),)):
        if vill and not any(namn.startswith(v) for v in vill):
            return
        r = [f"modell {namn} {ppm} {vrid}"] + ["plats " + " ".join(f"{v:.4f}" for v in p) for p in platser]
        r += [f"prim {d} 0 {len(platser)}" for d in delar] + ["rita"]
        R[namn] = "\n".join(r)

    def ph(id_, nat, **kw):
        return [d for _, d in las_gltf(id_, nat, **kw)]

    for i, (n, vr) in enumerate(((0, .3), (0, 2.6), (1, .9), (1, 4.0), (2, 1.8))):
        modell(f"gran_{i}", 36, vr, ph("fir_tree_01", [n]))
    for i, (n, vr) in enumerate(((0, .4), (1, 1.9), (2, 3.3))):
        modell(f"tall_{i}", 32, vr, ph("pine_tree_01", [n]))
    for i, vr in enumerate((.2, 2.2)):
        modell(f"lovtrad_{i}", 60, vr, ph("tree_small_02", None))
    for i, n in enumerate((0, 1, 2)):
        modell(f"unggran_{i}", 66, 1. + i, ph("fir_sapling_medium", [n]))
    for i, (h, s) in enumerate(((14, 1), (12.5, 2), (15.5, 1))):
        if vill and not any(f"bjork_{i}".startswith(v) or f"bjorkgul_{i}".startswith(v) for v in vill):
            continue
        d = bjork(f"bjork_{i}", h, s, False)
        modell(f"bjork_{i}", 40, .5, d)
        modell(f"bjorkgul_{i}", 40, .5, bjork(f"bjorkgul_{i}", h, s, True))
    for host in (False, True):
        s = "host" if host else ""
        for i, (a, b, h, v) in enumerate(((46, 1.30, 2.25, .55), (40, 1.15, 2.45, .75), (52, 1.45, 1.85, .25), (26, 1.05, 2.05, .5))):
            if not vill or any(f"vass{s}_{i}".startswith(q) for q in vill):
                modell(f"vass{s}_{i}", 235, 0, vass(f"vass{s}_{i}", a, b, h, v, host))
        for i, (a, b, h, x) in enumerate(((210, 1.1, .52, .05), (170, 1.0, .72, .13), (230, 1.2, .36, 0))):
            if not vill or any(f"gras{s}_{i}".startswith(q) for q in vill):
                modell(f"gras{s}_{i}", 340, 0, gras(f"gras{s}_{i}", a, b, h, x, host))
    modell("buske_1", 210, .3, ph("shrub_02", None))
    modell("buske_2", 210, .3, ph("shrub_03", None))
    modell("buske_3", 210, .3, ph("shrub_04", None))
    modell("ormbunke", 260, .3, ph("fern_02", None))
    modell("ogras", 300, .2, ph("weed_plant_02", None))
    return R


def tumme(namn, hojd=300):
    """En förhandsbild av en avritad växt."""
    d = (SPR / f"{namn}.spr").read_bytes()
    b, h = struct.unpack("<2i", d[:8])
    a = np.frombuffer(d, np.uint8, b * h * 8, 48).reshape(h, b, 8)
    al = a[..., 3:4] / 255
    f = a[..., :3] / 255.
    lj = (.35 + .65 * a[..., 7:8] / 255) * (.6 + .5 * a[..., 5:6] / 255)
    im = Image.fromarray((np.clip(f * lj * 1.6 * al + (1 - al) * np.array([.62, .72, .80]), 0, 1) * 255).astype(np.uint8))
    return im.resize((max(1, b * hojd // h), hojd), Image.LANCZOS)


def karta(namn, mal, hojd=300, bredd=1500):
    x, rader, rad = 0, [], []
    for n in namn:
        im = tumme(n, hojd)
        if x + im.width > bredd and rad:
            rader.append(rad)
            rad, x = [], 0
        rad.append((im, x))
        x += im.width + 6
    rader.append(rad)
    ut = Image.new("RGB", (bredd, len(rader) * (hojd + 6)), (158, 184, 204))
    for j, r in enumerate(rader):
        for im, x in r:
            ut.paste(im, (x, j * (hojd + 6)))
    ut.save(mal)


def vaxter(vill):
    exe = bygg_exe()
    R = recept(vill)
    f = UT / f"recept_{zlib.crc32(' '.join(R).encode()):08x}.txt"
    f.write_text("\n".join(R.values()) + "\n", encoding="utf-8")
    kod, text = kor([exe, "bild", f, SPR])
    print(text)
    return kod


# ---------------------------------------------------------------- miljöerna

T = "trad"
MILJOER = {
    # sol: åt vilket håll (grader, - = vänster), styrka, minsta styrka mot himlen. expo = hur ljus himlen blir.
    "gryning": dict(hdr="belfast_sunset", sol=(-40, 1.0, 1.8, 8), expo=.32, dimma=(.0028, .92, 1.20, 2.05, .66), dis=(.026, 1.0), mark=(.060, .078, .030), skog=(1., 1.), host=False),
    "dag": dict(hdr="kloofendal_48d_partly_cloudy", sol=(118, 1.0, 1.2, 0), expo=.36, dimma=(.0010, .96, 1., 1.05, .9), dis=(.003, 1.5), mark=(.075, .098, .032), skog=(1., 1.), host=False),
    "solnedgang": dict(hdr="kloppenheim_06", sol=(40, 1.4, 2.0, 7), expo=.27, dimma=(.0024, 1.03, .97, .96, .62), dis=(.010, 1.2), mark=(.066, .078, .030), skog=(1., 1.), host=False),
    "host": dict(hdr="table_mountain_1", sol=(-122, .72, 1.3, 6), expo=.28, dimma=(.0014, 1., 1., 1.02, .75), dis=(.008, 1.3), mark=(.130, .098, .040), skog=(1., 1.), host=True),
}
SKOG = {  # (i brynet, inne i skogen, höjd i meter, färgton)
    False: [("gran_0", .9, 1.2, 19, 1, 1, 1), ("gran_1", .9, 1.2, 18, 1, 1, 1), ("gran_2", 1., 1., 15, 1, 1, 1), ("gran_3", 1., 1., 15, 1, 1, 1), ("gran_4", .5, .6, 14, 1, 1, 1),
            ("tall_0", .6, 1.1, 20, 2.1, 2.2, 1.6), ("tall_1", .6, 1.1, 19, 2.1, 2.2, 1.6), ("tall_2", .5, .9, 18, 2.1, 2.2, 1.6),
            ("bjork_0", 1.5, .25, 15, 1, 1, 1), ("bjork_1", 1.5, .2, 13, 1, 1, 1), ("bjork_2", 1.2, .25, 16, 1, 1, 1),
            ("lovtrad_0", 1.6, .1, 8, .8, 1., .7), ("lovtrad_1", 1.6, .1, 7, .9, 1., .7), ("unggran_0", 1.3, .7, 14, .72, .84, .62), ("unggran_1", 1.3, .7, 15, .74, .82, .66), ("unggran_2", 1.6, .2, 9, .78, .9, .62)],
    True: [("gran_0", .9, 1.2, 19, 1, 1, 1), ("gran_1", .9, 1.2, 18, 1, 1, 1), ("gran_2", 1., 1., 15, 1, 1, 1), ("gran_3", 1., 1., 15, 1, 1, 1), ("gran_4", .5, .6, 14, 1, 1, 1),
           ("tall_0", .6, 1.1, 20, 2.1, 2.2, 1.6), ("tall_1", .6, 1.1, 19, 2.1, 2.2, 1.6), ("tall_2", .5, .9, 18, 2.1, 2.2, 1.6),
           ("bjorkgul_0", 1.9, .5, 15, 1, 1, 1), ("bjorkgul_1", 1.9, .4, 13, 1, .92, 1), ("bjorkgul_2", 1.6, .5, 16, 1, 1.05, 1),
           ("lovtrad_0", 1.7, .1, 8, 3.4, 1.25, .5), ("lovtrad_1", 1.7, .1, 7, 3.6, .85, .5), ("unggran_0", 1.3, .7, 14, .72, .84, .62), ("unggran_1", 1.3, .7, 15, .74, .82, .66), ("unggran_2", 1.6, .2, 9, .78, .9, .62)],
}
# Namn, färgton och åt vilket håll växten står (ljuset räknas för just det hållet). Träden står på 24-44 meter och ger djup åt skogen.
ATLAS = [("vass{h}_0", 1, 1, 1, 0), ("vass{h}_1", 1, 1, 1, 0), ("vass{h}_2", 1, 1, 1, 0), ("vass{h}_3", 1, 1, 1, 0), ("gras{h}_0", 1, 1, 1, 0), ("gras{h}_1", 1, 1, 1, 0), ("gras{h}_2", 1, 1, 1, 0),
         ("buske_1", 1.2, 1.25, 1, 0), ("ormbunke", 1, 1, 1, 0), ("bjork{g}_0", 1, 1, 1, -72), ("bjork{g}_1", 1, 1, 1, 80), ("unggran_0", .72, .84, .62, -100), ("unggran_1", .74, .82, .66, 95),
         ("gran_2", 1, 1, 1, 150), ("tall_1", 2.1, 2.2, 1.6, -150), ("bjork{g}_2", 1, 1, 1, 180), ("unggran_2", .78, .9, .62, 180), ("lovtrad_1", .9, 1, .7, 120)]


def fyll_kant(rgb, a):
    """Sprider färgen utanför kanten, så att mindre kopior av bilden inte får mörka ränder."""
    f = rgb.astype(np.float32) * (a[..., None] > 8)
    w = (a > 8).astype(np.float32)
    nivaer = []
    while min(w.shape) > 2:
        nivaer.append((f, w))
        h, b = w.shape[0] // 2 * 2, w.shape[1] // 2 * 2
        f = f[:h, :b].reshape(h // 2, 2, b // 2, 2, 3).sum((1, 3))
        w = w[:h, :b].reshape(h // 2, 2, b // 2, 2).sum((1, 3))
    c = f / np.maximum(w, 1e-6)[..., None]
    for f, w in reversed(nivaer):
        s = c.repeat(2, 0).repeat(2, 1)
        s = np.pad(s, ((0, w.shape[0] - s.shape[0]), (0, w.shape[1] - s.shape[1]), (0, 0)), "edge")
        c = np.where(w[..., None] > 0, f / np.maximum(w, 1e-6)[..., None], s)
    return c


def packa_atlas(fil, namn, S=2048):
    d = fil.read_bytes()
    o, bilder = 0, []
    for n in namn:
        b, h, ppm, x0, y1 = struct.unpack_from("<2i3f", d, o)
        o += 20
        bilder.append((n, np.frombuffer(d, np.uint8, b * h * 4, o).reshape(h, b, 4), ppm, x0, y1))
        o += b * h * 4
    ut = np.zeros((S, S, 4), np.uint8)
    rutor, x, y, rh = {}, 4, 4, 0
    for n, im, ppm, x0, y1 in sorted(bilder, key=lambda q: -q[1].shape[0]):
        h, b = im.shape[:2]
        if x + b + 4 > S:
            x, y, rh = 4, y + rh + 8, 0
        assert y + h <= S, f"atlasen är full vid {n}"
        ut[y:y + h, x:x + b] = im
        rutor[n.replace("host", "").replace("gul", "")] = [x / S, y / S, b / S, h / S, b / ppm, h / ppm, (x0 + b / ppm / 2), y1 - h / ppm]
        x, rh = x + b + 8, max(rh, h)
    ut[..., :3] = np.clip(fyll_kant(ut[..., :3], ut[..., 3]) + .5, 0, 255)
    return Image.fromarray(ut, "RGBA"), rutor


def halvt(fil):
    """Spegelbilden: halva flyttal, från 512 x 256 ner till en punkt."""
    a = np.fromfile(fil, np.float32).astype(np.float16)
    return a.tobytes()


def miljo(vill):
    exe = bygg_exe()
    data = REPO / "spel" / "data"
    for namn in vill or MILJOER:
        m = MILJOER[namn]
        ut = UT / namn
        s = "host" if m["host"] else ""
        atl = [(a[0].format(h=s, g="gul" if m["host"] else ""), *a[1:]) for a in ATLAS]
        rad = [f"hdr {(PH / 'hdr' / (m['hdr'] + '_puresky_8k.hdr')).as_posix()}", "sol {} {} {} {}".format(*m["sol"]), f"expo {m['expo']}", "dimma {} {} {} {} {}".format(*m["dimma"]),
               "dis {} {}".format(*m["dis"]), "mark {} {} {}".format(*m["mark"]), "skog {} {}".format(*m["skog"])]
        rad += ["trad " + " ".join(str(v) for v in t) for t in SKOG[m["host"]]] + ["atlas " + " ".join(str(v) for v in a) for a in atl]
        (UT / f"{namn}.txt").write_text("\n".join(rad) + "\n", encoding="utf-8")
        kod, text = kor([exe, "miljo", UT / f"{namn}.txt", SPR, ut])
        print(namn, text, flush=True)
        if kod:
            return kod
        im = Image.frombytes("RGB", (8192, 2136), Path(f"{ut}.rgb").read_bytes())
        im.save(data / f"{namn}_himmel.dat", "WEBP", quality=93, method=4)
        im.crop((0, 1100, 8192, 2136)).resize((2048, 259), Image.LANCZOS).save(UT / f"{namn}_bred.png")
        im.crop((4096 - 1000, 2136 - 760, 4096 + 1000, 2136)).save(UT / f"{namn}_mitt.png")
        del im
        a, rutor = packa_atlas(Path(f"{ut}.atlas"), [a[0] for a in atl])
        a.save(data / f"{namn}_vaxter.dat", "WEBP", quality=93, method=4, exact=True)
        a.resize((1024, 1024), Image.LANCZOS).save(UT / f"{namn}_atlas.png")
        j = json.loads(Path(f"{ut}.json").read_text())
        j["rutor"] = rutor
        sp = zlib.compress(halvt(f"{ut}.spegel"), 9)
        jb = json.dumps(j, separators=(",", ":")).encode()
        (data / f"{namn}_ljus.dat").write_bytes(struct.pack("<II", len(jb), len(sp)) + jb + sp)
        print(f"  himmel {(data / f'{namn}_himmel.dat').stat().st_size / 1e6:.1f} MB, växter {(data / f'{namn}_vaxter.dat').stat().st_size / 1e6:.1f} MB, ljus {len(jb) + len(sp)} byte", flush=True)
        for e in (".rgb", ".atlas", ".spegel"):
            Path(f"{ut}{e}").unlink()
    return 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.exit({"vaxter": vaxter, "miljo": miljo}[sys.argv[1]](sys.argv[2:]))
