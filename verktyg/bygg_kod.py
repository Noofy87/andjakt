"""Bygger jaktkärnan (C++) för headsetet (arm64) och för Windows (test på datorn).

    python bygg_kod.py android|windows|prov [--bara-gdcpp]

Verktygen ligger utanför repot, i ANDJAKT_VERKTYG (förval: ~/.andjakt/verktyg). Inga globala inställningar ändras.
Allt körs varsamt (se varsam.py), en kompilator åt gången.
"""
import hashlib
import json
import os
import re
import sys
import time
from pathlib import Path

HAR = Path(__file__).resolve().parent
sys.path.insert(0, str(HAR))
from varsam import kor  # noqa: E402

QUEST = HAR.parent
KOD = QUEST / "kod"
HEM = Path(os.environ.get("ANDJAKT_HEM", Path.home() / ".andjakt"))


class _Verktyg:
    """Egna verktyg först. Det som saknas läses (aldrig skrivs) ur trumspelets verktygsmapp, så att inget behöver hämtas två gånger."""
    rotter = [Path(os.environ.get("ANDJAKT_VERKTYG", HEM / "verktyg")), Path.home() / ".trumrum" / "verktyg"]

    def __truediv__(self, vag):
        for r in self.rotter:
            if (r / vag).exists():
                return r / vag
        return self.rotter[0] / vag


VERKTYG = _Verktyg()
BYGGE = HEM / "bygge"
GDCPP = VERKTYG / "gdcpp/godot-cpp-10.0.0-stable"
API = VERKTYG / "godot/dump/extension_api.json"
NDK = VERKTYG / "ndk/android-ndk-r30/toolchains/llvm/prebuilt/windows-x86_64/bin"
ZIG = VERKTYG / "zig/zig-x86_64-windows-0.17.1/zig.exe"
OPENXR = VERKTYG / "openxr/prefab/modules/headers/include"
os.environ["ZIG_GLOBAL_CACHE_DIR"] = str(BYGGE / "zig-cache")

# Bara de motorklasser som jaktkärnan använder. Resten av Godots API byggs inte.
PROFIL = {"enabled_classes": ["OpenXRExtensionWrapper", "OpenXRAPIExtension", "Engine", "OS", "RefCounted"]}

MAL = {
    "android": {
        "cxx": [str(NDK / "clang++.exe"), "--target=aarch64-linux-android29"],
        "ar": [str(NDK / "llvm-ar.exe")],
        "flaggor": ["-fPIC", "-march=armv8.2-a+fp16", "-DANDROID_ENABLED", "-DUNIX_ENABLED", "-DNDEBUG", "-O2",
                    "-ffunction-sections", "-fdata-sections"],
        "lank": ["-shared", "-static-libstdc++", "-Wl,--gc-sections", "-Wl,-z,max-page-size=16384", "-Wl,--no-undefined",
                 "-Wl,-soname,libjaktkarna.so", "-laaudio", "-llog", "-landroid", "-s"],
        "ut": "libjaktkarna.so",
    },
    "windows": {
        "cxx": [str(ZIG), "c++", "-target", "x86_64-windows-gnu"],
        "ar": [str(ZIG), "ar"],
        "flaggor": ["-DWINDOWS_ENABLED", "-DDEBUG_ENABLED", "-O2", "-march=x86_64_v2", "-fno-sanitize=undefined"],
        "lank": ["-shared", "-lole32", "-lwinmm", "-lavrt"],
        "ut": "jaktkarna.dll",
    },
}
GEMENSAMT = ["-std=c++17", "-fno-exceptions", "-fvisibility=hidden", "-DGDEXTENSION", "-DTHREADS_ENABLED", "-Wall",
             "-Wno-unused-parameter", "-Wno-missing-field-initializers"]


def generera():
    """Skapar Godot-bindningarna för exakt den Godot-version vi använder."""
    gen = BYGGE / "gdcpp"
    marke = gen / "klar.txt"
    nyckel = hashlib.sha1((json.dumps(PROFIL) + str(API.stat().st_size)).encode()).hexdigest()
    if marke.exists() and marke.read_text() == nyckel:
        return gen
    gen.mkdir(parents=True, exist_ok=True)
    profil = gen / "profil.json"
    profil.write_text(json.dumps(PROFIL))
    sys.path.insert(0, str(GDCPP))
    import binding_generator as bg
    from build_profile import generate_trimmed_api
    api = generate_trimmed_api(str(API), str(profil))
    trimmad = gen / "api.json"
    trimmad.write_text(json.dumps(api), encoding="utf-8")
    bg.generate_bindings(str(trimmad), str(GDCPP / "gdextension" / "gdextension_interface.json"), False, "64", "single", str(gen))
    marke.write_text(nyckel)
    return gen


