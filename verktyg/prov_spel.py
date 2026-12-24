"""Provkör hela spelet på datorn med en simulerad spelare.

    python prov_spel.py import                     läser in projektet (första gången, eller när filer tillkommit)
    python prov_spel.py skript                     letar fel i skripten utan att köra dem
    python prov_spel.py vad=meny,klassiskt,fri      utan bild, snabbt
    python prov_spel.py bild=dag-fram+host-hund-nara   ritar på riktigt och sparar png
    python prov_spel.py ogon=dag-fram                   båda ögonen i ett svep i OpenGL ES, som i headsetet
    python prov_spel.py live                            ligger kvar och tar emot order, så att en bild tar några sekunder
    python prov_spel.py order shader "bild dag-fram+dag-meny" [ark=namn] [slut]
    python prov_spel.py headset [utan=pcm,param] [bredd=640] [slut=29]   hela appen mot låtsasheadsetet, med bilder
    python prov_spel.py apk [fil.apk]                   samma sak med innehållet i den färdiga APK:n
"""
import os
import shutil
import sys
import threading
import time
from pathlib import Path

HAR = Path(__file__).resolve().parent
sys.path.insert(0, str(HAR))
import bygg_kod as bk  # noqa: E402
import prov_kod  # noqa: E402
from varsam import kor  # noqa: E402

GODOT = bk.VERKTYG / "godot/godot_console.exe"
SPEL = bk.QUEST / "spel"
UT = bk.BYGGE / "provbilder"
VENDORS = bk.VERKTYG / "vendors/asset/addons/godotopenxrvendors"
SPARAT = Path(os.environ.get("APPDATA", ".")) / "Godot/app_userdata/Vingslag"
RITA = ["--rendering-method", "gl_compatibility", "--resolution", "64x64", "--position", "0,0"]


def _avbryt_vid_stavfel(klar, t0):
    """Ett skript som inte går att läsa ger ett prov som aldrig blir klart. Då stoppas vår egen Godot direkt."""
    import psutil
    logg = SPARAT / "logs/godot.log"
    while not klar.wait(3):
        try:
            if logg.stat().st_mtime > t0 and "Parse Error" in logg.read_text(encoding="utf-8", errors="replace"):
                for p in psutil.Process().children(recursive=True):
                    if p.name().lower().startswith("godot"):
                        p.kill()
                return
        except (OSError, psutil.Error):
            pass


def godot(flaggor, tid, env=None):
    """Kör Godot och skriver ut det som betyder något. Allt sparas i senast.log."""
    klar = threading.Event()
    threading.Thread(target=_avbryt_vid_stavfel, args=(klar, time.time()), daemon=True).start()
    kod, text = kor([GODOT, *flaggor], tid=tid, env=env, fram=True)
    klar.set()
    (UT / "senast.log").write_text(text, encoding="utf-8")
    ut, hoppa = [], False
    for rad in text.splitlines():
        if hoppa and rad.lstrip().startswith("at:"):
            hoppa = False
            continue
        hoppa = "Unreferenced static string" in rad or "were leaked at exit" in rad or "Pages in use exist" in rad  # städning vid avslut
        if not hoppa and rad.strip():
            ut.append(rad)
    if "SCRIPT ERROR" in text or "Parse Error" in text:
        ut.append(" FEL  skriptfel, se ovan och i senast.log")
        kod = kod or 1
    if len(ut) > 400:  # felen visas alltid
        ut = [*ut[:300], f"… {len(ut) - 350} rader till i senast.log …", *(r for r in ut[300:-50] if " FEL " in r), *ut[-50:]]
    print("\n".join(ut))
    return kod


