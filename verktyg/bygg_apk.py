"""Bygger den färdiga, signerade appen: Vingslag för Quest.

    python bygg_apk.py [--utan-export]

1. Godot exporterar projektet med sin färdiga Android-mall (ingen Gradle behövs).
2. Vi lägger till det mallen saknar: OpenXR-laddaren, Metas tillägg, jaktkärnan, ikonen och ett eget manifest.
3. Paketet radas in (zipalign) och signeras med nyckeln som ligger utanför repot.
"""
import io
import os
import re
import shutil
import struct
import subprocess
import sys
import zipfile
from pathlib import Path

HAR = Path(__file__).resolve().parent
sys.path.insert(0, str(HAR))
import bygg_kod as bk  # noqa: E402
import dexkoll  # noqa: E402
import elfkoll  # noqa: E402
from varsam import kor  # noqa: E402

PAKET = "io.github.noofy87.andjakt.quest"
VERSION, KOD = "1.1.1", 111
SPEL = bk.QUEST / "spel"
BYGGE = bk.BYGGE / "apk"
V = bk.VERKTYG
BT = next((V / "bt").glob("*/"))
JRE = next((V / "jre").glob("*/"))
JAVA = JRE / "bin" / "java.exe"
GODOT = V / "godot/godot_console.exe"
VENDORS = V / "vendors/asset/addons/godotopenxrvendors"
AAR = VENDORS / ".bin/android/release/godotopenxr-meta-release.aar"
ANDROID = V / "plattform/android.jar"
LADDARE = V / "hamtat/openxr-loader-1.1.63.aar"
NYCKEL = Path(os.environ.get("ANDJAKT_NYCKEL", bk.HEM / "nyckel"))
MIN_SDK = 29
NDKLISTA = next((V / "ndk").glob("*/toolchains/llvm/prebuilt/*/sysroot/usr/lib/aarch64-linux-android")) / str(MIN_SDK)
UT = bk.BYGGE / f"Vingslag-{VERSION}.apk"


def maste(kmd, **k):
    kod, text = kor(kmd, **{"fram": k.get("vakta", True), **k})
    if kod:
        sys.exit(f"{Path(str(kmd[0])).name}: fel {kod}\n{text[-4000:]}")
    return text


def godot_installningar():
    """Godots exportkontroll vill veta var Java och signeringsverktygen ligger, fast vi signerar själva."""
    sdk = BYGGE / "sdk"
    mal = sdk / "build-tools" / "36.1.0"
    if not (mal / "apksigner.bat").exists():
        mal.mkdir(parents=True, exist_ok=True)
        shutil.copy2(BT / "apksigner.bat", mal)
        (mal / "lib").mkdir(exist_ok=True)
        shutil.copy2(BT / "lib" / "apksigner.jar", mal / "lib")
        (sdk / "platform-tools").mkdir(exist_ok=True)
        for f in ("adb.exe",):
            shutil.copy2(V / "pt/platform-tools" / f, sdk / "platform-tools")
    # Godot kontrollerar att de här mapparna finns, men bara Gradle-byggen använder dem. Tomma mappar räcker.
    for n in ("platforms/android-36", "cmdline-tools/latest", "ndk/29.0.14206865", "cmake/3.22.1"):
        (sdk / n).mkdir(parents=True, exist_ok=True)
    fil = V / "godot/editor_data/editor_settings-4.8.tres"
    varden = {"export/android/java_sdk_path": JRE.as_posix().rstrip("/"), "export/android/android_sdk_path": sdk.as_posix()}
    text = fil.read_text(encoding="utf-8") if fil.exists() else '[gd_resource type="EditorSettings" format=3]\n\n[resource]\n'
    for n, v in varden.items():
        rad = f'{n} = "{v}"'
        text = re.sub(rf"^{re.escape(n)} = .*$", rad, text, flags=re.M) if f"\n{n} = " in text else text.rstrip("\n") + "\n" + rad + "\n"
    fil.write_text(text, encoding="utf-8")


