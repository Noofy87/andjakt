"""Bygger våtmarken: mark, vatten, brygga, stenar och planteringen -> spel/data/varld.dat

Bryggans golv och stenarna är Poly Havens modeller (CC0), resten räknas fram i kod/bygge/varldbygge.cpp.
"""
import json
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image

HAR = Path(__file__).resolve().parent
sys.path.insert(0, str(HAR))
import bygg_landskap as bl  # noqa: E402
from gallra import gallra  # noqa: E402
from varsam import kor  # noqa: E402

TYP = {5121: np.uint8, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
KOMP = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


def gltf(id_, nat):
    """Läge, riktning, karta och index för ett nät."""
    d = bl.PH / id_
    g = json.loads((d / f"{id_}.gltf").read_text(encoding="utf-8"))
    raa = np.memmap(d / g["buffers"][0]["uri"], np.uint8, "r")

    def las(i):
        a = g["accessors"][i]
        v = g["bufferViews"][a["bufferView"]]
        o = v.get("byteOffset", 0) + a.get("byteOffset", 0)
        t = np.dtype(TYP[a["componentType"]])
        k = KOMP[a["type"]]
        st = v.get("byteStride", 0) or t.itemsize * k
        r = np.lib.stride_tricks.as_strided(raa[o:], (a["count"], t.itemsize * k), (st, 1))
        return np.ascontiguousarray(r).view(t).reshape(-1, k)

    p = g["meshes"][nat]["primitives"][0]
    a = p["attributes"]
    return las(a["POSITION"]).copy(), las(a["NORMAL"]).copy(), las(a["TEXCOORD_0"]).copy(), las(p["indices"]).astype(np.uint32).ravel()


def nat(namn, p, n, u, ao, ton, i):
    k = len(p)
    c0 = np.zeros((k, 4), np.uint8)
    c0[:, 2] = 255
    c0[:, 3] = np.clip(ao * 255, 0, 255)
    c1 = np.zeros((k, 4), np.uint8)
    c1[:, :3] = np.clip(np.broadcast_to(ton, (k, 3)) * 255, 0, 255)
    i = i.reshape(-1, 3).copy()  # spelmotorns framsida är medurs: vänd det som ligger moturs mot sin riktning
    fel = (np.cross(p[i[:, 1]] - p[i[:, 0]], p[i[:, 2]] - p[i[:, 0]]) * n[i].sum(1)).sum(1) > 0
    i[fel] = i[fel][:, [0, 2, 1]]
    i = i.ravel()
    return (namn.encode().ljust(32, b"\0") + struct.pack("<2I", k, len(i)) + p.astype("<f4").tobytes() + n.astype("<f4").tobytes() + u.astype("<f4").tobytes() + c0.tobytes()
            + c1.tobytes() + i.astype("<u4").tobytes())


def golv():
    """Bryggans plankor, skalade till bryggans mått (3,4 x 2,7 m)."""
    p, n, u, i = gltf("modular_wooden_pier", 1)
    lo, hi = p.min(0), p.max(0)
    s = np.array([3.42, 0, 2.72]) / (hi - lo)
    s[1] = 1
    q = (p - lo) * s + np.array([-1.71, 0, -1.16])
    topp = np.percentile(p[:, 1][n[:, 1] > .9], 60)
    q[:, 1] = p[:, 1] - topp - .002
    n = n / s
    n /= np.linalg.norm(n, axis=1, keepdims=True)
    ao = np.where(n[:, 1] > .5, 1., .5) * np.clip(1 + (q[:, 1] + .004) / .05, .25, 1)
    return nat("golv", q, n, u, ao, 1., i)


def stenar():
    rng = np.random.default_rng(5)
    ut = [[], [], [], [], []]
    k = 0
    p, n, u, i = gltf("rock_moss_set_01", 2)
    for x, y, z, s, v in ((-3.6, -.40, -7.6, .55, .4), (4.4, -.42, -8.3, .75, 2.2), (-6.9, -.30, -2.2, .9, 4.), (6.2, -.30, 1.4, .7, 1.), (-2.2, -.30, 5.6, .6, 5.)):
        c, si = np.cos(v), np.sin(v)
        R = np.array([[c, 0, si], [0, 1, 0], [-si, 0, c]])
        sk = s * np.array([1, rng.uniform(.7, 1.), 1])
        q = (p * sk) @ R.T + np.array([x, y, z])
        nn = (n / sk) @ R.T
        nn /= np.linalg.norm(nn, axis=1, keepdims=True)
        ut[0].append(q)
        ut[1].append(nn)
        ut[2].append(u)
        ut[3].append(np.clip(.35 + (q[:, 1] - y) / (.35 * s), .25, 1))
        ut[4].append(i + k)
        k += len(q)
    return nat("stenar", *(np.concatenate(v) for v in ut[:4]), 1., np.concatenate(ut[4]))


def konturer(rutor, im):
    """Växtbildernas ytterkanter på fem höjder, så att korten kan skäras tätt och inte ritar tom luft."""
    S = im.shape[0]
    ut = []
    for v in rutor.values():
        x, y, b, h = (int(round(q * S)) for q in v[:4])
        a = im[y:y + h, x:x + b] > 14
        band = []
        for j in range(4):  # nerifrån och upp
            d = a[h - (j + 1) * h // 4:h - j * h // 4].any(0)
            i = np.nonzero(d)[0]
            band.append((max(0., (i[0] - 1.5) / b), min(1., (i[-1] + 2.5) / b)) if len(i) else (.45, .55))
        kant = [band[0]] + [(min(p[0], q[0]), max(p[1], q[1])) for p, q in zip(band, band[1:])] + [band[3]]
        ut.append([round(float(q), 4) for p in kant for q in p])
    return ut


def utan_osynligt(b, bilder):
    """Världen utan de strån som aldrig syns från bryggan."""
    bitar, i = [], 0
    while i < len(b):
        a, c = struct.unpack_from("<2I", b, i + 32)
        s = 40 + (a * 80 if c == 0xFFFFFFFF else a * 40 + c * 4)
        bitar.append((b[i:i + 32], b[i:i + s]))
        i += s
    vart = {n.rstrip(b"\0").decode(): k for k, (n, _) in enumerate(bitar)}
    listor = [np.frombuffer(bitar[vart[n]][1][40:], "<f4").reshape(-1, 20) for n in ("vaxter", "vaxtspegel")]
    for n, v in zip(("vaxter", "vaxtspegel"), gallra(*listor, bilder)):
        namn = bitar[vart[n]][0]
        bitar[vart[n]] = (namn, namn + struct.pack("<2I", len(v), 0xFFFFFFFF) + v.tobytes())
    return b"".join(d for _, d in bitar)


def main():
    exe = bl.bygg_exe("varldbygge")
    data = bl.REPO / "spel" / "data"
    bilder = {}
    for m in ("gryning", "dag", "solnedgang", "host"):  # hösten har egna växtbilder, med andra mått
        b = (data / f"{m}_ljus.dat").read_bytes()
        n = struct.unpack_from("<I", b)[0]
        bilder[m] = json.loads(b[8:8 + n])["rutor"], np.asarray(Image.open(data / f"{m}_vaxter.dat"))[..., 3]
    rutor = bilder["gryning"][0]
    namn = list(rutor)
    kant = {m: konturer({k: r[k] for k in namn}, a) for m, (r, a) in bilder.items()}
    (data / "varld.txt").write_text(json.dumps({"namn": namn, "kant": kant}), encoding="utf-8")
    f = bl.UT / "rutor.txt"
    f.write_text("\n".join(f"{k} {v[4]} {v[5]} {v[6]} {v[7]}" for k, v in rutor.items()) + "\n")
    ut = bl.UT / "varld.dat"
    kod, text = kor([exe, f, ut])
    print(text)
    if kod:
        return kod
    (data / "varld.dat").write_bytes(utan_osynligt(ut.read_bytes(), [([bilder[m][0][k] for k in namn], bilder[m][1]) for m in ("gryning", "host")]) + golv() + stenar())
    print(f"varld.dat: {(data / 'varld.dat').stat().st_size / 1e6:.2f} MB")
    return 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.exit(main())
