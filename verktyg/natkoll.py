"""Kontrollerar spelets nät: trianglarnas varv mot riktningarna, trasiga trianglar och orimliga värden.

    python natkoll.py            skriver en rad per nät och avslutar med fel om något ligger åt fel håll
"""
import struct
import sys
from pathlib import Path

import numpy as np

DATA = Path(__file__).resolve().parent.parent / "spel/data"


def las(fil):
    b = (DATA / fil).read_bytes()
    i, ut = 0, {}
    while i < len(b):
        namn = b[i:i + 32].split(b"\0")[0].decode()
        nv, ni = struct.unpack_from("<II", b, i + 32)
        i += 40
        if ni == 0xFFFFFFFF:
            ut[namn] = np.frombuffer(b, np.float32, nv * 20, i).reshape(nv, 20)
            i += nv * 80
            continue
        f = {}
        for k, n, typ, s in (("p", 3, np.float32, 12), ("n", 3, np.float32, 12), ("uv", 2, np.float32, 8), ("c0", 4, np.uint8, 4), ("c1", 4, np.uint8, 4)):
            f[k] = np.frombuffer(b, typ, nv * n, i).reshape(nv, n)
            i += nv * s
        f["i"] = np.frombuffer(b, np.uint32, ni, i).reshape(-1, 3)
        i += ni * 4
        ut[namn] = f
    return ut


def main():
    fel = 0
    dubbla = {"kort", "tuva_0", "tuva_1", "tuva_2", "himmel", "mask"}  # ritas från båda hållen
    for fil in ("varld.dat", "modeller.dat"):
        for namn, d in las(fil).items():
            if not isinstance(d, dict):
                continue
            p, n, t = d["p"].astype(np.float64), d["n"], d["i"]
            k = np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]])
            yta = np.linalg.norm(k, axis=1)
            m = n[t].sum(1)
            med = (k * m).sum(1)
            ok = yta > 1e-12
            medurs = float((yta * (med < 0))[ok].sum() / max(yta[ok].sum(), 1e-12))  # Godots framsida är medurs
            tom = int((~ok).sum())
            daligt = namn not in dubbla and medurs < 0.9
            fel += daligt
            print(f"{'FEL' if daligt else 'ok '} {namn:18s} {len(t):6d} trianglar, {medurs * 100:5.1f} % rätt håll, {tom} tomma, |n| {np.linalg.norm(n, axis=1).min():.2f}")
    print("kod", int(fel > 0))
    return int(fel > 0)


if __name__ == "__main__":
    sys.exit(main())
