"""Hämtar bara Android-mallen ur Godots exportpaket (som annars är över 1 GB).

Paketet är en zip. Innehållsförteckningen ligger sist, så vi läser den först och sedan bara de filer vi behöver.
"""
import io
import os
import sys
import urllib.request
import zipfile
from pathlib import Path

VERSION = "4.8-stable"
URL = f"https://github.com/godotengine/godot-builds/releases/download/{VERSION}/Godot_v{VERSION}_export_templates.tpz"
VERKTYG = Path(os.environ.get("ANDJAKT_VERKTYG", Path.home() / ".andjakt" / "verktyg"))
UT = VERKTYG / "godot" / "editor_data" / "export_templates" / VERSION.replace("-", ".")
BIT = 4 << 20


class Fjarrfil(io.RawIOBase):
    """En fil på nätet som går att läsa bitvis."""

    def __init__(self, url):
        r = urllib.request.urlopen(urllib.request.Request(url, headers={"Range": "bytes=0-0", "User-Agent": "curl/8"}), timeout=60)
        self.url = r.geturl()
        self.langd = int(r.headers["Content-Range"].split("/")[1])
        self.pos = 0
        self.last = 0

    def seekable(self):
        return True

    def readable(self):
        return True

    def tell(self):
        return self.pos

    def seek(self, p, varifran=0):
        self.pos = p if varifran == 0 else (self.pos + p if varifran == 1 else self.langd + p)
        return self.pos

    def readinto(self, b):
        n = min(len(b), self.langd - self.pos)
        if n <= 0:
            return 0
        q = urllib.request.Request(self.url, headers={"Range": f"bytes={self.pos}-{self.pos + n - 1}", "User-Agent": "curl/8"})
        for forsok in range(4):
            try:
                d = urllib.request.urlopen(q, timeout=90).read()
                break
            except OSError:
                if forsok == 3:
                    raise
        b[:len(d)] = d
        self.pos += len(d)
        self.last += len(d)
        return len(d)


def main():
    UT.mkdir(parents=True, exist_ok=True)
    f = Fjarrfil(URL)
    print(f"paketet är {f.langd / 1e6:.0f} MB")
    with zipfile.ZipFile(io.BufferedReader(f, BIT)) as z:
        for i in z.infolist():
            if "android" in i.filename or i.filename.endswith("version.txt"):
                print(f"  {i.filename}  {i.file_size / 1e6:.1f} MB")
        for namn in ("version.txt", "android_release.apk"):
            mal = UT / namn
            i = z.getinfo("templates/" + namn)
            if mal.exists() and mal.stat().st_size == i.file_size:
                continue
            tmp = mal.with_suffix(".del")
            with z.open(i) as a, open(tmp, "wb") as b:  # zipfile kontrollerar kontrollsumman
                while bit := a.read(1 << 20):
                    b.write(bit)
            tmp.replace(mal)
            print("hämtad:", mal.name)
    print(f"läste {f.last / 1e6:.0f} MB från nätet")


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    main()
