"""Tar bort de strån som aldrig syns.

Spelaren står alltid på bryggan, så det går att räkna ut i förväg vilka kort som ligger helt gömda bakom de andra. Varje kort ritas
genomskinligt i headsetet, och i den tätaste vassen låg över sextio lager på varandra. Från nio huvudlägen räknas här hur stor del av varje
kort som skymtar mellan korten framför. Är det nästan inget från något av lägena följer kortet inte med.
"""
import numpy as np

VATTEN_Y = -.52
GRAD = 8  # rutor per grad i den bild som räknas
EL = (-78., 34.)
OGON = [(0, 1.6, 0), (0, .95, 0), (0, 1.95, 0), (-.8, 1.6, -.6), (.8, 1.6, -.6), (-.8, 1.25, .6), (.8, 1.25, .6), (0, 1.4, -1.), (0, 1.8, 1.)]
MINST = (.05, .10)  # så stor del av kortet måste skymta från något av lägena: växterna, speglingarna


def brus1(x):
    """Samma som i mark.h."""
    return np.sin(x) * .5 + np.sin(x * 2.17 + 1.3) * .27 + np.sin(x * 4.31 + 4.1) * .14


def mjuk(a, b, v):
    t = np.clip((v - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def strand_z(x):
    return -9.2 + brus1(x * .21 + .6) * 1.5 - np.abs(x) * .06 + mjuk(9., 26., np.abs(x)) * 5.


def trappa(a):
    """Bilden i allt mindre storlekar."""
    ut = [a]
    while min(ut[-1].shape) > 8:
        q = ut[-1]
        ut.append((q[::2, ::2] + q[1::2, ::2] + q[::2, 1::2] + q[1::2, 1::2]) / 4)
    return ut


def kort_i_bild(p, ruta, oga, S):
    """Var kortet hamnar i bilden (vinklar) och vilken del av växtbilden varje ruta visar. None om det är bakom allt."""
    x, y, b, h, bredd, hojd, xo, yo = ruta[:8]
    o = np.array([p[3], p[7], p[11]]) - oga
    ex = np.array([p[0], p[8]])  # kortets sidled på marken
    v, l = xo - bredd / 2, xo + bredd / 2
    a = [np.arctan2(o[0] + ex[0] * k, -(o[2] + ex[1] * k)) for k in (v, l)]
    d = a[1] - a[0]
    d = (d + np.pi) % (2 * np.pi) - np.pi
    r = np.hypot(o[0] + ex[0] * xo, o[2] + ex[1] * xo)
    e = [np.arctan2(o[1] + p[5] * k, r) for k in (yo, yo + hojd)]
    g = np.degrees(1) * GRAD
    x0, x1 = sorted((a[0] * g, (a[0] + d) * g))
    e0, e1 = sorted((np.degrees(e[0]), np.degrees(e[1])))
    y0, y1 = (EL[1] - e1) * GRAD, (EL[1] - e0) * GRAD
    kx = np.arange(int(np.ceil(x0 - .5)), int(np.floor(x1 + .5)))
    ky = np.arange(max(0, int(np.ceil(y0 - .5))), min(int((EL[1] - EL[0]) * GRAD), int(np.floor(y1 + .5))))
    if not len(kx) or not len(ky):
        return None
    fx = np.clip((kx + .5 - x0) / (x1 - x0), 0, .9999)
    if d < 0:
        fx = 1 - fx - .0001
    fy = np.clip((ky + .5 - y0) / (y1 - y0), 0, .9999)  # uppifrån
    if p[5] < 0:  # spegelbild: upp och ner
        fy = 1 - fy - .0001
    niva = int(np.clip(np.floor(np.log2(max(1., h * S / max(1., y1 - y0)))), 0, 6))
    s = S >> niva
    return kx, ky, niva, np.minimum(((x + b * fx) * s).astype(int), s - 1), np.minimum(((y + h * fy) * s).astype(int), s - 1), r


def syns(alla, ordning, rutor, T, vagg, alfa, S, oga, yta):
    """Går igenom korten framifrån och bakåt. T är hur mycket som lyser igenom hittills. Ger varje korts synliga andel."""
    B = T.shape[1]
    ut = np.zeros(len(alla))
    el = np.radians(EL[1] - (np.arange(T.shape[0]) + .5) / GRAD)
    for i in ordning:
        p = alla[i]
        k = kort_i_bild(p, rutor[int(p[16] + .5)], oga, S)
        if k is None:
            continue
        kx, ky, niva, ux, uy, r = k
        a = alfa[niva][np.ix_(uy, ux)]
        if yta is not None:  # det som står under vattnet eller marken syns inte
            a = a * (oga[1] + np.tan(el[ky]) * r > yta[i])[:, None]
        q = np.ix_(ky, kx % B)
        t = T[q]
        av = a * vagg[q] if vagg is not None else a  # bara den del som ligger på vattnet räknas
        hel = av.sum()
        if hel > .2:
            ut[i] = (av * t).sum() / hel
        T[q] = t * (1 - a)
    return ut


def gallra(vaxter, spegel, bilder):
    """vaxter, spegel: (N, 20) flyttal. bilder: [(växtbildernas lägen och mått, täckningen)]. Ger samma listor utan det som aldrig syns."""
    H, B = int((EL[1] - EL[0]) * GRAD), 360 * GRAD
    mark = np.where(strand_z(vaxter[:, 3]) - vaxter[:, 11] > 0, VATTEN_Y, vaxter[:, 7])
    basta = [np.zeros(len(vaxter)), np.zeros(len(spegel))]
    for (rutor, tackning), oga in ((b, o) for b in bilder for o in OGON):
        alfa = trappa(np.asarray(tackning, np.float32) / 255)
        S = alfa[0].shape[0]
        o = np.array(oga, float)
        T = np.ones((H, B), np.float32)
        ordn = [np.argsort(np.hypot(v[:, 3] - o[0], v[:, 11] - o[2])) for v in (vaxter, spegel)]
        a = syns(vaxter, ordn[0], rutor, T, None, alfa, S, o, mark)
        # speglingen syns bara där blicken träffar vatten
        el = np.radians(EL[1] - (np.arange(H) + .5) / GRAD)
        d = np.where(el < -.002, (o[1] - VATTEN_Y) / np.tan(np.maximum(-el, .002)), 1e5)[:, None]
        az = np.radians((np.arange(B) + .5) / GRAD)[None]
        vatten = (strand_z(o[0] + np.sin(az) * d) - (o[2] - np.cos(az) * d) > -.2) & (d < 1e4)
        b = syns(spegel, ordn[1], rutor, T, vatten.astype(np.float32), alfa, S, o, None)
        basta = [np.maximum(basta[0], a), np.maximum(basta[1], b)]
    ut = []
    for v, m, g, n in zip((vaxter, spegel), basta, MINST, ("växter", "speglingar")):
        k = m >= g
        print(f"  {n}: {k.sum()} av {len(v)} syns")
        ut.append(v[k])
    return ut
