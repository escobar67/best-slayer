#!/usr/bin/env python3
# Contrôle du paquet de données (.pck) d'un export Best Slayer (2026-11-22, alpha coop 0.2.0).
# Lit le répertoire du pck, intégré à l'exécutable (export « embed_pck », Windows ou Linux) ou à part, sans lancer Godot,
# puis vérifie :
#   - présents : le manifeste et tous les fichiers de données qu'il liste (dont net.json et alpha.json), les traductions de
#     project.godot (fr.po) et chaque script de src/net/ (sous forme .gd ou .gdc compilé) ;
#   - identiques au dépôt : alpha.json et net.json (octet pour octet) ;
#   - absents : tests/, tools/, production/, design/, docs/, moodboard/, prototypes/, addons/gdUnit4/, build/, .claude/,
#     la musique locale sous droits (assets/audio/music/_local/, y compris sa version importée .godot/imported/…) et les
#     sources brutes assets/models/characters/source/.
# Usage : python3 tools/release/check_pck.py build/BestSlayer.exe [--list]
#   --list : affiche aussi la liste complète des fichiers du pck.
# Code 0 : tout est conforme ; 1 : au moins un manque ou un intrus (lignes « MANQUE » / « INTERDIT ») ; 2 : pck illisible.
import hashlib
import json
import os
import re
import struct
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
FORBIDDEN_PREFIXES = ("tests/", "tools/", "production/", "design/", "docs/", "moodboard/", "prototypes/",
                      "addons/gdUnit4/", "build/", ".claude/", "reports/")
# Dossiers dont AUCUN fichier ne doit partir, même importé (le nom importé contient le md5 du chemin res://).
FORBIDDEN_SOURCE_DIRS = ("assets/audio/music/_local", "assets/models/characters/source")
SAME_AS_REPO = ("assets/data/alpha.json", "assets/data/net.json")


def read_directory(path):
    """Renvoie (version du format, version de Godot, {chemin: (position absolue, taille)})."""
    size = os.path.getsize(path)
    with open(path, "rb") as f:
        start = 0
        if f.read(4) != b"GDPC":
            f.seek(size - 12)
            pck_size, magic = struct.unpack("<Q4s", f.read(12))
            if magic != b"GDPC":
                raise ValueError("aucun pck trouvé (ni en tête ni intégré en fin de fichier)")
            start = size - 12 - pck_size
        f.seek(start)
        magic, fmt, major, minor, patch, flags, file_base = struct.unpack("<4sIIIIIQ", f.read(32))
        if magic != b"GDPC":
            raise ValueError("en-tête du pck illisible")
        if flags & 1:
            raise ValueError("répertoire du pck chiffré : impossible de le lister")
        if fmt >= 3:
            dir_offset = struct.unpack("<Q", f.read(8))[0]
            f.seek(start + dir_offset)
        else:
            f.seek(start + 32 + 64)  # format 2 : le répertoire suit les 16 entiers réservés
        base = start + file_base if flags & 2 else file_base
        count = struct.unpack("<I", f.read(4))[0]
        entries = {}
        for _ in range(count):
            n = struct.unpack("<I", f.read(4))[0]
            name = f.read(n).rstrip(b"\0").decode("utf-8")
            offset, length = struct.unpack("<QQ", f.read(16))
            f.read(16 + 4)  # md5, drapeaux du fichier
            if name.startswith("res://"):
                name = name[len("res://"):]
            entries[name] = (base + offset, length)
    return fmt, "%d.%d.%d" % (major, minor, patch), entries


def read_file(path, entry):
    with open(path, "rb") as f:
        f.seek(entry[0])
        return f.read(entry[1])


def project_translations():
    text = open(os.path.join(ROOT, "project.godot"), encoding="utf-8").read()
    m = re.search(r"locale/translations=PackedStringArray\(([^)]*)\)", text)
    return [p.strip().strip('"')[len("res://"):] for p in m.group(1).split(",") if p.strip()] if m else []


def main():
    args = sys.argv[1:]
    if not args or args[0].startswith("-"):
        print("usage : check_pck.py <exécutable ou .pck> [--list]")
        return 2
    target = args[0]
    try:
        fmt, godot, entries = read_directory(target)
    except (OSError, ValueError, struct.error) as e:
        print("PCK ILLISIBLE : %s (%s)" % (target, e))
        return 2
    names = sorted(entries)
    total = sum(e[1] for e in entries.values())
    print("pck de %s : format %d, Godot %s, %d fichiers, %.1f Mo" % (os.path.basename(target), fmt, godot, len(names),
                                                                     total / 1e6))
    if "--list" in args:
        for n in names:
            print("  %10d  %s" % (entries[n][1], n))
    problems = []

    manifest = json.load(open(os.path.join(ROOT, "assets/data/data_manifest.json"), encoding="utf-8"))
    required = ["assets/data/data_manifest.json"]
    required += ["assets/data/" + f for f in sorted(set(manifest["files"].values()))]
    required += project_translations()
    for r in required:
        if r not in entries:
            problems.append("MANQUE : " + r)
    net_dir = os.path.join(ROOT, "src", "net")
    net_scripts = sorted(f for f in os.listdir(net_dir) if f.endswith(".gd"))
    for s in net_scripts:
        rel = "src/net/" + s
        if rel not in entries and rel[:-3] + ".gdc" not in entries:
            problems.append("MANQUE : " + rel)
    for rel in SAME_AS_REPO:
        if rel in entries:
            repo = open(os.path.join(ROOT, rel), "rb").read()
            if read_file(target, entries[rel]) != repo:
                problems.append("DIFFÉRENT DU DÉPÔT : " + rel + " (export à refaire)")
    alpha = entries.get("assets/data/alpha.json")
    if alpha:
        info = json.loads(read_file(target, alpha).decode("utf-8"))
        print("alpha.json du pck : version %s, build %s" % (info.get("version"), info.get("build")))

    for n in names:
        if n.startswith(FORBIDDEN_PREFIXES):
            problems.append("INTERDIT : " + n)
    for d in FORBIDDEN_SOURCE_DIRS:
        problems += ["INTERDIT : " + n for n in names if n.startswith(d + "/")]
        imported = [n for n in names if n.startswith(".godot/imported/")]
        for dirpath, _, files in os.walk(os.path.join(ROOT, d)):
            for f in files:
                rel = os.path.relpath(os.path.join(dirpath, f), ROOT).replace(os.sep, "/")
                if rel.endswith(".import"):
                    rel = rel[:-len(".import")]
                digest = hashlib.md5(("res://" + rel).encode("utf-8")).hexdigest()
                problems += ["INTERDIT : %s (importé de %s)" % (n, rel) for n in imported if ("-" + digest + ".") in n]
    problems = sorted(set(problems))
    print("présents : %d fichiers de données et traductions, %d scripts src/net/" % (len(required), len(net_scripts)))
    for p in problems:
        print(p)
    if problems:
        print("ÉCHEC : %d problème(s) dans le pck" % len(problems))
        return 1
    print("OK : contenu du pck conforme")
    return 0


if __name__ == "__main__":
    sys.exit(main())
