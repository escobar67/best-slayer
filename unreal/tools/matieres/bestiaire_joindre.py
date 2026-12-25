"""Ajoute les trois ennemis du bestiaire (E3) aux matières de près (V5), une fois le lot matières fusionné.

  python bestiaire_joindre.py [racine du dépôt]     entrées de bestiaire.json → Data/matieres.json (modeles) et masques.json
Une entrée déjà présente n'est jamais écrasée. Les masques sont déjà cuits (masques/<id>_matiere.png) ; ensuite, relever l'accord :
  python accorder.py ../props arpenteur bourdon glaneur
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def join(root):
    with open(os.path.join(HERE, "bestiaire.json"), encoding="utf-8") as f:
        ours = json.load(f)
    tools = os.path.join(root, "unreal", "tools", "matieres")
    for path, box, new in ((os.path.join(root, "unreal", "BestSlayer", "Data", "matieres.json"), "modeles", ours["modeles"]),
                           (os.path.join(tools, "masques.json"), None, ours["masques"])):
        if not os.path.exists(path):
            print("le lot matières n'est pas encore là :", path)
            return 1
        with open(path, encoding="utf-8") as f:
            raw = f.read()
        data = json.loads(raw)
        inside = data[box] if box else data
        added = [k for k in new if inside.setdefault(k, new[k]) is new[k]]
        indent = "\t" if "\n\t" in raw else 2
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(json.dumps(data, ensure_ascii=False, indent=indent) + "\n")
        print(os.path.basename(path), ":", ", ".join(added) or "déjà fait")
    return 0


if __name__ == "__main__":
    sys.exit(join(sys.argv[1] if len(sys.argv) > 1 else os.path.normpath(os.path.join(HERE, "..", "..", ".."))))
