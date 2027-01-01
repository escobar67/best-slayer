#!/usr/bin/env bash
# Fixture du module menus : BSMenuFixture.h, sans dépendance hors de la bibliothèque standard de Python.
#  - JSON du jeu aplatis (même règle que heros_commun.fixture.sh et BSFlatJsonLoader) ;
#  - fr.po en entier ; tailles des images d'assets/ui ; largeurs des caractères des polices de BestSlayer/Fonts.
set -euo pipefail
rm -rf "$BS_OUT/reglages-menus"
python3 "$BS_HERE/tuned_data.py" "$BS_REPO" "$BS_OUT/reglages-menus"
python3 - "$BS_REPO" "$BS_OUT/BSMenuFixture.h" <<'PY'
import json, os, struct, sys
repo, dst = sys.argv[1], sys.argv[2]
def flat(p, v, out):
    if isinstance(v, dict):
        for k, x in v.items():
            if not k.startswith("_"): flat(f"{p}.{k}" if p else k, x, out)
    elif isinstance(v, list):
        for i, x in enumerate(v): flat(f"{p}.{i}" if p else str(i), x, out)
    elif isinstance(v, bool): out.append((p, float(v), None))
    elif isinstance(v, (int, float)): out.append((p, float(v), None))
    elif isinstance(v, str): out.append((p, 0.0, v))
def c(s): return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'
def size(path):
    b = open(path, "rb").read()
    if b[:8] == b"\x89PNG\r\n\x1a\n": return struct.unpack(">II", b[16:24])
    i = 2
    while b[:2] == b"\xff\xd8" and i < len(b):
        m, n = b[i + 1], struct.unpack(">H", b[i + 2:i + 4])[0]
        if 0xC0 <= m <= 0xCF and m not in (0xC4, 0xC8, 0xCC):
            h, w = struct.unpack(">HH", b[i + 5:i + 9]); return w, h
        i += 2 + n
    return None
def advances(path):
    """Largeur de chaque caractère en millièmes de cadratin (tables cmap 4 / 12, hmtx)."""
    b = open(path, "rb").read(); t = {}
    for i in range(struct.unpack(">H", b[4:6])[0]):
        tag, _, off, ln = struct.unpack(">4sIII", b[12 + 16 * i:28 + 16 * i]); t[tag] = off
    upm = struct.unpack(">H", b[t[b"head"] + 18:t[b"head"] + 20])[0]
    nh = struct.unpack(">H", b[t[b"hhea"] + 34:t[b"hhea"] + 36])[0]
    def adv(g): return struct.unpack(">H", b[t[b"hmtx"] + 4 * min(g, nh - 1):][:2])[0] * 1000 // upm
    cm = t[b"cmap"]; res = {}
    for i in range(struct.unpack(">H", b[cm + 2:cm + 4])[0]):
        off = cm + struct.unpack(">I", b[cm + 8 + 8 * i:cm + 12 + 8 * i])[0]
        if struct.unpack(">H", b[off:off + 2])[0] != 4: continue
        n = struct.unpack(">H", b[off + 6:off + 8])[0] // 2
        arr = lambda o: struct.unpack(f">{n}H", b[o:o + 2 * n])
        end, start, delta, ro = arr(off + 14), arr(off + 16 + 2 * n), arr(off + 16 + 4 * n), arr(off + 16 + 6 * n)
        for s in range(n):
            for ch in range(start[s], min(end[s], 0xFFFE) + 1):
                if ro[s] == 0: g = (ch + delta[s]) & 0xFFFF
                else:
                    p = off + 16 + 6 * n + 2 * s + ro[s] + 2 * (ch - start[s]); g = struct.unpack(">H", b[p:p + 2])[0]
                    g = (g + delta[s]) & 0xFFFF if g else 0
                if g: res[ch] = adv(g)
    return res
data = os.path.join(repo, "assets", "data")
files = ["hud.json", "arena_maps.json", "arena_waves.json", "meta.json", "alpha.json", "tutorial.json", "data_manifest.json"] + sorted("heroes/" + f for f in os.listdir(data + "/heroes") if f.endswith(".json"))
src = {n: os.path.join(data, n) for n in files}
# Cartes et mutateurs du Foyer : données réglées pour Unreal (Data/reglages par-dessus assets/data)
for n in ("loot_items.json", "mutators.json", "ui/cards/card_art.json", "ui/maps/map_art.json"): src[os.path.basename(n)] = os.path.join(os.path.dirname(dst), "reglages-menus", n)
for n in files:
    if n.startswith("heroes/"): src["regles/" + n[7:]] = os.path.join(os.path.dirname(dst), "reglages-menus", n)
