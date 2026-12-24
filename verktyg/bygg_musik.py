"""Musiken: skriven för spelet och räknad fram ton för ton. Inga inspelningar, inga lånade melodier.

    python -I bygg_musik.py <mapp med källor> <repots mapp> [meny] [fri] [jinglar]

En polska i d-moll till menyn, en långsam visa till fri jakt och fem korta jinglar.
Instrument: nyckelharpa med resonanssträngar, cister, kontrabas, jakthorn, klockspel och en fot i golvet.
"""
import json
import sys
import time
from functools import lru_cache
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bygg_ljud as bl  # noqa: E402
from bygg_ljud import HZ, filt, mjukklipp  # noqa: E402

rng = np.random.default_rng(1658)
TONER = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}  # B = svenskt H


def hz(namn):
    """'Bb4' -> 466,16"""
    h = TONER[namn[0]] + namn.count("#") - namn[1:].count("b")
    return 440.0 * 2 ** ((h + 12 * (int(namn[-1]) + 1) - 69) / 12)


def kropp(f, toppar, botten=.25):
    """Instrumentets låda: några breda resonanser."""
    f = np.asarray(f, float)
    g = np.full_like(f, botten)
    for c, bredd, styrka in toppar:
        g += styrka / (1 + ((f - c) / (bredd * c)) ** 2)
    return g


CISTER = ((118, .35, .7), (235, .30, 1.0), (480, .35, .8), (1150, .5, .55), (2700, .5, .40))
HARPA = ((280, .22, .9), (470, .22, 1.0), (820, .30, .7), (1250, .30, .75), (2350, .35, .55), (3400, .35, .28))
BAS = ((72, .4, 1.0), (130, .4, .9), (300, .5, .4))


# ---------------------------------------------------------------- instrumenten

@lru_cache(maxsize=None)
def strang(f, sek, plats=.17, mjuk=1.0, fall=1.0, lada="cister", kor=True):
    """Knäppt sträng: deltonerna dör var för sig, de höga först. kor = dubbla strängar som svävar mot varandra."""
    top = {"cister": CISTER, "harpa": HARPA, "bas": BAS}[lada]
    n = int(sek * HZ)
    t = np.arange(n) / HZ
    y = np.zeros((n, 2))
    for k in range(1, 64):
        fk = f * k * np.sqrt(1 + 1.1e-4 * k * k)
        if fk > 11000:
            break
        a = np.sin(np.pi * k * plats) / k ** (.85 + .35 * mjuk) * float(kropp(fk, top)) * np.exp(-fk / (5200 / mjuk))
        r = (.55 + fk / 900 + (fk / 3300) ** 2) / fall
        m = min(n, int(9.5 / r * HZ))
        if abs(a) < 2e-4 or m < 32:
            continue
        e = a * np.exp(-r * t[:m])
        fas = rng.uniform(0, .6)
        v = 2 * np.pi * fk * t[:m]
        if kor:
            c = 2 ** (1.7 / 1200)
            y[:m, 0] += e * (np.sin(v * c + fas) + .55 * np.sin(v / c + fas * .7))
            y[:m, 1] += e * (np.sin(v / c + fas) + .55 * np.sin(v * c + fas * .7))
        else:
            s = e * np.sin(v + fas)
            y[:m, 0] += s
            y[:m, 1] += s
    # plektrumet
    m = int(.018 * HZ)
    kn = filt(rng.standard_normal(m) * np.exp(-np.arange(m) / HZ / .0035), lag=4200 / mjuk, hog=500) * .05
    y[:m] += kn[:, None]
    ramp = int(.0012 * HZ)
    y[:ramp] *= np.linspace(0, 1, ramp)[:, None]
    ut = int(.03 * HZ)
    y[-ut:] *= np.linspace(1, 0, ut)[:, None]
    return y


def drag(n, takt):
    """Långsamt slumpvis darr, som en hand."""
    m = max(4, int(n / HZ * takt) + 4)
    return np.interp(np.linspace(0, m - 1, n), np.arange(m), rng.standard_normal(m))


