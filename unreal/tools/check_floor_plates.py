#!/usr/bin/env python3
"""Le fer qu'on entend est-il le fer qu'on voit ? Compare audio_cues.json > bodies > plates aux sources du sol de La Fonderie et
de Débordement. Code de sortie 1 au premier écart. --ecrire recopie les formes dans le fichier de données.

  python3 unreal/tools/check_floor_plates.py [--ecrire]
"""
import ast
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.join(HERE, "..", "BestSlayer", "Data", "audio_cues.json")


def literal(path, pattern):
    """Valeur Python écrite dans un fichier qu'on ne peut pas importer (il demande Blender)."""
    with open(os.path.join(HERE, "arena", "fonderie", path), encoding="utf-8") as handle:
        return ast.literal_eval(re.search(pattern, handle.read(), re.S)[1])


def rows():
    mould = [literal("fonderie_look.py", r'"runner": (\(.*?\))')] + list(literal("fonderie_look.py", r'"parts": (\(\(.*?\)\)),\n'))
    court = literal("build_kit.py", r"COURT_GRATES = .*? in\n\s+(\(\(.*?\)\))\]")
    return {("fonderie", "mould"): mould, ("fonderie", "grates"): [g[:4] for g in literal("build_kit.py", r"\nGRATES = (\[.*?\])\n")],
            ("debordement", "grates"): [(s * x, z, a, b) for s in (-1, 1) for x, z, a, b in court]}


def main():
    with open(DATA, encoding="utf-8") as handle:
        text = handle.read()
    plates, bad = json.loads(text)["audio_overlay"]["bodies"]["plates"], 0
    for (place, key), want in rows().items():
        want, have = [list(map(float, r)) for r in want], [list(map(float, r)) for r in plates[place][key]]
        if want == have:
            continue
        bad += 1
        print(f"ÉCART {place} > {key} : {len(want)} formes au sol, {len(have)} dans les données" if len(want) != len(have) else f"ÉCART {place} > {key}")
        if "--ecrire" in sys.argv:
            old = "[" + ", ".join("[" + ", ".join(f"{v:g}" for v in r) + "]" for r in have) + "]"
            assert text.count(old) == 1, "formes introuvables telles quelles : corriger à la main"
            text = text.replace(old, "[" + ", ".join("[" + ", ".join(f"{v:g}" for v in r) + "]" for r in want) + "]")
    if bad and "--ecrire" in sys.argv:
        json.loads(text)
        with open(DATA, "w", encoding="utf-8") as handle:
            handle.write(text)
        print("Recopié.")
        return 0
    print("Sol entendu et sol visible : " + ("à recopier" if bad else "identiques"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