def includes(gen):
    return ["-I", GDCPP / "include", "-I", gen / "gen" / "include", "-isystem", OPENXR, "-I", KOD]


def beroenden(fil: Path, cache={}):
    """Alla egna headerfiler som filen drar in, för att veta när den måste byggas om."""
    if fil in cache:
        return cache[fil]
    ut = {fil}
    cache[fil] = ut
    for rad in fil.read_text(encoding="utf-8", errors="replace").splitlines():
        m = re.match(r'\s*#include\s+"([^"]+)"', rad)
        if m:
            h = fil.parent / m.group(1)
            if h.exists():
                ut |= beroenden(h)
    return ut


def kompilera(mal, filer, utmapp, inc, extra=()):
    m = MAL[mal]
    utmapp.mkdir(parents=True, exist_ok=True)
    jobb, objekt = [], []
    for f in filer:
        namn = re.sub(r"[^A-Za-z0-9_]", "_", str(f.relative_to(f.parents[1]))) + ".o"
        o = utmapp / namn
        objekt.append(o)
        nyast = max(p.stat().st_mtime for p in (beroenden(f) if KOD in f.parents else {f}))
        if not o.exists() or o.stat().st_mtime < nyast:
            jobb.append((f, o))
    fel = []

    def en(fo):
        f, o = fo
        t = time.time()
        kod, text = kor([*m["cxx"], *GEMENSAMT, *m["flaggor"], *extra, *inc, "-c", f, "-o", o], fram=True)
        if kod:
            o.unlink(missing_ok=True)
            fel.append(f"{f.name}:\n{text}")
        elif text and KOD in f.parents:
            print(text)
        return f.name, time.time() - t, kod

    if jobb:
        for i, fo in enumerate(jobb):
            namn, sek, kod = en(fo)
            if kod or utmapp.name == "kod" or sek > 25 or i % 20 == 19:
                print(f"  {'FEL ' if kod else ''}{namn} {sek:.1f} s ({i + 1} av {len(jobb)})", flush=True)
            if kod and utmapp.name != "kod":
                break
    if fel:
        print("\n\n".join(fel)[:6000])
        sys.exit(1)
    return objekt, len(jobb)


def gdcpp(mal, gen):
    filer = [f for d in ("src", "src/core", "src/classes", "src/variant") for f in sorted((GDCPP / d).glob("*.cpp"))]
    filer += sorted((gen / "gen" / "src").rglob("*.cpp"))
    t = time.time()
    objekt, n = kompilera(mal, filer, BYGGE / mal / "gdcpp", includes(gen), ("-w",))
    lib = BYGGE / mal / "libgdcpp.a"
    if n or not lib.exists():
        lib.unlink(missing_ok=True)
        lista = BYGGE / mal / "ar.txt"
        lista.write_text("\n".join(f'"{o.as_posix()}"' for o in objekt))
        kod, text = kor([*MAL[mal]["ar"], "rcs", lib, f"@{lista}"], fram=True)
        if kod:
            sys.exit(text)
    print(f"godot-cpp för {mal}: {n} av {len(filer)} filer byggda på {time.time() - t:.0f} s")
    return lib


def main():
    mal = sys.argv[1]
    t = time.time()
    if mal == "prov":  # fristående testprogram, utan Godot
        import prov_kod
        return prov_kod.main(sys.argv[2:])
    gen = generera()
    lib = gdcpp(mal, gen)
    if "--bara-gdcpp" in sys.argv:
        return 0
    filer = sorted((KOD / "src").glob("*.cpp"))
    objekt, n = kompilera(mal, filer, BYGGE / mal / "kod", includes(gen))
    ut = QUEST / "spel" / "addons" / "jaktkarna" / mal / MAL[mal]["ut"]
    ut.parent.mkdir(parents=True, exist_ok=True)
    kod, text = kor([*MAL[mal]["cxx"], *objekt, lib, *MAL[mal]["lank"], "-o", ut], fram=True)
    if kod:
        sys.exit("Länkning:\n" + text[:5000])
    for skrap in ut.parent.glob("*.lib"):
        skrap.unlink()
    print(f"{ut.name}: {ut.stat().st_size / 1e6:.2f} MB, {n} filer byggda, {time.time() - t:.0f} s")
    return 0


if __name__ == "__main__":
    sys.exit(main())
