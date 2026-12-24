"""Bygger och kör proven av jaktkärnan på Windows, utan Godot och utan headset.

    python prov_kod.py [vapen] [tid] [lead] [rum] [tex] [ljud] [utgang]
    python prov_kod.py headset     bygger låtsasheadsetet (används av prov_spel.py)
"""
import json
import subprocess
import sys
import time
from pathlib import Path

HAR = Path(__file__).resolve().parent
sys.path.insert(0, str(HAR))
import bygg_kod as bk  # noqa: E402
from varsam import kor  # noqa: E402

BEHOV = {
    "vapen": ["karna.cpp", "vapen.cpp", "varld.cpp", "ljud.cpp", "ljudut.cpp", "bas.cpp"],
    "lead": ["karna.cpp", "vapen.cpp", "varld.cpp", "ljud.cpp", "ljudut.cpp", "bas.cpp"],
    "tid": ["karna.cpp", "vapen.cpp", "varld.cpp", "ljud.cpp", "ljudut.cpp", "bas.cpp"],
    "rum": ["karna.cpp", "vapen.cpp", "varld.cpp", "ljud.cpp", "ljudut.cpp", "bas.cpp"],
    "tex": ["tex.cpp", "bas.cpp"],
    "ljud": ["ljud.cpp", "klipp.cpp", "vorbis.cpp", "bas.cpp"],
    "utgang": ["karna.cpp", "vapen.cpp", "varld.cpp", "ljud.cpp", "bas.cpp"],  # ljudut.cpp läses in i själva provet
    "headset": [],
}
PROV = ["vapen", "tid", "lead", "rum", "tex", "ljud", "utgang"]


def bygg(namn):
    m = bk.MAL["windows"]
    ut = bk.BYGGE / "prov"
    ut.mkdir(parents=True, exist_ok=True)
    dll = namn == "headset"
    kalla = bk.KOD / "prov" / f"prov_{namn}.cpp"
    if not kalla.exists():
        kalla = bk.KOD / "prov" / f"{namn}.cpp"
    filer = [kalla] + [bk.KOD / "src" / f for f in BEHOV[namn]]
    objekt = []
    for f in filer:
        o = ut / (f.stem + ".o")
        nyast = max(p.stat().st_mtime for p in bk.beroenden(f))
        if not o.exists() or o.stat().st_mtime < nyast:
            kod, text = kor([*m["cxx"], *bk.GEMENSAMT, *m["flaggor"], "-isystem", bk.OPENXR, "-c", f, "-o", o], fram=True)
            if text:
                print(text[:5000])
            if kod:
                sys.exit(1)
        objekt.append(o)
    exe = ut / ("headset.dll" if dll else f"{kalla.stem}.exe")
    if not exe.exists() or any(o.stat().st_mtime > exe.stat().st_mtime for o in objekt):
        kod, text = kor([*m["cxx"], *objekt, *(["-shared", "-lopengl32", "-lgdi32", "-luser32", "-lws2_32"] if dll else []), "-lwinmm", "-lole32", "-lavrt", "-o", exe], fram=True)
        if kod:
            sys.exit(text[:5000])
    if dll:
        (ut / "headset.json").write_text(json.dumps({"file_format_version": "1.0.0", "runtime": {
            "name": "Andjakts låtsasheadset", "library_path": exe.as_posix()}}), encoding="utf-8")
    return exe


def main(namn):
    if namn == ["headset"]:
        print(bygg("headset"))
        return 0
    summa = 0
    for n in namn or PROV:
        t = time.time()
        exe = bygg(n)
        print(f"--- {n} (byggt på {time.time() - t:.0f} s)", flush=True)
        plats = [str(bk.QUEST / "spel/data")] if n == "ljud" else []
        r = subprocess.run([str(exe), *plats, str(bk.BYGGE / "prov")], capture_output=True, timeout=110)
        print(r.stdout.decode("utf-8", "replace"), r.stderr.decode("utf-8", "replace")[-1500:])
        summa |= r.returncode
    return summa


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.exit(main(sys.argv[1:]))
