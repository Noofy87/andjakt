"""Kontrollerar att all Java-kod i appen hittar det den anropar.

Utan Gradle är det ingen annan som märker om en klass eller metod saknas. Då skulle appen krascha först i headsetet. Här läses
dex-filerna direkt: varje klass, metod och fält som koden pekar på ska finnas i appen eller i Android.
"""
import struct
import sys
import zipfile


def _uleb(d, p):
    v = s = 0
    while True:
        b = d[p]
        p += 1
        v |= (b & 127) << s
        s += 7
        if b < 128:
            return v, p


class Dex:
    def __init__(self, d):
        assert d[:4] == b"dex\n", "inte en dex-fil"
        h = struct.unpack_from("<14I", d, 0x38 - 0)
        (sn, so, tn, to, pn, po, fn, fo, mn, mo, cn, co) = h[:12]
        text = []
        for i in range(sn):
            p = struct.unpack_from("<I", d, so + 4 * i)[0]
            _, p = _uleb(d, p)
            text.append(d[p:d.index(b"\0", p)].decode("utf-8", "replace"))
        self.typer = [text[i] for i in struct.unpack_from(f"<{tn}I", d, to)]
        proto = []
        for i in range(pn):
            _, ret, par = struct.unpack_from("<III", d, po + 12 * i)
            a = []
            if par:
                n = struct.unpack_from("<I", d, par)[0]
                a = [self.typer[k] for k in struct.unpack_from(f"<{n}H", d, par + 4)]
            proto.append(f"({''.join(a)}){self.typer[ret]}")
        self.metoder = []
        for i in range(mn):
            c, p, n = struct.unpack_from("<HHI", d, mo + 8 * i)
            self.metoder.append((self.typer[c], text[n] + proto[p]))
        self.falt = []
        for i in range(fn):
            c, t, n = struct.unpack_from("<HHI", d, fo + 8 * i)
            self.falt.append((self.typer[c], text[n] + ":" + self.typer[t]))
        self.klasser = {}
        for i in range(cn):
            c, acc, sup, inter, _, _, data, _ = struct.unpack_from("<8I", d, co + 32 * i)
            foraldrar = [] if sup == 0xFFFFFFFF else [self.typer[sup]]
            if inter:
                n = struct.unpack_from("<I", d, inter)[0]
                foraldrar += [self.typer[k] for k in struct.unpack_from(f"<{n}H", d, inter + 4)]
            egna = set()
            if data:
                p = data
                antal = []
                for _ in range(4):
                    v, p = _uleb(d, p)
                    antal.append(v)
                for k, lista in ((0, self.falt), (1, self.falt), (2, self.metoder), (3, self.metoder)):
                    j = 0
                    for _ in range(antal[k]):
                        v, p = _uleb(d, p)
                        j += v
                        _, p = _uleb(d, p)
                        if k > 1:
                            _, p = _uleb(d, p)
                        egna.add(lista[j][1])
            self.klasser[self.typer[c]] = (foraldrar, egna)


def saknas(dexar, android_jar):
    """Lista över klasser, metoder och fält som koden pekar på men som inte finns."""
    d = [Dex(x) for x in dexar]
    alla = {}
    for x in d:
        for k, v in x.klasser.items():
            alla.setdefault(k, v)
    with zipfile.ZipFile(android_jar) as z:
        android = {"L" + n[:-6] + ";" for n in z.namelist() if n.endswith(".class")}
    fel = []

    def har(k, vad, sett=()):
        if k not in alla:  # Android eller okänd: räknas som funnen om klassen finns i Android
            return k in android
        if vad in alla[k][1]:
            return True
        return any(har(f, vad) for f in alla[k][0])

    for nr, x in enumerate(d):
        for t in x.typer:
            t = t.lstrip("[")
            if t.startswith("L") and t not in alla and t not in android:
                fel.append((nr, "klass", t))
        for lista, vad in ((x.metoder, "metod"), (x.falt, "fält")):
            for k, namn in lista:
                if k in alla and not har(k, namn):
                    fel.append((nr, vad, k + "->" + namn))
    return fel


if __name__ == "__main__":  # python dexkoll.py app.apk android.jar
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    with zipfile.ZipFile(sys.argv[1]) as z:
        dex = [z.read(n) for n in sorted(z.namelist()) if n.startswith("classes") and n.endswith(".dex")]
    for f in saknas(dex, sys.argv[2]):
        print(*f)