def exportera():
    BYGGE.mkdir(parents=True, exist_ok=True)
    godot_installningar()
    ra = BYGGE / "ra.apk"
    ra.unlink(missing_ok=True)
    (SPEL / "LICENSER.txt").write_bytes((bk.QUEST / "LICENSES.md").read_bytes())  # licenserna följer med i appen
    kod, text = kor([GODOT, "--headless", "--path", SPEL, "--export-release", "Quest", ra], tid=560, fram=True)
    (BYGGE / "export.log").write_text(text, encoding="utf-8")
    if not ra.exists():
        sys.exit("Exporten misslyckades:\n" + text[-3500:])
    fel = [r for r in text.splitlines() if "ERROR" in r or "error" in r.lower()]
    print(f"exporterad: {ra.stat().st_size / 1e6:.1f} MB", *fel[:8], sep="\n  ")
    return ra


def manifest(ra):
    """Kompilerar manifestet med samma resursnummer som i mallen."""
    text = subprocess.run([str(BT / "aapt2.exe"), "dump", "resources", str(ra)], capture_output=True).stdout.decode("utf-8", "replace")
    nummer = {}
    for namn in ("string/godot_project_name_string", "mipmap/icon", "style/GodotAppSplashTheme", "xml/godot_provider_paths"):
        m = re.search(rf"resource (0x7f[0-9a-f]+) {re.escape(namn)}\b", text)
        if not m:
            sys.exit("Mallen saknar resursen " + namn)
        nummer[namn] = m.group(1)
    arb = BYGGE / "manifest"
    shutil.rmtree(arb, ignore_errors=True)
    (arb / "res/values").mkdir(parents=True)
    (arb / "res/xml").mkdir()
    (arb / "res/mipmap").mkdir()
    (arb / "res/values/v.xml").write_text('<resources><string name="godot_project_name_string">Vingslag</string>'
                                          '<style name="GodotAppSplashTheme" parent="@android:style/Theme.Black.NoTitleBar.Fullscreen"/></resources>', encoding="utf-8")
    (arb / "res/xml/godot_provider_paths.xml").write_text("<paths/>", encoding="utf-8")
    from PIL import Image
    Image.new("RGB", (8, 8)).save(arb / "res/mipmap/icon.png")
    m = (HAR / "android/AndroidManifest.xml").read_text(encoding="utf-8")
    m = m.replace("@PAKET@", PAKET).replace("@KOD@", str(KOD)).replace("@VERSION@", VERSION)
    (arb / "AndroidManifest.xml").write_text(m, encoding="utf-8")
    (arb / "ids.txt").write_text("".join(f"{PAKET}:{n} = {i}\n" for n, i in nummer.items()), encoding="utf-8")
    maste([BT / "aapt2.exe", "compile", "--dir", arb / "res", "-o", arb / "res.zip"], vakta=False)
    maste([BT / "aapt2.exe", "link", "-I", ANDROID, "--manifest", arb / "AndroidManifest.xml", "--stable-ids", arb / "ids.txt",
           "-o", arb / "ut.apk", arb / "res.zip"], vakta=False)
    dump = maste([BT / "aapt2.exe", "dump", "xmltree", "--file", "AndroidManifest.xml", arb / "ut.apk"], vakta=False)
    for n, i in nummer.items():
        if f"@{i}" not in dump:
            sys.exit(f"Resursnumret för {n} blev fel i manifestet")
    return zipfile.ZipFile(arb / "ut.apk").read("AndroidManifest.xml")


