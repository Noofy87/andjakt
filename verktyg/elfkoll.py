"""Kontrollerar att biblioteken i APK:n går att ladda i headsetet.

Android läser in ett bibliotek först när varje anrop det gör finns. Saknas ett enda startar appen inte. Här jämförs biblioteken
med varandra och med NDK:ns lista över vad som finns i den äldsta Android-version som appen säger sig klara.
"""
import struct


def las(d):
    """(bibliotek som krävs, egna symboler, symboler som måste finnas någon annanstans)"""
    tabell, storlek, antal = struct.unpack_from("<Q", d, 40)[0], *struct.unpack_from("<HH", d, 58)
    sek = [struct.unpack_from("<IIQQQQIIQQ", d, tabell + i * storlek) for i in range(antal)]
    kravs, egna, behovs = [], set(), set()

    def text(s, o):
        a = s[4] + o
        return d[a:d.index(b"\0", a)].decode()
    for s in sek:
        if s[1] == 11:  # symboler som syns utåt
            for o in range(s[4], s[4] + s[5], 24):
                n, info, _, plats = struct.unpack_from("<IBBH", d, o)
                if n and plats:
                    egna.add(text(sek[s[6]], n))
                elif n and info >> 4 != 2:  # svaga symboler får saknas
                    behovs.add(text(sek[s[6]], n))
        elif s[1] == 6:
            for o in range(s[4], s[4] + s[5], 16):
                typ, v = struct.unpack_from("<QQ", d, o)
                if typ == 1:
                    kravs.append(text(sek[s[6]], v))
    return kravs, egna, behovs


def saknas(bibliotek, ndk):
    """bibliotek = {namn: innehåll}, ndk = mappen med systembibliotekens listor. Ger [(bibliotek, det som saknas)]."""
    alla = {n: las(d) for n, d in bibliotek.items()}
    system, fel = {}, []
    for namn, (kravs, egna, behovs) in alla.items():
        finns = set(egna)
        for k in kravs:
            if k in alla:
                finns |= alla[k][1]
                continue
            if k not in system:
                f = ndk / k
                system[k] = las(f.read_bytes())[1] if f.exists() else None
            if system[k] is None:
                fel.append((namn, "biblioteket " + k))
            else:
                finns |= system[k]
        fel += [(namn, s) for s in sorted(behovs - finns)]
    return fel
