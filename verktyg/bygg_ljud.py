"""Bygger spelets ljud ur CC0-inspelningar: klipper bort tystnaden i början, lagar 48 kHz wav och räknar fram öronfiltren.

    python -I bygg_ljud.py <mapp med källor> <repots mapp>

Källor (se LICENSES.md): bsb/ljud/*.aiff (BigSoundBank) och oga/uppackat (The Free Firearm Sound Library).
Resultat: ljud/*.wav (att lyssna på) och spel/data/ljud.dat + oron.dat (det appen läser).
"""
import json
import struct
import sys
from pathlib import Path

import numpy as np
import soundfile as sf

HZ = 48000
KALLA = Path(sys.argv[1])
REPO = Path(sys.argv[2])
BSB = KALLA / "bsb" / "ljud"
VAPEN = KALLA / "oga" / "uppackat" / "Prepared SFX Library"
rng = np.random.default_rng(1985)
KLIPP = {}  # namn -> (data, kanaler)


# ---------------------------------------------------------------- verktyg

def las(fil, fran, langd, stereo=False):
    with sf.SoundFile(str(fil)) as f:
        h = f.samplerate
        f.seek(max(0, int(fran * h)))
        x = f.read(int(langd * h), dtype="float32", always_2d=True)
    x = x.astype(np.float64)
    if not stereo:
        x = x.mean(1, keepdims=True)
    elif x.shape[1] == 1:
        x = np.repeat(x, 2, 1)
    if h != HZ:
        x = omsampla(x, HZ / h)
    return x if stereo else x[:, 0]


def omsampla(x, k):
    """Byter takt med Fourier. k > 1 ger fler prov (långsammare och lägre ton om takten hålls)."""
    en = x.ndim == 1
    x = x[:, None] if en else x
    n = len(x)
    m = int(round(n * k))
    X = np.fft.rfft(x, axis=0)
    Y = np.zeros((m // 2 + 1, x.shape[1]), complex)
    j = min(len(X), len(Y))
    Y[:j] = X[:j]
    y = np.fft.irfft(Y, m, axis=0) * (m / n)
    return y[:, 0] if en else y


def ton(x, k):
    """Höjer tonen k gånger (och kortar ljudet lika mycket)."""
    return omsampla(x, 1 / k)


def filt(x, lag=None, hog=None, puckel=()):
    """Mjukt filter i frekvensled. lag/hog = gränser i Hz, puckel = [(Hz, oktaver, dB)]."""
    en = x.ndim == 1
    x = x[:, None] if en else x
    n = len(x) + 4096
    X = np.fft.rfft(x, n, axis=0)
    f = np.maximum(np.fft.rfftfreq(n, 1 / HZ), 1)
    g = np.ones_like(f)
    if hog:  # släpp igenom över
        g *= 1 / np.sqrt(1 + (hog / f) ** 4)
    if lag:  # släpp igenom under
        g *= 1 / np.sqrt(1 + (f / lag) ** 4)
    for c, o, db in puckel:
        g *= 10 ** (db / 20 * np.exp(-.5 * (np.log2(f / c) / o) ** 2))
    y = np.fft.irfft(X * g[:, None], n, axis=0)[:len(x)]
    return y[:, 0] if en else y


def borja(x, del_=.03, fore=12):
    """Klipper så att ljudet börjar direkt."""
    e = np.abs(x if x.ndim == 1 else x.mean(1))
    i = int(np.argmax(e > e.max() * del_))
    i = max(0, i - fore)
    x = x[i:].copy()
    n = min(fore, len(x))
    ramp = np.linspace(0, 1, n)
    x[:n] = (x[:n].T * ramp).T
    return x


def sluta(x, sek):
    n = min(len(x), max(8, int(sek * HZ)))
    x = x.copy()
    x[-n:] = (x[-n:].T * (np.cos(np.linspace(0, np.pi, n)) * .5 + .5)).T
    return x


def topp(x, v):
    return x * (v / max(1e-9, np.abs(x).max()))


def niva(x, db, tak=.95):
    r = np.sqrt((x ** 2).mean())
    x = x * (10 ** (db / 20) / max(r, 1e-9))
    return mjukklipp(x, tak)


def mjukklipp(x, tak=.98):
    a = np.abs(x)
    k = tak * .72
    y = np.where(a <= k, a, k + (tak - k) * np.tanh((a - k) / (tak - k)))
    return np.sign(x) * y


def hull(x, attack, fall):
    n = len(x)
    t = np.arange(n) / HZ
    e = np.minimum(1, t / max(attack, 1e-5)) * np.exp(-t / fall)
    return (x.T * e).T


def lagg(*delar):
    """Lägger ljud ovanpå varandra: (ljud, start i sekunder, styrka)."""
    n = max(int(s * HZ) + len(x) for x, s, _ in delar)
    st = any(x.ndim == 2 for x, _, _ in delar)
    y = np.zeros((n, 2) if st else n)
    for x, s, g in delar:
        i = int(s * HZ)
        if st and x.ndim == 1:
            x = np.repeat(x[:, None], 2, 1)
        y[i:i + len(x)] += x * g
    return y


def brus(sek):
    return rng.standard_normal(int(sek * HZ))


def sinus(f, sek, fas=0):
    """f = tal eller kurva."""
    n = int(sek * HZ)
    f = np.broadcast_to(np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(f)), f) if np.ndim(f) else f, n)
    return np.sin(2 * np.pi * np.cumsum(f) / HZ + fas)


