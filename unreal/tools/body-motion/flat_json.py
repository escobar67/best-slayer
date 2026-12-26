#!/usr/bin/env python3
"""JSON aplati en « clé<TAB>n|t<TAB>valeur », même règle que FBSFlatJson. Usage : flat_json.py <entrée.json> <sortie> [section]"""
import json
import sys


def flat(prefix, value, out):
    if isinstance(value, dict):
        for k, v in value.items():
            if not k.startswith("_"):
                flat(prefix + "." + k if prefix else k, v, out)
    elif isinstance(value, list):
        for i, v in enumerate(value):
            flat(prefix + "." + str(i) if prefix else str(i), v, out)
    elif isinstance(value, bool):
        out.append(prefix + "\tn\t" + str(int(value)))
    elif isinstance(value, (int, float)):
        out.append(prefix + "\tn\t" + repr(float(value)))
    elif isinstance(value, str):
        out.append(prefix + "\tt\t" + value.replace("\n", " "))


data = json.load(open(sys.argv[1], encoding="utf-8"))
lines = []
flat("", {sys.argv[3]: data[sys.argv[3]]} if len(sys.argv) > 3 else data, lines)
open(sys.argv[2], "w", encoding="utf-8").write("\n".join(lines) + "\n")