def tillagg_dex():
    """Metas tilläggs Java-klasser som dex."""
    arb = BYGGE / "dex"
    dex = arb / "classes.dex"
    if dex.exists():
        return dex.read_bytes()
    shutil.rmtree(arb, ignore_errors=True)
    arb.mkdir(parents=True)
    with zipfile.ZipFile(AAR) as z:
        (arb / "tillagg.jar").write_bytes(z.read("classes.jar"))
    maste([JAVA, "-Xmx220m", "-cp", BT / "lib/d8.jar", "com.android.tools.r8.D8", "--release", "--min-api", "29", "--lib", ANDROID,
           "--output", arb, arb / "tillagg.jar"])
    return dex.read_bytes()


def ikoner():
    """Ikonen i alla storlekar som mallen har. Ger {fil: data}."""
    from PIL import Image
    hel = Image.open(HAR / "android/ikon.png").convert("RGBA")
    fram = Image.open(HAR / "android/ikon_fram.png").convert("RGBA")
    bak = Image.open(HAR / "android/ikon_bak.png").convert("RGBA")
    ut = {}

    def webp(im, n):
        b = io.BytesIO()
        im.resize((n, n), Image.LANCZOS).save(b, "WEBP", quality=94, method=4)
        return b.getvalue()

    mono = Image.new("RGBA", fram.size, (255, 255, 255, 255))
    mono.putalpha(fram.getchannel("A"))
    for mapp, dp in (("mipmap", 4), ("mipmap-mdpi-v4", 1), ("mipmap-hdpi-v4", 1.5), ("mipmap-xhdpi-v4", 2), ("mipmap-xxhdpi-v4", 3), ("mipmap-xxxhdpi-v4", 4)):
        ut[f"res/{mapp}/icon.webp"] = webp(hel, int(48 * dp))
        ut[f"res/{mapp}/icon_foreground.webp"] = webp(fram, int(108 * dp))
        ut[f"res/{mapp}/icon_background.webp"] = webp(bak, int(108 * dp))
        ut[f"res/{mapp}/icon_monochrome.webp"] = webp(mono, int(108 * dp))
    ut["res/drawable/splash_icon.webp"] = webp(fram, 432)
    return ut


def packa(ra):
    byt = {"AndroidManifest.xml": manifest(ra), **ikoner()}
    with zipfile.ZipFile(ra) as z:
        ledigt = next(n for n in (f"classes{i}.dex" for i in range(2, 99)) if n not in z.namelist())
    nytt = {ledigt: tillagg_dex()}
    with zipfile.ZipFile(AAR) as z:
        nytt["lib/arm64-v8a/libgodotopenxrvendors.so"] = z.read("jni/arm64-v8a/libgodotopenxrvendors.so")
        nytt["assets/addons/godotopenxrvendors/plugin.gdextension"] = z.read("assets/addons/godotopenxrvendors/plugin.gdextension")
    with zipfile.ZipFile(LADDARE) as z:
        nytt["lib/arm64-v8a/libopenxr_loader.so"] = z.read("jni/arm64-v8a/libopenxr_loader.so")
    nytt["lib/arm64-v8a/libjaktkarna.so"] = (SPEL / "addons/jaktkarna/android/libjaktkarna.so").read_bytes()
    osign = BYGGE / "osignerad.apk"
    osign.unlink(missing_ok=True)
    datum = (2026, 1, 1, 0, 0, 0)
    tagna = set()
    with zipfile.ZipFile(ra) as a, zipfile.ZipFile(osign, "w") as b:
        def lagg(namn, data, packad):
            i = zipfile.ZipInfo(namn, datum)
            i.compress_type = zipfile.ZIP_DEFLATED if packad else zipfile.ZIP_STORED
            i.external_attr = 0o644 << 16
            b.writestr(i, data, compresslevel=9 if packad else None)
            tagna.add(namn)

        for i in a.infolist():
            n = i.filename
            if n.startswith("META-INF/") and n.endswith((".SF", ".RSA", ".MF", ".EC", ".DSA")):
                continue
            if n.startswith("lib/") and not n.startswith("lib/arm64-v8a/"):
                continue
            if n in nytt or n in tagna or n.endswith("/"):
                continue
            data = byt.pop(n) if n in byt else a.read(i)
            # Ljud och bilder är redan packade. Utan dubbel packning går de att läsa direkt.
            packad = n not in ("resources.arsc",) and not n.endswith((".webp", ".png", ".prof", ".profm")) and i.compress_type != zipfile.ZIP_STORED \
                or n.startswith("lib/") or n.endswith(".dex")
            if n.startswith("assets/") and n.endswith(".dat"):
                packad = False
            lagg(n, data, packad)
        for n, d in nytt.items():
            lagg(n, d, True)
    if byt:
        print("Fanns inte i mallen:", ", ".join(byt))
    return osign