def harpa(f, sek, styrka=1.0, ny=True, svall=0.0, ljus=1.0, darr=0.0):
    """Stråkdrag på en nyckelharpa. ny = nytt drag med tydligt ansats, annars bunden till tonen före."""
    ut = .075
    n = int((sek + ut) * HZ)
    t = np.arange(n) / HZ
    an = .030 if ny else .014
    e = np.minimum(1, t / an) ** .8 * np.clip((sek + ut - t) / ut, 0, 1) ** 1.4
    e *= 1 + svall * np.sin(np.pi * np.clip(t / sek, 0, 1)) + .05 * drag(n, 9)
    if ny:
        e *= 1 + .28 * np.exp(-t / .05)
    # tonen dras in underifrån i början av draget
    c = (-14 * np.exp(-t / .022) if ny else 0) + 1.6 * drag(n, 7) + darr * np.sin(2 * np.pi * 5.3 * t) * np.clip((t - .18) / .25, 0, 1)
    v = 2 * np.pi * np.cumsum(f * 2 ** (c / 1200)) / HZ
    y = np.zeros(n)
    for k in range(1, 40):
        fk = f * k
        if fk > 9500:
            break
        a = 1 / k ** .92 * float(kropp(fk, HARPA, .18)) * np.exp(-fk / (4200 * ljus))
        ek = e ** (1 + .035 * k)  # svagare drag är mörkare
        y += a * ek * np.sin(k * v + 1.7 * k * k)
    y += filt(rng.standard_normal(n), lag=5200, hog=900) * e * (.020 + .05 * np.exp(-t / .03) * ny)
    y *= styrka
    y = np.stack([y, y], 1)
    # resonanssträngarna klingar med och hänger kvar
    r = strang(f, 2.4, plats=.31, mjuk=.9, fall=1.5, lada="harpa") * (.16 * styrka * (1.0 if ny else .6))
    o = strang(f * 2, 1.8, plats=.31, mjuk=.9, fall=1.4, lada="harpa") * (.05 * styrka)
    z = np.zeros((max(n, len(r)), 2))
    z[:n] += y
    z[:len(r)] += r
    z[:len(o)] += o
    return z


def horn(f, sek, styrka=1.0):
    """Jakthorn: ju starkare desto ljusare."""
    n = int((sek + .12) * HZ)
    t = np.arange(n) / HZ
    e = np.minimum(1, t / .045) * np.clip((sek + .12 - t) / .12, 0, 1) ** 1.3 * (.86 + .14 * np.exp(-t / .18))
    c = -35 * np.exp(-t / .018) + 1.2 * drag(n, 6)
    v = 2 * np.pi * np.cumsum(f * 2 ** (c / 1200)) / HZ
    y = np.zeros(n)
    for k in range(1, 26):
        if f * k > 8000:
            break
        a = 1.0 / (1 + (k / 4.2) ** 2.1) * float(kropp(f * k, ((620, .55, 1.0), (1300, .5, .6)), .35))
        y += a * e ** (1 + .22 * k) * np.sin(k * v + .4 * k)
    y += filt(rng.standard_normal(n), lag=2500, hog=300) * np.exp(-t / .02) * .10
    return np.stack([y, y], 1) * styrka * .75


@lru_cache(maxsize=None)
def spel(f, sek=1.6):
    """Klockspel."""
    y = bl.klocka(f, sek, .55, ((1, 1, 1), (2.76, .30, .45), (5.4, .13, .22), (8.93, .05, .12)))
    y = y * np.clip((sek - np.arange(len(y)) / HZ) / .1, 0, 1)
    return np.stack([y, y], 1)


@lru_cache(maxsize=None)
def fot():
    n = int(.32 * HZ)
    t = np.arange(n) / HZ
    f = 52 + 46 * np.exp(-t / .022)
    y = np.sin(2 * np.pi * np.cumsum(f) / HZ) * np.exp(-t / .075)
    y += filt(rng.standard_normal(n), lag=900, hog=120) * np.exp(-t / .020) * .30
    y *= np.minimum(1, t / .0015) * np.clip((.32 - t) / .05, 0, 1)
    return np.stack([y, y], 1)


# ---------------------------------------------------------------- rummet och blandningen