def lagg_i_rum(fil):
    """Lägger en genomskinlig bild på en vägg och ett trägolv i vardagsljus, som genomsikten skulle visa."""
    import numpy as np
    from PIL import Image
    im = np.asarray(Image.open(fil).convert("RGBA"), np.float32) / 255
    h, b = im.shape[:2]
    y, x = np.mgrid[0:h, 0:b].astype(np.float32)
    bak = np.empty((h, b, 3), np.float32)
    kant = h * .34
    bak[:] = np.array([.70, .68, .64])
    djup = 1 / np.maximum(.02, (y - kant) / h)
    planka = (((x - b / 2) * djup / b * 5) % 1 < .03) * np.clip(1.4 - djup * .2, 0, 1)
    golv = np.array([.58, .45, .33]) * (1 - .25 * planka)[..., None]
    bak = np.where((y > kant)[..., None], golv, bak)
    ut = im[..., :3] + (1 - im[..., 3:]) * bak  # färgen är redan gånger täckningen
    Image.fromarray((np.clip(ut, 0, 1) * 255).astype(np.uint8)).save(fil)


def tillagg():
    """Metas tillägg kopieras in i projektet, bara det som behövs på datorn och vid exporten."""
    mal = SPEL / "addons/godotopenxrvendors"
    for f in ("plugin.gdextension", "plugin.gdextension.uid", *(f".bin/windows/template_{t}/x86_64/libgodotopenxrvendors.dll" for t in ("debug", "release"))):
        a, b = VENDORS / f, mal / f
        if a.exists() and (not b.exists() or b.stat().st_size != a.stat().st_size):
            b.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(a, b)


def packa_upp(apk):
    """Filerna i den färdiga APK:n som en körbar mapp. Bara de två C++-tilläggen byts mot sina Windows-versioner."""
    import zipfile
    mal = bk.BYGGE / "apkprov"
    shutil.rmtree(mal, ignore_errors=True)
    with zipfile.ZipFile(apk) as z:
        for n in z.namelist():
            if n.startswith("assets/") and not n.endswith("/"):
                f = mal / n[7:]
                f.parent.mkdir(parents=True, exist_ok=True)
                f.write_bytes(z.read(n))
    for d in ("addons/jaktkarna/windows", "addons/godotopenxrvendors"):
        shutil.copytree(SPEL / d, mal / d, dirs_exist_ok=True)
    (mal / "prov").mkdir()  # det som styr låtsashänderna. Det finns inte i APK:n och läggs bara bredvid
    for f in (SPEL / "prov").glob("headset.*"):
        shutil.copy2(f, mal / "prov" / f.name)
    return mal


def facit(headset_, app):
    """Jämför varje skott som appen räknade med vart handkontrollen verkligen pekade när avtryckaren passerade brytpunkten."""
    import numpy as np
    f = [[float(x) for x in r.split()[1:]] for r in headset_.splitlines() if r.startswith("FACIT")]
    s = [[float(x) for x in r.split()[1:]] for r in app.splitlines() if r.startswith("SKOTT")]
    v = [[float(x) for x in r.split()[1:]] for r in headset_.splitlines() if r.startswith("VIBB")]
    if not s or not f:
        print(" FEL  inga skott att jämföra")
        return 1
    tid, vinkel, vibb, sent, utan, stopp = [], [], [], [], 0, 0
    for q in s:
        b = min(f, key=lambda x: abs(x[2] - q[1]))
        stod = b[9] > 60 or b[10] <= 0 or b[11] >= 1  # datorn stod stilla under själva trycket, så ingen kan veta när det hände
        if abs(b[2] - q[1]) > (max(60, b[9]) if stod else 60) * 1e6:
            utan += 1
            continue
        if stod:
            stopp += 1
            continue
        a, d = np.array(q[5:8]), np.array(b[6:9])
        tid.append((q[1] - b[2]) * 1e-6)
        vinkel.append(np.degrees(np.arccos(np.clip(a @ d / np.linalg.norm(a) / np.linalg.norm(d), -1, 1))))
        sent.append((q[8] - b[2]) * 1e-6)
        w = [x for x in v if x[1] == 1 and x[4] > .05 and 0 <= x[0] - b[2] < 120e6]
        if w:
            vibb.append((w[0][0] - b[2]) * 1e-6)
    tid, vinkel, sent, vibb = map(np.array, (tid, vinkel, sent, vibb))
    if not len(tid):
        print(" FEL  inga skott utan avbrott")
        return 1
    ok = utan == 0 and np.abs(tid).max() < .5 and vinkel.max() < .05 and len(vibb) >= .9 * len(tid)
    print(f"{'  ok ' if ok else ' FEL '} {len(tid)} skott mot headsetets facit ({utan} utan motsvarighet, {stopp} till räknas inte: datorn stannade under trycket)")
    for n, x, e in (("skottets tid", tid, "ms"), ("riktningen", vinkel, "grader"), ("skottet upptäcks efter", sent, "ms"), ("vibrationen efter", vibb, "ms")):
        print(f"       {n}: median {np.median(x):.3f}, sämst {np.abs(x).max():.3f} {e}")
    return 0 if ok else 1