def nyckel():
    """Signeringsnyckeln skapas en gång och ligger utanför repot. Lösenordet är slumpat och ligger bredvid nyckeln."""
    NYCKEL.mkdir(parents=True, exist_ok=True)
    ks, info = NYCKEL / "andjakt.p12", NYCKEL / "losenord.txt"
    if not ks.exists():
        import secrets
        losen = secrets.token_urlsafe(24)
        info.write_text(losen, encoding="ascii")
        r = subprocess.run([str(JRE / "bin/keytool.exe"), "-genkeypair", "-keystore", str(ks), "-storetype", "PKCS12", "-alias", "andjakt", "-keyalg", "RSA",
                            "-keysize", "3072", "-validity", "12000", "-dname", "CN=Andjakt", "-storepass:file", str(info), "-keypass:file", str(info)],
                           capture_output=True, text=True)
        if not ks.exists():
            info.unlink()
            sys.exit("Nyckeln gick inte att skapa: " + r.stdout + r.stderr)
        (NYCKEL / "LÄS MIG.txt").write_text(
            "Andjakts signeringsnyckel.\n\nandjakt.p12   själva nyckeln\nlosenord.txt  nyckelns lösenord\n\n"
            "Spara en kopia av hela mappen på ett säkert ställe. Utan nyckeln går det inte att göra uppdateringar som\n"
            "installeras ovanpå den app som redan finns i headsetet. Lägg aldrig upp filerna på nätet.\n", encoding="utf-8")
        print("ny signeringsnyckel:", ks)
    return ks, info


def signera(osign):
    ks, info = nyckel()
    rak = BYGGE / "rak.apk"
    rak.unlink(missing_ok=True)
    maste([BT / "zipalign.exe", "-P", "16", "-f", "4", osign, rak])
    UT.unlink(missing_ok=True)
    maste([JAVA, "-Xmx300m", "-jar", BT / "lib/apksigner.jar", "sign", "--ks", ks, "--ks-type", "PKCS12", "--ks-key-alias", "andjakt", "--ks-pass", f"file:{info}",
           "--v1-signing-enabled", "false", "--v2-signing-enabled", "true", "--v3-signing-enabled", "true", "--out", UT, rak])
    for skrap in UT.parent.glob(UT.name + ".idsig"):
        skrap.unlink()