class Blandning:
    def __init__(self, sek):
        self.n = int(sek * HZ)
        self.torr = np.zeros((self.n + 6 * HZ, 2))
        self.vat = np.zeros((self.n + 6 * HZ, 2))

    def lagg(self, y, t, g=1.0, pan=0.0, rum=.3):
        i = int(round(t * HZ))
        if i < 0:
            i += self.n
        v, h = np.cos((pan + 1) * np.pi / 4) * 1.414, np.sin((pan + 1) * np.pi / 4) * 1.414
        z = y * np.array([v, h]) * g
        j = min(len(z), len(self.torr) - i)
        self.torr[i:i + j] += z[:j]
        self.vat[i:i + j] += z[:j] * rum

    def klar(self, slinga, rt=1.5):
        n = int(rt * 1.2 * HZ)
        t = np.arange(n) / HZ
        ir = np.zeros((n, 2))
        for lag_, hog_, r, g in ((400, None, rt * .9, .8), (2200, 400, rt, 1.0), (7000, 2200, rt * .55, .55)):
            ir += filt(rng.standard_normal((n, 2)), lag=lag_, hog=hog_) * (np.exp(-6.9 * t / r) * g)[:, None]
        ir *= np.minimum(1, t / .012)[:, None]
        for d, g in ((.011, .9), (.017, -.7), (.023, .6), (.031, -.5), (.041, .42)):  # väggarna
            ir[int(d * HZ), 0] += g * 9
            ir[int((d + .0013) * HZ), 1] += g * 8
        ir /= np.sqrt((ir ** 2).sum(0))
        m = len(self.vat) + n
        k = 1 << int(np.ceil(np.log2(m)))
        ek = np.fft.irfft(np.fft.rfft(self.vat, k, axis=0) * np.fft.rfft(ir, k, axis=0), k, axis=0)[:m]
        ek[:len(self.torr)] += self.torr
        y = filt(ek, hog=38, puckel=((250, .8, -1.5), (3200, .8, -1.0)))
        if not slinga:
            return y
        z = y[:self.n].copy()  # svansen läggs i början: slingan får ingen skarv
        rest = y[self.n:]
        while len(rest):
            z[:len(rest[:self.n])] += rest[:self.n]
            rest = rest[self.n:]
        return z


# ---------------------------------------------------------------- noterna

ACKORD = {"Dm": ("D3", "A3", "D4", "F4"), "F": ("F3", "C4", "F4", "A4"), "Gm": ("G3", "Bb3", "D4", "G4"), "A": ("A3", "C#4", "E4", "A4"), "A7": ("A3", "C#4", "G4", "A4"),
    "C": ("C3", "G3", "C4", "E4"), "Bb": ("Bb3", "D4", "F4", "Bb4"), "D": ("D3", "A3", "D4", "F#4"), "G": ("G3", "B3", "D4", "G4"), "Am": ("A3", "C4", "E4", "A4"), "E": ("E3", "B3", "E4", "G#4")}


def rad(s):
    """'D4:3 E4:1 | ...' -> [[(ton, sextondelar)]] per takt"""
    ut = []
    for takt in s.split("|"):
        l = [(a.split(":")[0], float(a.split(":")[1])) for a in takt.split()]
        assert sum(x for _, x in l) == 12, takt
        ut.append(l)
    return ut


POLSKA_A = rad("D4:3 E4:1 F4:2 A4:2 D5:4 | C5:2 Bb4:2 A4:4 F4:2 G4:2 | A4:3 Bb4:1 A4:2 G4:2 F4:2 E4:2 | F4:2 D4:2 E4:4 A3:4 |"
    "D4:3 E4:1 F4:2 A4:2 D5:4 | F5:2 E5:2 D5:2 C#5:2 D5:2 A4:2 | Bb4:2 D5:2 A4:2 F4:2 G4:2 E4:2 | D4:2 C#4:2 D4:8")
ACK_A = [("Dm", "Dm", "Dm"), ("C", "F", "F"), ("Dm", "Gm", "A"), ("Dm", "A", "A"), ("Dm", "Dm", "Dm"), ("Bb", "A", "Dm"), ("Gm", "Dm", "A7"), ("A7", "Dm", "Dm")]
POLSKA_B = rad("F4:2 A4:2 C5:4 D5:2 C5:2 | A4:2 C5:2 F5:4 E5:2 D5:2 | C5:3 D5:1 Bb4:2 A4:2 G4:2 A4:2 | Bb4:2 A4:2 G4:4 C5:4 |"
    "A4:3 Bb4:1 C5:2 A4:2 D5:4 | D5:2 F5:2 E5:2 D5:2 C#5:2 A4:2 | Bb4:2 A4:2 G#4:2 A4:2 F4:2 E4:2 | D4:2 F4:2 D4:8")