def ut(namn, x, kvalitet=None):
    assert np.isfinite(x).all(), namn
    KLIPP[namn] = (np.clip(x, -1, 1).astype(np.float32), kvalitet)


def lugnt(fil, sek, hopp=1.0, hog=60):
    """Den jämnaste biten av en lång inspelning, som en slinga utan skarv."""
    with sf.SoundFile(str(fil)) as f:
        h = f.samplerate
        w = h // 20
        e = np.array([np.sqrt((b.mean(1) ** 2).mean()) for b in f.blocks(w, dtype="float32", always_2d=True) if len(b) == w][:20 * 240]) + 1e-7
    over = 1.5
    n = int((sek + over) * 20)
    a = 0
    if len(e) > n + 12:
        bast = None
        for i in range(10, len(e) - n, max(1, int(hopp * 20))):
            d = np.log(e[i:i + n])
            p = np.percentile(d, 99.5) - np.median(d) + 2 * abs(d[:n // 3].mean() - d[-n // 3:].mean())
            if bast is None or p < bast[0]:
                bast = (p, i)
        a = bast[1]
    else:
        over = min(over, max(.5, len(e) / 20 - sek))
        n = min(n, len(e))
    y = filt(las(fil, a / 20, n / 20, True), hog=hog)
    k = int(over * HZ)
    r = np.linspace(0, np.pi / 2, k)[:, None]
    y[:k] = y[:k] * np.sin(r) + y[-k:] * np.cos(r)
    return y[:-k]


# ---------------------------------------------------------------- vapnen

def skotten():
    def ett(fil, t, sek, hojd, dunk, dunkf, tak, eko=False):
        x = las(VAPEN / fil, t - .06, sek + .1, True)
        x = borja(x, .06, 10)[:int(sek * HZ)]
        x = topp(filt(x, hog=55), 1)
        x = ton(x, hojd) if hojd != 1 else x
        n = len(x)
        t_ = np.arange(n) / HZ
        # Inspelningens smäll är kort. Kroppen lyfts så att den känns i små högtalare, svansen är skogens sak.
        kropp = 1 + 1.6 * np.exp(-((t_ - .012) / .018) ** 2) + .9 * np.exp(-((t_ - .05) / .04) ** 2)
        x = np.tanh((x.T * kropp).T * 2.1)
        d = hull(np.tanh(1.8 * sinus([dunkf * 2.1, dunkf * 1.15, dunkf, dunkf * .9], .30)), .0012, .055)
        knack = hull(filt(brus(.02), hog=2500), .00008, .0016)
        y = lagg((x, 0, 1), (d, 0, dunk), (knack, 0, .35))
        y = y[:n]
        sv = np.exp(-np.maximum(0, t_ - .10) / .16)
        y = (y.T * sv).T
        return sluta(mjukklipp(topp(y, 1.35), tak), .08)

    ut("pistol_1", ett("Bersa/F_47P.wav", .32, .55, 1.0, .75, 120, .97))
    ut("pistol_2", ett("Bersa/F_47P.wav", 4.40, .55, 1.0, .75, 118, .97))
    ut("pistol_3", ett("1911/A_42P.wav", .94, .55, 1.06, .75, 122, .97))
    ut("hagel_1", ett("Mossberg/N_30P.wav", 1.68, .80, .96, 1.05, 82, .985))
    ut("hagel_2", ett("Mossberg/N_30P.wav", 4.96, .80, .96, 1.05, 80, .985))
    ut("hagel_3", ett("Nova/O_21P.wav", .42, .80, .97, 1.05, 84, .985))
    # Det skogen svarar med: bara mullret, utan den vassa fronten
    for namn, fil, t, l in (("pistol_eko", "Bersa/F_41P.wav", .42, 2600), ("hagel_eko", "Nova/O_17P.wav", .68, 1700)):
        x = borja(las(VAPEN / fil, t - .05, .5), .06)
        ut(namn, sluta(topp(filt(x, lag=l, hog=90), .9), .2))

    ut("tomklick", sluta(topp(borja(las(BSB / "1994.aiff", 0, .3), .05), .55), .03))
    a, b = las(BSB / "1985.aiff", .05, .32), las(BSB / "1989.aiff", .17, .26)
    ut("oppna", sluta(topp(lagg((borja(a, .06), 0, .9), (ton(borja(b, .06), .82), .035, .8)), .62), .05))
    c = las(BSB / "1988.aiff", .31, .14)
    e = las(BSB / "1991.aiff", .45, .16)
    duns = hull(sinus([210, 150, 120], .12), .0006, .022)
    ut("stang", sluta(topp(lagg((borja(e, .06), 0, 1), (ton(borja(c, .06), .8), .006, .7), (duns, .001, .55)), .85), .04))
    for i, (f, t, k) in enumerate((("1990", .36, .95), ("1988", .32, .88), ("1990", .36, 1.04))):
        ut(f"patron_{i + 1}", sluta(topp(lagg((ton(borja(las(BSB / f"{f}.aiff", t, .13), .08), k), 0, 1), (duns[:3000], 0, .3)), .5), .03))
    for i, (f, l) in enumerate((("1355", .5), ("1358", .7), ("1360", .6), ("1356", .42))):
        ut(f"hylsa_{i + 1}", sluta(topp(borja(las(BSB / f"{f}.aiff", 0, l + .08), .06), .5), .1))
    for i, f in enumerate((820, 760, 890)):  # tom plasthylsa mot trä: ihålig och kort
        x = np.zeros(int(.34 * HZ))
        for s, g in ((0, 1), (.085, .5), (.145, .3), (.186, .18), (.215, .1)):
            y = hull(sinus(f * (1 + .1 * s), .06) + .6 * sinus(f * 2.31, .06) + .35 * filt(brus(.06), lag=4200, hog=700), .0003, .010 + .004 * g)
            j = int(s * HZ)
            x[j:j + len(y)] += y * g
        ut(f"plasthylsa_{i + 1}", sluta(topp(x, .42), .03))
    ut("grepp", sluta(topp(hull(filt(brus(.09), lag=1400, hog=160), .0015, .016), .35), .02))

    # Jaktvapnen. Slumpen läggs tillbaka efteråt, så att de andra ljuden blir precis som förut.
    slump = rng.bit_generator.state
    metall = lagg((ton(borja(c, .06), 1.18), 0, 1), (ton(borja(e, .06), 1.12), .030, .8), (duns, .030, .35))
    ut("slutstycke", sluta(topp(metall, .8), .04))
    for i, (f, t) in enumerate((("Model 12/K_17P", .90), ("Model 12/K_17P", 7.04), ("Model 12/K_22P", .83))):  # bockbössan: ljusare, torrare
        ut(f"bock_{i + 1}", ett(f"{f}.wav", t, .80, 1.05, .95, 88, .985))
    for i, t in enumerate((.78, 4.56, 7.94)):  # sida vid sida: djupast av dem
        ut(f"sida_{i + 1}", ett("Mossberg/N_26P.wav", t, .80, .88, 1.2, 74, .985))
    for i, (f, t) in enumerate((("Nova/O_17P", .68), ("Nova/O_17P", 3.70), ("Nova/O_21P", 3.45))):  # halvautomaten: slutstycket går i skottet
        x = ett(f"{f}.wav", t, .80, 1.03, .90, 90, .97)
        ut(f"auto_{i + 1}", mjukklipp(lagg((x, 0, 1), (topp(metall, 1), .045, .20))[:len(x)], .985))
    rng.bit_generator.state = slump


# ---------------------------------------------------------------- fåglar, hund och träffar

def djuren():
    for i, (t, l, k) in enumerate(((.34, .36, 1.), (.76, .37, 1.), (1.21, .56, 1.), (1.85, .27, 1.), (18.26, .60, .98), (19.40, .38, 1.02), (19.86, .38, 1.0))):
        ut(f"kvack_{i + 1}", sluta(topp(filt(borja(las(BSB / "0276.aiff", t, l), .06), hog=250), .8), .05))
    k1, k2, k3 = (KLIPP[f"kvack_{i}"][0].astype(float) for i in (1, 2, 5))
    # Flyr: en fallande serie som låter som ett gott skratt
    ut("hanskratt", sluta(topp(lagg((k3, 0, 1), (ton(k1, 1.02), .42, .9), (ton(k2, .98), .66, .8), (ton(k1, .94), .88, .7), (ton(k2, .90), 1.08, .55), (ton(k1, .86), 1.27, .42)), .8), .08))
    # Krickan visslar kort och klart, knipan knarrar
    for i, f in enumerate((2950, 3120, 2860)):
        x = np.zeros(int(.34 * HZ))
        for s, g in ((0, .8), (.12, 1.)):
            l = .085
            n = int(l * HZ)
            am = .55 + .45 * np.sin(2 * np.pi * 62 * np.arange(n) / HZ)
            y = (sinus([f * .93, f * 1.04, f], l) + .22 * sinus([f * 1.86, f * 2.08, f * 2], l)) * am * np.sin(np.linspace(0, np.pi, n)) ** .6
            j = int(s * HZ)
            x[j:j + n] += y * g
        ut(f"kricka_{i + 1}", sluta(topp(x, .55), .01))
    for i, f in enumerate((1.34, 1.42, 1.27)):
        n = int(.30 * HZ)
        am = np.clip(np.sin(2 * np.pi * 27 * np.arange(n) / HZ), 0, 1) ** .5
        y = ton(k3, f)
        y = np.pad(y, (0, max(0, n - len(y))))[:n]
        ut(f"knipa_{i + 1}", sluta(topp(filt(y * (.35 + .65 * am), hog=500), .65), .04))
    # Ett vingslag i taget, så att takten kan följa vingarna
    for i, t in enumerate((6.20, 6.39, 6.59, 6.79, 7.00)):
        x = borja(las(BSB / "0476.aiff", t - .02, .17), .08)
        x = ton(filt(x, lag=5200, hog=70, puckel=((170, .8, 6),)), .82)
        ut(f"vinge_{i + 1}", sluta(topp(hull(x, .003, .07), .8), .05))
    for i, (f, t, l) in enumerate((("2892", .27, .78), ("2894", .26, .74), ("0840", .125, .5), ("2891", .44, .7))):
        ut(f"lyft_{i + 1}", sluta(topp(filt(borja(las(BSB / f"{f}.aiff", t, l), .05), lag=7000, hog=90), .9), .12))
    n = int(.16 * HZ)  # knipans vingar visslar
    v = filt(brus(.16), puckel=((2100, .06, 34), (3150, .05, 22))) * np.sin(np.linspace(0, np.pi, n)) ** 1.5
    ut("vingvissel", topp(filt(v, hog=1200, lag=5000), .3))

    # Träff: en dov duns och en puff av fjädrar
    fj = las(BSB / "0206.aiff", 7.32, .5)
    for i, (f, s) in enumerate(((150, 0.), (138, .12), (165, .25))):
        d = hull(sinus([f * 1.6, f, f * .8], .12), .0008, .028)
        p = hull(filt(brus(.22), lag=3800, hog=350), .001, .045)
        ut(f"traff_{i + 1}", sluta(topp(lagg((d, 0, 1.), (p, 0, .55), (topp(filt(fj[int(s * HZ):], hog=300), 1), .01, .5)), .9), .15))
    for i, (f, t, l) in enumerate((("1643", .06, .5), ("1644", .07, .5), ("1645", .13, .7), ("1646", .01, .6), ("1647", .03, .6))):
        ut(f"kross_{i + 1}", sluta(topp(filt(borja(las(BSB / f"{f}.aiff", t, l), .05), hog=200), .95), .12))
    for i, (f, t, l) in enumerate((("1519", .14, .7), ("1520", .11, .75), ("1521", .13, 1.1))):
        ut(f"plask_{i + 1}", sluta(topp(borja(las(BSB / f"{f}.aiff", t, l), .05), .95), .3))
    for i, (f, l) in enumerate((("1529", .5), ("1531", .5), ("1533", .7), ("1534", .6), ("1532", .9))):
        ut(f"droppe_{i + 1}", sluta(topp(borja(las(BSB / f"{f}.aiff", 0, l + .1), .06), .7), .15))
    for i, (f, l) in enumerate((("1811", .9), ("1812", .95), ("1813", .75), ("1814", 1.1))):
        ut(f"vass_{i + 1}", sluta(topp(filt(borja(las(BSB / f"{f}.aiff", .1, l + .4), .06), lag=9000), .6), .2))
    for i, f in enumerate((95, 110)):
        x = lagg((hull(sinus([f * 1.5, f, f * .8], .14), .001, .035), 0, 1), (hull(filt(brus(.25), lag=2400, hog=120), .001, .05), 0, .7))
        ut(f"mark_{i + 1}", sluta(topp(x, .7), .08))
    for i, t in enumerate((.90, 4.86, 11.89)):
        w = borja(las(BSB / "0466.aiff", t - .01, .10), .08)
        ut(f"tra_{i + 1}", sluta(topp(lagg((ton(w, .62), 0, 1), (hull(sinus([240, 170], .08), .0005, .016), 0, .8)), .75), .04))
    ut("sus", sluta(topp(las(BSB / "1800.aiff", .30, .11), .5), .04))

    # Hunden
    for i, (f, t, l) in enumerate((("2353", .04, .2), ("2353", 1.58, .22), ("2353", 2.05, .22), ("2354", 2.48, .24), ("2353", 7.73, .2))):
        ut(f"skall_{i + 1}", sluta(topp(filt(borja(las(BSB / f"{f}.aiff", t, l), .05), hog=140), .9), .06))
    for i, (f, t, l) in enumerate((("0784", .07, .24), ("0784", 3.21, .28), ("0784", 6.73, .28), ("1095", 2.77, .23), ("1095", 13.08, .22))):
        ut(f"sniff_{i + 1}", sluta(topp(filt(borja(las(BSB / f"{f}.aiff", t, l), .05), hog=300), .5), .05))
    pust = [borja(las(BSB / "2354.aiff", t, l), .05) for t, l in ((.04, .16), (1.78, .16), (2.84, .17))]
    x, tid = [], 0.
    for i in range(7):  # skrockar: korta väsande hostningar som faller i ton
        p = filt(ton(pust[i % 3], 1.42 - .055 * i), lag=3600, hog=380)
        p = p * hull(np.ones(len(p)), .008, .05)
        v = hull(filt(brus(.09), lag=5200, hog=900), .012, .025)
        x += [(topp(p, 1), tid, .8 - .06 * i), (topp(v, 1), tid + .01, .30 - .02 * i)]
        tid += .118 + .006 * i
    ut("skrock", sluta(topp(lagg(*x), .75), .06))
    ut("gasp", sluta(topp(filt(ton(las(BSB / "2450.aiff", .12, 1.4), 1.32), hog=300), .45), .3))
    ut("yla", sluta(topp(filt(las(BSB / "2451.aiff", .10, 2.1), hog=150), .7), .3))
    ut("gny", sluta(topp(filt(ton(las(BSB / "2450.aiff", .55, .8), 1.75), hog=450), .38), .2))
    ut("morr", sluta(topp(las(BSB / "1060.aiff", .32, .42), .5), .1))
    fl = las(BSB / "1547.aiff", 3.0, 5.4)
    k = int(.25 * HZ)
    r = np.linspace(0, np.pi / 2, k)
    fl[:k] = fl[:k] * np.sin(r) + fl[-k:] * np.cos(r)
    ut("flas", topp(filt(fl[:-k], hog=250), .45))
    n = int(1.1 * HZ)  # skakar av sig vattnet
    t = np.arange(n) / HZ
    sk = filt(brus(1.1), lag=6500, hog=500) * (.12 + np.clip(np.sin(2 * np.pi * 16.5 * t), 0, 1) ** 3) * np.sin(np.linspace(0, np.pi, n)) ** .5
    ut("skaka", topp(sk, .6))
    for i, (f, t, l) in enumerate((("1253", .64, .22), ("1253", 5.79, .3), ("1253", 9.81, .3), ("1253", 8.01, .22))):
        ut(f"tass_gras_{i + 1}", sluta(topp(filt(ton(borja(las(BSB / f"{f}.aiff", t, l), .08), 1.1), lag=8000), .4), .08))
    for i, t in enumerate((7.69, 10.50, 11.45, 13.28)):
        ut(f"tass_tra_{i + 1}", sluta(topp(filt(ton(borja(las(BSB / "1515.aiff", t, .12), .1), 1.25), hog=120), .4), .04))
    for i, t in enumerate((.95, 2.35, 4.89)):
        ut(f"vada_{i + 1}", sluta(topp(ton(borja(las(BSB / ("1530.aiff", "1532.aiff", "1534.aiff")[i], 0, .55), .05), 1.12), .45), .2))
    for i, (f, t) in enumerate((("1763", None), ("1764", None))):  # kattugglan i skogen
        p = BSB / f"{f}.aiff"
        x = las(p, 0, 9)
        ut(f"uggla_{i + 1}", sluta(topp(filt(borja(x, .15), hog=200, lag=2500), .5), .5))


# ---------------------------------------------------------------- tavlor, meny och miljö

def klocka(f, sek, fall, andel=((1, 1, 1), (2.76, .5, .6), (5.4, .28, .35), (8.93, .14, .2))):
    n = int(sek * HZ)
    t = np.arange(n) / HZ
    x = sum(a * np.sin(2 * np.pi * f * k * t) * np.exp(-t / (fall * d)) for k, a, d in andel)
    return x * np.minimum(1, t / .0006)


def tavlor():
    burk = borja(las(BSB / "0246.aiff", .43, .45), .06)
    for i, f in enumerate((1318.5, 1480, 1661.2)):  # stålplåt
        ut(f"plat_{i + 1}", sluta(topp(lagg((klocka(f, .7, .22, ((1, 1, 1), (1.51, .6, .7), (2.43, .5, .5), (3.77, .3, .3), (5.2, .2, .2))), 0, .8), (hull(filt(brus(.02), hog=1800), .0001, .003), 0, .8)), .8), .2))
    ut("burk", sluta(topp(burk, .7), .1))
    ut("prick", sluta(topp(borja(las(BSB / "2531.aiff", .14, 1.0), .05), .55), .5))
    ut("ringklocka", sluta(topp(borja(las(BSB / "1926.aiff", .02, 1.75), .05), .6), .5))
    ut("valj", sluta(topp(lagg((klocka(784, .5, .16), 0, 1), (klocka(1174.7, .6, .18), .07, .9)), .5), .1))
    ut("backa", sluta(topp(lagg((klocka(784, .4, .13), 0, 1), (klocka(587.3, .5, .15), .07, .9)), .45), .1))
    ut("tick", sluta(topp(klocka(1568, .12, .03), .3), .02))
    for i, f in enumerate((587.3, 698.5, 784, 880, 1046.5, 1174.7, 1396.9, 1568)):  # combon klättrar på skalan
        ut(f"combo_{i + 1}", sluta(topp(klocka(f, .5, .14, ((1, 1, 1), (2, .5, .7), (3.01, .3, .5), (6.2, .12, .2))), .42), .1))
    # Duvkastaren: fjäder, arm och sus
    fj = sinus([95, 140, 120], .22) * np.exp(-np.arange(int(.22 * HZ)) / HZ / .05)
    ra = hull(filt(brus(.20), lag=3000, hog=250), .004, .05)
    ut("kastare", sluta(topp(lagg((topp(borja(las(BSB / "1989.aiff", .19, .2), .05), 1), 0, .8), (np.tanh(fj * 2), 0, .7), (ra, .01, .5)), .8), .06))
    ut("lucka", sluta(topp(lagg((topp(filt(las(BSB / "1845.aiff", 4.06, .3), lag=3500), 1), 0, 1), (topp(borja(las(BSB / "1991.aiff", .45, .16), .05), 1), .25, .4)), .7), .1))
    ut("steg_brygga", sluta(topp(borja(las(BSB / "1845.aiff", 4.70, .3), .06), .5), .1))
    ut("kvist", sluta(topp(borja(las(BSB / "1300.aiff", .16, .12), .1), .5), .04))


def miljon():
    def badd(namn, lager, sek, db):
        y = 0
        for f, g, h in lager:
            x = lugnt(BSB / f"{f}.aiff", sek, hog=h)
            y = y + x[:int(sek * HZ)] / np.sqrt((x ** 2).mean()) * g
        ut(namn, niva(y, db, .7), .35)

    badd("gryning", (("0999", 1., 180), ("0265", .28, 90)), 40, -29)
    badd("dag", (("0905", 1., 140), ("0908", .30, 140)), 40, -30)
    badd("solnedgang", (("1859", .8, 180), ("0997", .7, 200), ("0265", .25, 90)), 40, -29)
    badd("host", (("0904", 1., 110), ("0908", .45, 140)), 40, -29)
    for namn, f, sek, db, h in (("vagor", "0265", 14, -26, 90), ("vassbrus", "0908", 14, -27, 200)):
        ut(namn, niva(lugnt(BSB / f"{f}.aiff", sek, hog=h).mean(1), db, .8), .3)


# ---------------------------------------------------------------- öronen

def oron():
    """Ljudets väg till varje öra från alla håll.

    Huvudet är en styv kula (exakt lösning med klotfunktioner, efter Duda och Martens 1998), öronmusslan en enkel modell med
    höjdberoende dalar och Blauerts riktningsband. Allt jämnas ut så att medelvärdet över alla håll är neutralt.
    """
    a, c, N = .0875, 343., 1024
    f = np.fft.rfftfreq(N, 1 / HZ)
    vink = np.radians(np.arange(0, 181, 2.5))
    H = np.ones((len(vink), len(f)))
    x = np.cos(vink)
    for i, fr in enumerate(f):
        mu = 2 * np.pi * max(fr, 20.) * a / c
        M = int(1.4 * mu + 14)
        h0 = np.exp(1j * mu) / (1j * mu)
        h1 = h0 * (1 / mu - 1j)
        p0, p1 = np.ones_like(x), x.copy()
        S = np.zeros(len(x), complex)
        hm, hn = h0, h1
        for m in range(M + 1):
            dh = m / mu * hm - hn
            S += (2 * m + 1) * (-1j) ** m * p0 / dh
            hm, hn = hn, (2 * m + 3) / mu * hn - hm
            p0, p1 = p1, ((2 * m + 3) * x * p1 - (m + 1) * p0) / (m + 2)
        H[:, i] = np.abs(S) / mu ** 2
    lf = np.log2(np.maximum(f, 40) / 1000)
    EL, AZ, L = 25, 72, 72
    el = np.radians(-90 + 7.5 * np.arange(EL))
    az = np.radians(5. * np.arange(AZ))
    G = np.zeros((EL, AZ, 2, len(f)))
    TAU = np.zeros((EL, AZ, 2))

    def puckel(c_, s, db):
        return db * np.exp(-.5 * ((lf - np.log2(c_ / 1000)) / s) ** 2)

    for e in range(EL):
        for z in range(AZ):
            d = np.array([np.sin(az[z]) * np.cos(el[e]), np.sin(el[e]), np.cos(az[z]) * np.cos(el[e])])  # höger, upp, fram
            for o in range(2):
                s = 1 if o else -1
                ora = np.array([s * np.cos(np.radians(10)), 0, -np.sin(np.radians(10))])
                th = np.arccos(np.clip(d @ ora, -1, 1))
                j = np.degrees(th) / 2.5
                k = min(int(j), len(vink) - 2)
                mag = H[k] * (1 - (j - k)) + H[k + 1] * (j - k)
                TAU[e, z, o] = -a / c * np.cos(th) if th < np.pi / 2 else a / c * (th - np.pi / 2)
                lat = d[0] * s  # 1 = rakt mot det här örat
                fram = d[2] / max(np.hypot(d[1], d[2]), 1e-6)
                upp = d[1] / max(np.hypot(d[1], d[2]), 1e-6)
                phi = np.degrees(np.arctan2(upp, fram))  # 0 fram, 90 upp, 180 bak
                kon = np.sqrt(max(0, 1 - lat ** 2))
                syn = np.clip(.6 + .4 * lat, .2, 1)
                pf = phi if phi > -90 else phi + 360
                f1 = np.interp(pf, [-60, -30, 0, 30, 60, 90, 140, 200, 270], [5900, 6500, 7600, 8800, 10100, 11200, 10400, 8200, 6200])
                d1 = np.interp(pf, [-60, -30, 0, 30, 60, 90, 140, 200, 270], [15, 17, 16, 13, 7, 2, 5, 9, 13])
                f2 = np.interp(pf, [-60, 0, 60, 120, 270], [10400, 12200, 14800, 14000, 11500])
                db = -puckel(f1, .115, d1 * syn * (.35 + .65 * kon)) - puckel(f2, .10, 9 * syn * kon)
                fr_, ba, up = max(fram, 0) * kon, max(-fram, 0) * kon, max(upp, 0) * kon
                db = db + puckel(3600, .45, 3.2 * fr_) + puckel(450, .5, .8 * fr_)
                db = db + puckel(1150, .42, 2.6 * ba) - 7.5 * ba / (1 + np.exp(-(lf - np.log2(4.2)) * 5))
                db = db + puckel(8000, .22, 4.5 * up) - 2.5 * max(-upp, 0) * kon / (1 + np.exp(-(lf - np.log2(3.0)) * 4))
                db = db + puckel(4600, .5, 3.0 * max(lat, 0))
                G[e, z, o] = mag * 10 ** (db / 20)
    w = np.cos(el)[:, None, None, None] + .02
    medel = np.sqrt((G ** 2 * w).sum((0, 1, 2)) / (w.sum() * AZ * 2))
    G /= medel
    G = np.maximum(G, .01)
    # minsta möjliga fördröjning för varje styrkekurva, plus vägskillnaden runt huvudet
    full = np.concatenate([G, G[..., -2:0:-1]], -1)
    cep = np.fft.ifft(np.log(full), axis=-1).real
    fon = np.zeros(N)
    fon[0] = fon[N // 2] = 1
    fon[1:N // 2] = 2
    minf = np.exp(np.fft.fft(cep * fon, axis=-1))[..., :N // 2 + 1]
    t = TAU + a / c + 2.0 / HZ
    I = np.fft.irfft(minf * np.exp(-2j * np.pi * f * t[..., None]), N, axis=-1)[..., :L]
    ton_ = np.ones(L)
    ton_[-12:] = np.cos(np.linspace(0, np.pi / 2, 12)) ** 2
    I *= ton_
    print(f"  öron: största tal {np.abs(I).max():.2f}, tidsskillnad {1e6 * (TAU[12, 18, 0] - TAU[12, 18, 1]):.0f} µs, "
          f"skugga vid 6 kHz {20 * np.log10(G[12, 18, 1, 128] / G[12, 18, 0, 128]):.0f} dB")
    q = np.clip(np.round(I[..., ::-1] * 16384), -32768, 32767).astype("<i2")
    (REPO / "spel" / "data" / "oron.dat").write_bytes(q.tobytes())


def main():
    vad = sys.argv[3:] or ["oron", "skott", "djur", "tavlor", "miljo"]
    (REPO / "ljud").mkdir(exist_ok=True)
    if "oron" in vad:
        oron()
    for n, f in (("skott", skotten), ("djur", djuren), ("tavlor", tavlor), ("miljo", miljon)):
        if n in vad:
            f()
            print("  klart:", n, len(KLIPP), flush=True)
    for namn, (x, kval) in KLIPP.items():
        mal = REPO / "ljud" / f"{namn}{'.ogg' if kval is not None else '.wav'}"
        if kval is None:
            sf.write(str(mal), x, HZ, subtype="PCM_16")
        else:  # långa slingor
            with sf.SoundFile(str(mal), "w", HZ, 1 if x.ndim == 1 else 2, format="OGG", subtype="VORBIS", compression_level=1 - kval) as g:
                for i in range(0, len(x), 48000):
                    g.write(x[i:i + 48000])


def packa():
    """Alla ljud i en fil: [längd på listan][lista som json][ljuden efter varandra]."""
    filer = sorted(p for p in (REPO / "ljud").iterdir() if p.suffix in (".wav", ".ogg"))
    lista, data = [], b""
    for p in filer:
        b = p.read_bytes()
        lista.append([p.stem, len(b), 1 if p.suffix == ".ogg" else 0])
        data += b
    j = json.dumps(lista, separators=(",", ":")).encode()
    j += b" " * (-len(j) % 4)
    (REPO / "spel" / "data" / "ljud.dat").write_bytes(struct.pack("<I", len(j)) + j + data)
    print(f"  {len(filer)} ljud, {len(data) / 1e6:.1f} MB")


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    if sys.argv[3:] != ["packa"]:
        main()
    packa()