# BS_COMME_PC : le lecteur du PC pose les réglages sur tous les fichiers
for n in ("hud.json", "arena_maps.json", "arena_waves.json", "meta.json", "alpha.json"): src["pc/" + n] = os.path.join(os.path.dirname(dst), "reglages-menus", n)
for n in files:
    if n.startswith("heroes/"): src["pc/" + n] = src["regles/" + n[7:]]
src["credits.json"] = os.path.join(repo, "assets/ui/credits.json")
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par modules/menus.fixture.sh : ne pas modifier.\n#pragma once\n#include <map>\n#include <string>\n#include <vector>\nnamespace BSMenuFixture {\nstruct FEntry { const char* Key; float Number; const char* Text; };\n")
    f.write("inline const std::map<std::string, std::vector<FEntry>>& Files() { static const std::map<std::string, std::vector<FEntry>> M = {\n")
    for n, p in src.items():
        out = []; flat("", json.load(open(p, encoding="utf-8")), out)
        f.write(f"{{{c(n)}, {{\n" + "".join(f"{{{c(k)}, {v!r}f, {c(t) if t is not None else 'nullptr'}}},\n" for k, v, t in out) + "}},\n")
    f.write("}; return M; }\n")
    f.write("inline const char* Hearth() { return\n" + "\n".join(c(l) for l in open(os.path.join(repo, "unreal/BestSlayer/Data/foyer.json"), encoding="utf-8")) + "; }\n")
    # Textes comme le jeu les lit (BSLangueLoader) : fichier commun, puis ajouts d'Unreal dans l'ordre des noms
    for fn, lang in (("Po", "fr"), ("PoEn", "en")):
        own = os.path.join(repo, "unreal/BestSlayer/Data/reglages/i18n", lang)
        paths = [os.path.join(repo, "assets/i18n", lang + ".po")] + [os.path.join(own, n) for n in sorted(os.listdir(own)) if n.endswith(".po")]
        lines = [l for p in paths for l in open(p, encoding="utf-8").read().split("\n") + ["", ""]]
        f.write(f"inline const char* {fn}() {{ return\n" + "\n".join(c(l + "\n") for l in lines) + "; }\n")
    f.write("inline const std::vector<std::vector<const char*>>& Licenses() { static const std::vector<std::vector<const char*>> M = {\n")
    for l in json.load(open(src["credits.json"], encoding="utf-8"))["license_files"]:
        lines = open(os.path.join(repo, l["path"].replace("res://", "")), encoding="utf-8").read().split("\n")
        f.write("{" + ",".join(c(x) for x in lines) + "},\n")
    f.write("}; return M; }\n")
    f.write("struct FSize { int W; int H; };\ninline const std::map<std::string, FSize>& Images() { static const std::map<std::string, FSize> M = {\n")
    ui = os.path.join(repo, "assets/ui")
    for lot in ("forge", "cards", "maps", "matieres", "portraits", "heros", "fonds", "lieux"):
        own = os.path.join(repo, "unreal/BestSlayer/Data", lot)
        for n in sorted(os.listdir(own)):
            s = size(os.path.join(own, n)) if n.endswith((".png", ".jpg")) else None
            if s: f.write(f"{{{c('../../unreal/BestSlayer/Data/' + lot + '/' + n)}, {{{s[0]}, {s[1]}}}}},\n")
    for d, _, names in sorted(os.walk(ui)):
        for n in sorted(names):
            if n.endswith((".png", ".jpg")):
                s = size(os.path.join(d, n))
                if s: f.write(f"{{{c(os.path.relpath(os.path.join(d, n), ui).replace(os.sep, '/'))}, {{{s[0]}, {s[1]}}}}},\n")
    # Images propres à Unreal, nommées depuis assets/ui comme le jeu les charge
    for sub in ("cards", "forge"):
        own = os.path.join(repo, "unreal/BestSlayer/Data", sub)
        for n in sorted(os.listdir(own)) if os.path.isdir(own) else []:
            s = size(os.path.join(own, n)) if n.endswith(".png") else None
            if s: f.write(f"{{{c('../../unreal/BestSlayer/Data/' + sub + '/' + n)}, {{{s[0]}, {s[1]}}}}},\n")
    f.write("}; return M; }\n")
    f.write("inline const std::map<unsigned, int>& Advances(int Font) { static const std::map<unsigned, int> M[4] = {\n")
    for n in ("Cormorant-SemiBold", "SourceSans3-Body", "SourceSans3-SemiBold", "SourceSans3-Bold"):
        a = advances(os.path.join(repo, "unreal/BestSlayer/Fonts", n + ".ttf"))
        f.write("{" + ",".join(f"{{{k},{v}}}" for k, v in sorted(a.items()) if k < 0x2700) + "},\n")
    f.write("}; return M[Font]; }\n}\n")
PY
