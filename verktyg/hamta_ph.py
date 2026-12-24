"""Hämtar CC0-modeller och ytor från Poly Haven till en egen mapp utanför repot.

    python -I hamta_ph.py <mapp> [id …]
"""
import json
import subprocess
import sys
import urllib.request
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

MODELLER = {
    "modular_wooden_pier": "2k", "grass_medium_01": "1k", "grass_medium_02": "1k", "fern_02": "1k", "weed_plant_02": "1k",
    "shrub_01": "1k", "shrub_02": "1k", "shrub_03": "1k", "shrub_04": "1k", "rock_moss_set_01": "1k", "dead_tree_trunk": "1k",
    "tree_stump_01": "1k", "fir_sapling_medium": "1k", "tree_small_02": "1k", "fir_tree_01": "1k", "pine_tree_01": "1k",
}
YTOR = {  # id: (storlek, kartor)
    "weathered_planks": ("2k", ("Diffuse", "nor_gl", "Rough")),
    "brown_leather": ("1k", ("Diffuse", "nor_gl", "Rough")), "brown_mud_leaves_01": ("1k", ("Diffuse", "nor_gl")),
    "forest_floor": ("1k", ("Diffuse", "nor_gl")), "aerial_grass_rock": ("1k", ("Diffuse",)), "pine_bark": ("1k", ("Diffuse", "nor_gl")),
}
API = "https://api.polyhaven.com/files/"


def fraga(i):
    q = urllib.request.Request(API + i, headers={"User-Agent": "asset-fetch/1.0"})
    with urllib.request.urlopen(q, timeout=40) as r:
        return json.load(r)


def hamta(jobb):
    url, mal, storlek = jobb
    if mal.exists() and mal.stat().st_size == storlek:
        return True
    mal.parent.mkdir(parents=True, exist_ok=True)
    for _ in range(4):
        subprocess.run(["curl", "-s", "-f", "-L", "-C", "-", "-m", "3000", "-A", "asset-fetch/1.0", "-o", str(mal), url])
        if mal.exists() and mal.stat().st_size == storlek:
            return True
        if mal.exists() and mal.stat().st_size > storlek:
            mal.unlink()
    return False


def main():
    rot = Path(sys.argv[1])
    vill = sys.argv[2:]
    jobb = []
    for i, r in MODELLER.items():
        if vill and i not in vill:
            continue
        allt = fraga(i)
        for k in allt:  # genomskinligheten för barr och löv ligger i egna bilder
            if "alpha" in k.lower():
                v = allt[k]["1k"].get("png") or allt[k]["1k"]["jpg"]
                jobb.append((v["url"], rot / i / "textures" / f"{k.lower()}{Path(v['url']).suffix}", v["size"]))
        d = allt["gltf"][r]["gltf"]
        jobb.append((d["url"], rot / i / f"{i}.gltf", d["size"]))
        for namn, v in d.get("include", {}).items():
            mal = (rot / i / namn).resolve()
            if (rot / i).resolve() in mal.parents:  # bara inne i den egna mappen
                jobb.append((v["url"], mal, v["size"]))
    for i, (r, kartor) in YTOR.items():
        if vill and i not in vill:
            continue
        try:
            d = fraga(i)
        except Exception as e:
            print("saknas:", i, e, flush=True)
            continue
        for k in kartor:
            if k in d:
                v = d[k][r]["jpg"]
                jobb.append((v["url"], rot / i / f"{k}.jpg", v["size"]))
    jobb.sort(key=lambda j: j[2])
    print(len(jobb), "filer", round(sum(j[2] for j in jobb) / 1e6), "MB", flush=True)
    with ThreadPoolExecutor(4) as p:
        svar = list(p.map(hamta, jobb))
    print("klart", sum(svar), "av", len(jobb), [j[1].name for j, s in zip(jobb, svar) if not s])


if __name__ == "__main__":
    main()