def headset(a, projekt=SPEL, scen=("res://prov/headset.tscn",)):
    """Startar den riktiga appen, men mot vårt låtsasheadset i stället för Metas körmiljö."""
    from PIL import Image
    prov_kod.bygg("headset")
    UT.mkdir(parents=True, exist_ok=True)
    for f in [*UT.glob("headset*.bmp"), UT / "headset.log", SPARAT / "vingslag.json"]:  # första starten varje gång
        f.unlink(missing_ok=True)
    val = dict(q.split("=", 1) for q in a if "=" in q)
    env = {**os.environ, "XR_RUNTIME_JSON": str(bk.BYGGE / "prov/headset.json"), "ANDJAKT_UT": str(UT), "ANDJAKT_BREDD": val.get("bredd", "640"),
           "ANDJAKT_UTAN": val.get("utan", ""), "ANDJAKT_SLUT": val.get("slut", "330"), "ANDJAKT_VAD": val.get("vad", "")}
    kod = godot([*RITA, *(["--verbose"] if "verbose" in a else []), "--path", projekt, "--xr-mode", "on", "--audio-driver", "Dummy", *scen], 400, env)
    logg = UT / "headset.log"
    text = logg.read_text(encoding="utf-8", errors="replace") if logg.exists() else "ingen logg: appen nådde aldrig låtsasheadsetet"
    print(f"--- slutkod {kod}\n" + "\n".join(r for r in text.splitlines() if not r.startswith(("FACIT", "VIBB")) and "provet: ok" not in r))
    if val.get("vad") != "ogon":
        kod |= facit(text, (UT / "senast.log").read_text(encoding="utf-8", errors="replace"))
    for f in sorted(UT.glob("headset*.bmp")):
        im = Image.open(f).convert("RGB")
        im.save(f.with_suffix(".png"))
        f.unlink()
        w = im.width // 2
        v, h = (sum(im.crop((x, 0, x + w, im.height)).resize((1, 1), Image.BOX).getpixel((0, 0))) / 3 for x in (0, w))
        print(f"{'  ok ' if abs(v - h) < 25 else ' FEL '} {f.stem}: vänster öga {v:.0f}, höger öga {h:.0f} av 255")
    return kod


