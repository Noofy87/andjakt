"""Kör tunga steg varsamt.

Datorn kan behövas till annat medan appen byggs. Allt tungt körs därför med lägsta prioritet, ett steg i taget. Finns en
tjänst på datorn som inte får störas läggs dess webbadress i filen ~/.andjakt/vakta.txt (eller i ANDJAKT_VAKTA). Då mäts
tjänstens svarstid hela tiden: svarar den långsamt fryses hela bygget (alla dess processer) och tinas när den mår bra igen.

Det går aldrig mer än ett tungt steg i taget, inte ens när flera skript är igång: varje steg väntar på sin tur. Ett långt
bygge i bakgrunden lämnar dessutom plats åt korta steg (fram=True) och ligger fruset medan de kör.
"""
import ctypes
import os
import subprocess
import sys
import threading
import time
import urllib.error
import urllib.request
from pathlib import Path

try:
    import psutil
except ImportError:  # vakten är valfri på andra datorer
    psutil = None

_ADRESS = Path.home() / ".andjakt" / "vakta.txt"
VAKTA = os.environ.get("ANDJAKT_VAKTA") or (_ADRESS.read_text(encoding="utf-8").strip() if _ADRESS.exists() else "")
MIN_LEDIGT_MB = 420
_BYGGE = Path(os.environ.get("ANDJAKT_BYGGE", Path.home() / ".andjakt" / "bygge"))
FRAM = _BYGGE / ".fram"  # vem som kör ett kort steg just nu
LANGT = _BYGGE / ".langt"  # vem som kör ett långt bygge just nu
IDLE = 0x00000040
UTAN_FONSTER = 0x08000000
_senast = [0.0]
_har_server = [None]


class _Minne(ctypes.Structure):
    _fields_ = [("dwLength", ctypes.c_ulong), ("dwMemoryLoad", ctypes.c_ulong)] + [
        (n, ctypes.c_ulonglong) for n in ("total", "ledigt", "vtot", "vledigt", "tot", "tled", "ext")]


def ledigt_mb():
    if sys.platform != "win32":
        return 1e6
    m = _Minne()
    m.dwLength = ctypes.sizeof(m)
    ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(m))
    return m.ledigt / 1048576


def svarstid(max_s=20.0):
    """Tjänstens svarstid i sekunder, eller None om den inte svarar. Vilket svar som helst duger."""
    if not VAKTA:
        return None
    t = time.time()
    try:
        with urllib.request.urlopen(VAKTA, timeout=max_s) as r:
            r.read(200)
    except urllib.error.HTTPError as e:
        e.close()
    except Exception:
        return None
    return time.time() - t


def _trad(pid):
    """Processen och alla dess barn."""
    try:
        p = psutil.Process(pid)
        return [p, *p.children(recursive=True)]
    except psutil.Error:
        return []


def _alla(pid, vad):
    for p in _trad(pid):
        try:
            getattr(p, vad)()
        except psutil.Error:
            pass


def _vakt(process, klar, logg):
    """Fryser bygget när tjänsten behöver datorn. Frågar sällan och väntar på svaret, så att vakten inte själv stör."""
    while not klar.wait(12):
        s = svarstid()
        if s is not None and s < 2.5:
            continue
        _alla(process.pid, "suspend")
        t = logg[2] = time.time()
        logg[0] += 1
        while not klar.wait(10):  # har den stannat helt startas den av sin egen vakt inom några minuter
            s = svarstid()
            if (s is not None and s < 1.5) or time.time() - t > 480:
                break
        logg[1] += time.time() - t
        logg[2] = 0.0
        _alla(process.pid, "resume")


def _upptagen(las):
    try:
        pid = int(las.read_text())
    except (OSError, ValueError):
        return False
    return pid != os.getpid() and psutil is not None and psutil.pid_exists(pid)


def _ta(las):
    while _upptagen(las):
        time.sleep(.5)
    las.parent.mkdir(parents=True, exist_ok=True)
    las.write_text(str(os.getpid()))


def _lamna_plats(process, klar):
    fryst = False
    while not klar.wait(.4):
        f = _upptagen(FRAM)
        if f != fryst:
            _alla(process.pid, "suspend" if f else "resume")
            fryst = f


def vanta(tyst=False, fram=False):
    """Pausar tills det finns minne och den vaktade tjänsten mår bra. Ger aldrig upp, men går vidare efter en stund."""
    while not fram and _upptagen(FRAM):
        time.sleep(.5)
    if _har_server[0] is None:
        _har_server[0] = svarstid(10) is not None
        _senast[0] = time.time()
    start = time.time()
    while ledigt_mb() < (260 if fram else MIN_LEDIGT_MB) and time.time() - start < (10 if fram else 30):
        time.sleep(1.0)
    if _har_server[0] and time.time() - _senast[0] > 45:
        s = svarstid()
        while (s is None or s > 2.5) and time.time() - start < 480:
            if not tyst:
                print(f"  paus: den vaktade tjänsten svarar långsamt ({'inget svar' if s is None else f'{s:.1f} s'})", flush=True)
            time.sleep(10)
            s = svarstid()
        _senast[0] = time.time()


def kor(kmd, cwd=None, env=None, vakta=True, tid=None, fram=False):
    """Kör ett kommando varsamt. fram = ett kort steg som långa byggen lämnar plats åt. Ger (felkod, text)."""
    las = None
    if (fram or vakta) and psutil and "ANDJAKT_I_TUR" not in os.environ:
        las = FRAM if fram else LANGT
        _ta(las)
        env = {**(env or os.environ), "ANDJAKT_I_TUR": "1"}  # det som startas härifrån ska inte vänta på oss
    if vakta:
        vanta(fram=fram)
    flaggor = (IDLE | UTAN_FONSTER) if sys.platform == "win32" else 0
    p = subprocess.Popen([str(k) for k in kmd], cwd=cwd, env=env, creationflags=flaggor, stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT)
    klar, logg, borjan = threading.Event(), [0, 0.0, 0.0], time.time()  # logg: antal pauser, sekunder, pågående paus sedan
    vakt = None
    if vakta and psutil and not fram:
        threading.Thread(target=_lamna_plats, args=(p, klar), daemon=True).start()
    if vakta and psutil and _har_server[0]:
        vakt = threading.Thread(target=_vakt, args=(p, klar, logg), daemon=True)
        vakt.start()
    try:
        while True:
            try:
                ut, _ = p.communicate(timeout=tid and 2)
                break
            except subprocess.TimeoutExpired:  # pauserna räknas inte
                if time.time() - borjan - logg[1] - (time.time() - logg[2] if logg[2] else 0) > tid:
                    _alla(p.pid, "kill")
                    ut, _ = p.communicate()
                    ut += "\n(tiden gick ut)".encode()
                    p.returncode = 124
                    break
    except BaseException:  # avbrutet: lämna inget kvar som kör
        _alla(p.pid, "kill")
        raise
    finally:
        klar.set()
        if vakt:
            vakt.join(1)
        if las:
            las.unlink(missing_ok=True)
    if logg[0]:
        print(f"  frös bygget {logg[0]} gånger ({logg[1]:.0f} s) åt den vaktade tjänsten", flush=True)
    return p.returncode, ut.decode("utf-8", "replace").strip()


if __name__ == "__main__":  # python varsam.py kommando …
    kod, text = kor(sys.argv[1:])
    print(text)
    sys.exit(kod)
