"""Bygger spelets egna modeller och lägger dem i spel/data/modeller.dat.

    python bygg_modeller.py                    allt
    python bygg_modeller.py jakt               bara några (vapen, jakt, hand, annat), som förhandsbilder i byggmappen
    python bygg_modeller.py byt jakt           bygger några och byter ut just dem i spelets fil
    python bygg_modeller.py djur [skvatt …]    hunden och änderna, in i spelets fil
"""
import struct
import sys
from pathlib import Path

HAR = Path(__file__).resolve().parent
sys.path.insert(0, str(HAR))
import bygg_landskap as bl  # noqa: E402
from varsam import kor  # noqa: E402
from PIL import Image  # noqa: E402


def delar(b):
    """Filens nät var för sig, i ordning."""
    i, ut = 0, {}
    while i < len(b):
        nv, ni = struct.unpack_from("<II", b, i + 32)
        n = 40 + (nv * 80 if ni == 0xFFFFFFFF else nv * 40 + ni * 4)
        ut[b[i:i + 32].split(b"\0")[0].decode()] = b[i:i + n]
        i += n
    return ut


def bild(namn, fil, kvalitet):
    """En rå bild från byggprogrammet blir en av spelets bildfiler."""
    b = fil.read_bytes()
    w, h = struct.unpack_from("<II", b)
    im = Image.frombuffer("RGBA", (w, h), b[8:], "raw", "RGBA", 0, 1)
    ut = bl.REPO / "spel" / "data" / f"{namn}.dat"
    im.save(ut, "WEBP", quality=kvalitet, method=5, exact=True)
    print(f"  {namn}: {w} x {h}, {ut.stat().st_size / 1e3:.0f} kB")


DJUR = {  # program: {rå bild: (spelets namn, kvalitet)}
    "skvatt": {"hund": ("hund", 90), "har": ("har", 92)},
    "anderna": {f"and_{a}": (f"and_{a}", 92) for a in ("grasand", "grasand_hona", "kricka", "knipa", "guldand")},
}


def djur(vilka, bilder=True):
    """Hunden och änderna byggs av egna program, strå för strå och fjäder för fjäder. Ger tillbaka näten."""
    mapp = bl.UT / "djur"
    mapp.mkdir(exist_ok=True)
    nat = {}
    for p in vilka:
        kod, text = kor([bl.bygg_exe(p, ["bas.cpp"]), mapp])
        print(text)
        if kod:
            sys.exit(kod)
        nat.update(delar((mapp / f"{p}.dat").read_bytes()))
        for ra, (namn, kv) in DJUR[p].items() if bilder else ():
            bild(namn, mapp / f"{ra}.rgba", kv)
    for p in mapp.glob("*.ppm"):
        Image.open(p).save(p.with_suffix(".png"))
        p.unlink()
    return nat


def main(vill):
    if vill[:1] == ["djur"]:  # bara djuren, in i spelets fil
        spel = bl.REPO / "spel" / "data" / "modeller.dat"
        gamla = delar(spel.read_bytes())
        gamla.update(djur(vill[1:] or DJUR))
        spel.write_bytes(b"".join(gamla.values()))
        print(f"{spel.name}: {spel.stat().st_size / 1e6:.2f} MB")
        return 0
    byt = vill[:1] == ["byt"]
    vill = vill[1:] if byt else vill
    exe = bl.bygg_exe("modeller", ["vapen.cpp", "bas.cpp"])
    ut = bl.REPO / "spel" / "data" / "modeller.dat" if not vill else bl.UT / ("prov_" + "_".join(vill) + ".dat")
    kod, text = kor([exe, bl.UT / "modeller.dat" if not vill else ut, *vill])
    print(text)
    if kod:
        return kod
    if not vill:
        nat = delar((bl.UT / "modeller.dat").read_bytes())
        nat.update(djur(DJUR))
        ut.write_bytes(b"".join(nat.values()))
    if byt:
        spel = bl.REPO / "spel" / "data" / "modeller.dat"
        gamla, nya = delar(spel.read_bytes()), delar(ut.read_bytes())
        gamla.update(nya)
        spel.write_bytes(b"".join(gamla.values()))
        print("bytte", ", ".join(nya))
    for p in bl.UT.glob("*.ppm"):
        Image.open(p).save(p.with_suffix(".png"))
        p.unlink()
    print(f"{ut.name}: {ut.stat().st_size / 1e6:.2f} MB")
    return 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.exit(main(sys.argv[1:]))