def ark(namn, bilder, bredd=640):
    """Lägger bilderna i ett ark, tre i bredd."""
    from PIL import Image
    bilder = [q for n in bilder for q in ([f"{n}-{i}" for i in (0, 1, 2, 3, "ner")] if n.endswith("-runt") else [n])]
    im = [Image.open(UT / f"{n}.png").convert("RGB") for n in bilder if (UT / f"{n}.png").exists()]
    if not im:
        return
    h = round(bredd * im[0].height / im[0].width)
    k = min(3, len(im))
    ut = Image.new("RGB", (bredd * k, h * ((len(im) + k - 1) // k)))
    for i, q in enumerate(im):
        ut.paste(q.resize((bredd, h), Image.LANCZOS), (i % k * bredd, i // k * h))
    ut.save(UT / f"{namn}.png")


def order(a):
    """Skickar order till ett levande prov och väntar på svaret."""
    val = dict(q.split("=", 1) for q in a if q.startswith(("ark=", "tid=")))
    a = [q for q in a if not q.startswith(("ark=", "tid="))]
    logg = SPARAT / "logs/godot.log"
    fore = logg.stat().st_size if logg.exists() else 0
    (UT / "klar.txt").unlink(missing_ok=True)
    (UT / "order.tmp").write_text("\n".join(a), encoding="utf-8")
    os.replace(UT / "order.tmp", UT / "order.txt")
    t0 = time.time()
    while not (UT / "klar.txt").exists():
        time.sleep(.1)
        if time.time() - t0 > float(val.get("tid", 110)):
            print("inget svar")
            break
    with open(logg, "rb") as f:
        f.seek(fore)
        rader = f.read().decode("utf-8", "replace").splitlines()
    print("\n".join(rader[:120]))
    if "ark" in val:
        ark(val["ark"], [n for q in a if q.startswith("bild ") for n in q[5:].split("+")])
    print(f"{time.time() - t0:.1f} s")
    return 0


def main(a):
    UT.mkdir(parents=True, exist_ok=True)
    if a and a[0] == "order":
        return order(a[1:])
    tillagg()
    if a and a[0] == "headset":
        return headset(a[1:])
    if a and a[0] == "apk":
        apk = Path(a[1]) if len(a) > 1 and a[1].endswith(".apk") else max(bk.BYGGE.glob("Vingslag-*.apk"), key=lambda f: f.stat().st_mtime)
        print("provar", apk.name, f"{apk.stat().st_size / 1e6:.1f} MB", flush=True)
        return headset(a[1:], packa_upp(apk))
    if a and a[0] == "import":
        return godot(["--headless", "--path", SPEL, "--import"], 280)
    if a and a[0] == "skript":  # bara läsa skripten, utan att köra något
        summa = 0
        for f in a[1:] or [*sorted((SPEL / "skript").glob("*.gd")), SPEL / "prov/prov.gd"]:
            f = Path(f).resolve()
            print("---", f.name, flush=True)
            summa |= godot(["--headless", "--path", SPEL, "--check-only", "--script", "res://" + f.relative_to(SPEL).as_posix()], 60)
        return summa
    if a and a[0] == "live":
        (UT / "klar.txt").unlink(missing_ok=True)
        os.environ["ANDJAKT_I_TUR"] = "1"  # den ligger mest still, så andra steg behöver inte vänta på den
        flaggor = [*RITA, "--audio-driver", "Dummy", *(["--rendering-driver", "opengl3_angle"] if "es" in a else [])]
        return godot([*flaggor, "--path", SPEL, "--xr-mode", "off", "res://prov/prov.tscn", "--", f"ut={UT.as_posix()}", "vad=live", "bild="], 3 * 3600)
    bilder = any(q.startswith("bild=") for q in a)
    if bilder:
        a = ["vad=bilder", *a]
    if any(q.startswith("ogon=") for q in a):
        bilder, a = True, ["vad=ogon", *a]
    flaggor = [*RITA, "--audio-driver", "Dummy"] if bilder else ["--headless"]
    if "es" in a or "vad=ogon" in a:  # samma grafikspråk som i headsetet (OpenGL ES) i stället för datorns eget
        flaggor += ["--rendering-driver", "opengl3_angle"]
    kod = godot([*flaggor, "--path", SPEL, "--xr-mode", "off", "res://prov/prov.tscn", "--", f"ut={UT.as_posix()}", *a], 560)
    if "genomskinlig" in a:
        for n in next(q for q in a if q.startswith("bild="))[5:].split("+"):
            if "-rum" in n and (UT / f"{n}.png").exists():
                lagg_i_rum(UT / f"{n}.png")
    return kod


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.exit(main(sys.argv[1:]))