def kontrollera():
    """Läser tillbaka den färdiga filen och kontrollerar allt som går utan headset."""
    fel = []
    apksigner = [JAVA, "-Xmx300m", "-jar", BT / "lib/apksigner.jar", "verify", "--verbose"]
    t = maste([*apksigner, "--print-certs", UT])
    if "(APK Signature Scheme v3): true" not in t:
        fel.append("signatur v3")
    if "(APK Signature Scheme v2): true" not in maste([*apksigner, "--min-sdk-version", "24", "--max-sdk-version", "27", UT]):  # läses bara av äldre system
        fel.append("signatur v2")
    finger = re.search(r"certificate SHA-256 digest: (\w+)", t)
    maste([BT / "zipalign.exe", "-c", "-P", "16", "4", UT])
    badge = maste([BT / "aapt2.exe", "dump", "badging", UT], vakta=False)
    if f"name='{PAKET}'" not in badge or "INTERNET" in badge:
        fel.append("manifestet")
    with zipfile.ZipFile(UT) as z:
        if z.testzip():
            fel.append("trasig zip")
        namn = set(z.namelist())
        for n in ("libgodot_android.so", "libc++_shared.so", "libopenxr_loader.so", "libgodotopenxrvendors.so", "libjaktkarna.so"):
            p = "lib/arm64-v8a/" + n
            if p not in namn:
                fel.append("saknar " + n)
                continue
            d = z.read(p)
            if d[:4] != b"\x7fELF" or struct.unpack_from("<H", d, 18)[0] != 183:
                fel.append(n + " är inte för arm64")
        lib = {n.rsplit("/", 1)[1]: z.read(n) for n in namn if n.startswith("lib/arm64-v8a/")}
        for n, s in elfkoll.saknas(lib, NDKLISTA):
            fel.append(f"{n} går inte att ladda: {s} finns inte i Android {MIN_SDK}")
        ingang = re.search(r'entry_symbol\s*=\s*"(\w+)"', z.read("assets/addons/jaktkarna/jaktkarna.gdextension").decode()).group(1)
        if ingang not in elfkoll.las(lib["libjaktkarna.so"])[1]:
            fel.append("jaktkärnans startfunktion saknas: " + ingang)
        text = b"".join(z.read(n) for n in ("assets/_cl_",) if n in namn)
        if b"--xr_mode_openxr" not in text:
            fel.append("startar inte i XR-läge")
        lista = z.read("assets/.godot/extension_list.cfg").decode()
        for e in ("res://addons/jaktkarna/jaktkarna.gdextension", "res://addons/godotopenxrvendors/plugin.gdextension"):
            if e not in lista:
                fel.append("tillägget laddas inte: " + e)
        for p in sorted((SPEL / "data").glob("*.dat")):  # varje datafil ska följa med, oförändrad
            n = "assets/data/" + p.name
            if n not in namn:
                fel.append("saknar " + n)
            elif z.read(n) != p.read_bytes():
                fel.append("gammal version av " + n)
        if "assets/LICENSER.txt" not in namn:
            fel.append("saknar licenserna")
        if any(n.startswith("assets/prov") for n in namn):
            fel.append("proven följde med")
        egna = ("Ldalvik/annotation/", "Ljava/lang/instrument/", "Lsun/misc/")  # finns i headsetet men inte i android.jar
        for f in dexkoll.saknas([z.read(n) for n in sorted(namn) if re.fullmatch(r"classes\d*\.dex", n)], ANDROID):
            if not f[2].startswith(egna):
                fel.append(f"{f[1]} saknas: {f[2]}")
        kravs = re.findall(r'plugin\.v2\.\w+" android:value="([\w.]+)"', (HAR / "android/AndroidManifest.xml").read_text(encoding="utf-8"))
        finns = b"".join(z.read(n) for n in namn if re.fullmatch(r"classes\d+\.dex", n))
        for k in kravs:
            if k.replace(".", "/").encode() not in finns:
                fel.append("tilläggets klass saknas: " + k)
        storst = sorted(z.infolist(), key=lambda i: -i.compress_size)[:9]
    print("\n".join(r for r in badge.splitlines() if r.startswith(("package", "minSdk", "target", "uses-perm", "uses-feature", "application:", "launch"))))
    print(f"{UT.name}: {UT.stat().st_size / 1e6:.1f} MB, {len(namn)} filer, nyckelns fingeravtryck {finger.group(1)[:16] if finger else '?'}…")
    for i in storst:
        print(f"   {i.compress_size / 1e6:6.1f} MB  {i.filename}")
    print("FEL: " + ", ".join(fel) if fel else "Allt som går att kontrollera utan headset stämmer.")
    return 1 if fel else 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    if "--kontrollera" not in sys.argv:
        ra = BYGGE / "ra.apk" if "--utan-export" in sys.argv else exportera()
        signera(packa(ra))
    sys.exit(kontrollera())