ACK_B = [("F", "F", "F"), ("F", "F", "Bb"), ("C", "Gm", "C"), ("Gm", "C", "C"), ("F", "F", "Bb"), ("Dm", "Bb", "A"), ("Gm", "E", "A7"), ("Dm", "Dm", "Dm")]
# andrastämman under B-delen
STAMMA_B = rad("A3:4 A4:4 F4:4 | F4:4 A4:4 G4:4 | E4:4 D4:4 E4:4 | D4:4 E4:4 E4:4 | F4:4 F4:4 F4:4 | F4:4 G4:4 E4:4 | D4:4 E4:4 C#4:4 | D4:12")


def polska():
    slag = 60 / 104
    ett = slag / 4
    takter = 32
    b = Blandning(takter * 3 * slag)
    # polskans gung: andra slaget kommer lite tidigt, första är längst
    gung = [0.0, 1.0 - .035, 2.0 - .012]

    def tid(takt, sext):
        s = int(sext // 4)
        g = gung[s] + (gung[s + 1] - gung[s] if s < 2 else 3.0 - gung[2]) * (sext % 4) / 4
        return (takt * 3 + g) * slag

    def melodi(start, noter, inst):
        for i, takt in enumerate(noter):
            p = 0.0
            for j, (ton, l) in enumerate(takt):
                t = tid(start + i, p) + rng.normal(0, .004)
                sek = l * ett
                tung = 1.0 if p == 0 else (.93 if p % 4 == 0 else .82)
                if "c" in inst:
                    b.lagg(strang(hz(ton), min(2.6, sek + 1.1)), t, .34 * tung * inst["c"], -.32, .30)
                if "h" in inst:
                    ny = p % 4 == 0 or l >= 3
                    b.lagg(harpa(hz(ton), sek, tung, ny, .12 if l >= 4 else 0, darr=3.5 if l >= 4 else 0), t, .40 * inst["h"], .22, .42)
                    if l >= 4 and p % 4 == 0 and j == 0 and i % 2 == 1:  # en liten drill i början
                        b.lagg(harpa(hz(ton) * 2 ** (2 / 12), .05, .5, False), t, .25 * inst["h"], .22, .42)
                p += l

    def komp(start, ack, styrka, bas, fotter):
        for i, tre in enumerate(ack):
            for s, a in enumerate(tre):
                toner = ACKORD[a]
                t = tid(start + i, s * 4)
                if bas and (s == 0 or (s == 2 and tre[2] != tre[1]) or (s == 2 and i % 2)):
                    r = hz(toner[0])
                    r = r / 2 if r > 100 else r
                    if s == 2 and tre[2] == tre[0]:
                        r = hz(toner[1]) / 2
                    b.lagg(strang(r, 1.5, .28, 2.6, .55, "bas", False), t, .62 * bas, 0, .10)
                if styrka:
                    vag = toner if s != 1 else toner[1:]
                    for k, q in enumerate(vag if s != 2 else reversed(vag)):
                        b.lagg(strang(hz(q), 1.6, .20, 1.4, .8), t + k * .013 + rng.normal(0, .002), .115 * styrka * (1.0 if s == 0 else .8), -.36, .25)
                if fotter and s != 1:
                    b.lagg(fot(), t, fotter * (.30 if s == 0 else .20), .05, .12)

    melodi(0, POLSKA_A, {"c": 1.6})
    komp(0, ACK_A, .85, .75, 0)
    melodi(8, POLSKA_A, {"h": 1.0})
    komp(8, ACK_A, 1.0, 1.0, .7)
    melodi(16, POLSKA_B, {"h": 1.0, "c": .55})
    komp(16, ACK_B, .95, 1.0, 1.0)
    melodi(24, POLSKA_B, {"h": 1.0})
    komp(24, ACK_B, 1.0, 1.0, 1.0)
    for i, takt in enumerate(STAMMA_B):
        p = 0
        for ton, l in takt:
            b.lagg(harpa(hz(ton), l * ett, .8, True, .15, .8, 3), tid(24 + i, p), .24, .55, .45)
            p += l
    return b.klar(True)


# En långsam visa, mest luft: harpan sjunger ibland, cistern plockar och en ton ligger kvar under.
VISA = [("A4", 0, 5), ("G4", 5, 1), ("F4", 6, 3), ("E4", 9, 3), ("D4", 12, 8), ("F4", 24, 3), ("G4", 27, 3), ("A4", 30, 5), ("C5", 35, 1), ("B4", 36, 4), ("G4", 40, 2), ("A4", 42, 7),
    ("D5", 54, 4), ("C5", 58, 2), ("A4", 60, 4), ("G4", 64, 2), ("F4", 66, 3), ("G4", 69, 2), ("E4", 71, 1), ("D4", 72, 9)]
VISA_ACK = ["Dm", "Dm", "C", "G", "Dm", "F", "G", "Am", "Dm", "Bb", "F", "C", "Dm", "Am", "Dm", "Dm"]


def visa():
    slag = 60 / 72
    takter = 16
    b = Blandning(takter * 6 * slag / 2)
    halv = slag / 2  # sex åttondelar i takten
    for ton, p, l in VISA:
        b.lagg(harpa(hz(ton), l * halv, .8, True, .35, .8, 5), p * halv, .34, .18, .75)
    for i, a in enumerate(VISA_ACK):
        t = [hz(x) for x in ACKORD[a]]
        for j, k in enumerate((0, 1, 2, 3, 2, 1)):
            if (i * 5 + j * 3) % 7 == 6 and j:
                continue  # luft
            b.lagg(strang(t[k], 3.0, .22, 1.3, 1.25), (i * 6 + j) * halv + rng.normal(0, .010), (.26 if j == 0 else .17), -.30, .55)
        b.lagg(strang(t[0] / 2 if t[0] > 100 else t[0], 3.0, .30, 2.6, 1.0, "bas", False), i * 6 * halv, .34, 0, .2)
    for i in range(0, takter, 4):  # liggande kvint
        for f, g in (("D3", .10), ("A3", .07)):
            b.lagg(harpa(hz(f), 24 * halv - .1, .7, False, .3, .55), i * 6 * halv, g, -.5 if f == "D3" else .5, .8)
    return b.klar(True, 2.6)


# ---------------------------------------------------------------- jinglarna

def jingel(sek, delar, rt=1.4):
    b = Blandning(sek)
    for y, t, g, pan, rum in delar:
        b.lagg(y, t, g, pan, rum)
    y = b.klar(False, rt)[:int(sek * HZ)]
    m = int(min(.5, sek * .3) * HZ)
    y[-m:] *= (np.cos(np.linspace(0, np.pi, m)) * .5 + .5)[:, None]
    return y


def slag(a, t, g=1.0, upp=.014, sek=2.0):
    return [(strang(hz(x), sek, .18, 1.0, 1.0), t + i * upp, .20 * g, -.3 + .2 * i, .35) for i, x in enumerate(ACKORD[a])]


def jinglar():
    h = lambda ton, t, l, g=1.0, p=.2: (harpa(hz(ton), l, 1.0, True, .1, darr=3), t, .40 * g, p, .45)  # noqa: E731
    o = lambda ton, t, l, g=1.0, p=0.0: (horn(hz(ton), l), t, .36 * g, p, .55)  # noqa: E731
    k = lambda ton, t, g=1.0, p=0.0: (spel(hz(ton)), t, .16 * g, p, .5)  # noqa: E731
    f = lambda t, g=1.0: (fot(), t, .5 * g, 0, .15)  # noqa: E731
    e = .150
    return {
        # hornet kallar till jakt
        "rundstart": jingel(2.4, [o("D4", 0, e * 1.7), o("A4", e * 2, e * .8), o("F#4", e * 3, e * .8), o("A4", e * 4, e * 1.7), o("D5", e * 6, e * 4.5), o("F#4", e * 6, e * 4.5, .6, .35),
            f(0), f(e * 4, .8), f(e * 6), *slag("D", 0), *slag("D", e * 6)], 1.9),
        # en liten uppgång på harpan
        "klar": jingel(2.6, [h("D4", 0, e), h("F#4", e, e), h("G4", e * 2, e), h("A4", e * 3, e), h("B4", e * 4, e * 1.5), h("A4", e * 5.5, e * .5), h("D5", e * 6, e * 5), h("F#4", e * 6, e * 5, .6, .5),
            f(0), f(e * 3, .7), f(e * 6), *slag("D", 0, .8), *slag("G", e * 4, .8), *slag("D", e * 6)]),
        "perfekt": jingel(4.2, [o("D4", 0, e * 1.6), o("F#4", e * 2, e * .8), o("A4", e * 3, e * .8), o("B4", e * 4, e * 1.7), o("A4", e * 6, e * 1.7), h("F#5", e * 8, e), h("E5", e * 9, e), h("D5", e * 10, e), h("E5", e * 11, e),
            o("D5", e * 12, e * 7), o("A4", e * 12, e * 7, .7, -.35), o("F#4", e * 12, e * 7, .7, .35), h("F#5", e * 12, e * 7, .8), f(0), f(e * 4), f(e * 8), f(e * 12, 1.2),
            *slag("D", 0), *slag("G", e * 4), *slag("A", e * 8), *slag("D", e * 12, 1.2), *[k(x, e * (12 + i * .75), 1.0, -.6 + .24 * i) for i, x in enumerate(("D6", "F#6", "A6", "D7", "A6", "D7"))]], 2.0),
        # harpan suckar
        "forlust": jingel(3.2, [h("A4", 0, e * 1.8), h("G#4", e * 2, e * 1.8), h("G4", e * 4, e * 1.8), h("E4", e * 6, e * 1.8, .9), h("F4", e * 8, e * .9, .9), h("E4", e * 9, e * .9, .9), h("D4", e * 10, e * 5.5, .9),
            f(0, .7), f(e * 4, .7), f(e * 10, .9), *slag("Dm", 0, .8), *slag("Gm", e * 4, .7), *slag("A7", e * 6, .7), *slag("Dm", e * 10, .9, .045)], 1.8),
        "guldand": jingel(2.4, [*[k(x, i * .062, 1.0, -.6 + .15 * i) for i, x in enumerate(("D5", "F#5", "A5", "C#6", "E6", "F#6", "A6", "C#7", "E7"))], h("A4", .50, .7, .5), h("C#5", .50, .7, .4, -.2)], 2.2),
    }


def main():
    t0 = time.time()
    vad = sys.argv[3:]  # bara några av dem: meny, fri, jinglar
    alla = {}
    if not vad or "meny" in vad:
        alla["meny"] = (polska(), -20.5, .30)
    if not vad or "fri" in vad:
        alla["fri"] = (visa(), -23.5, .30)
    if not vad or "jinglar" in vad:
        for n, y in jinglar().items():
            alla[n] = (y, -17.5 if n != "guldand" else -21, .35)
    import soundfile as sf
    mapp = bl.REPO / "ljud"
    matt = {}
    for n, (y, db, kval) in alla.items():
        assert np.isfinite(y).all(), n
        y = y * (10 ** (db / 20) / np.sqrt((y ** 2).mean()))
        y = mjukklipp(y, .92)
        fil = mapp / f"{n}.ogg"
        with sf.SoundFile(str(fil), "w", HZ, 2, format="OGG", subtype="VORBIS", compression_level=1 - kval) as f:
            for i in range(0, len(y), 24000):
                f.write(y[i:i + 24000].astype(np.float32))
        S = np.abs(np.fft.rfft(y.mean(1))) ** 2
        fr = np.fft.rfftfreq(len(y), 1 / HZ)
        matt[n] = {"sek": round(len(y) / HZ, 2), "topp": round(float(np.abs(y).max()), 3), "tyngdpunkt": int((S * fr).sum() / S.sum()), "kB": fil.stat().st_size // 1000}
        print(f"  {n:10s} {json.dumps(matt[n])}", flush=True)
    print(f"  {time.time() - t0:.0f} s")
    bl.packa()


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main()
