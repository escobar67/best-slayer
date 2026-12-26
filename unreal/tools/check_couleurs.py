"""Couleurs écrites à la main dans le C++ : une valeur d'écran donnée pour une valeur linéaire est refusée.

FLinearColor(1, 0.54, 0.12) s'affiche en or (#FFC261), pas en orange du feu (#FF8A1F) : il faut
FLinearColor::FromSRGBColor(FColor(255, 138, 31)). Chaque FLinearColor chiffré est lu des deux façons, à pleine force, contre
les cinq couleurs de danger de feedback.json > colorblind > base :
  - ses nombres, pris pour des valeurs d'écran, sont une couleur de danger à très peu près ;
  - affiché pour de bon, il n'en est plus une.
C'est alors l'erreur, et le mode daltonien ne reconnaît plus la couleur non plus.

  python3 check_couleurs.py [dossier]      0 : rien à dire ; 1 : une ligne par faute
"""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "..", "BestSlayer", "Source", "BestSlayer")
FEEDBACK = os.path.join(HERE, "..", "..", "assets", "data", "feedback.json")
NUMBER = r"\s*(-?\d+\.?\d*|-?\.\d+)f?\s*"
LITERAL = re.compile(r"FLinearColor(?:\s+\w+)?\s*[({]" + NUMBER + "," + NUMBER + "," + NUMBER + r"[,)}]")
NEAR = .12   # écart RVB, à pleine force : des nombres recopiés d'une couleur de danger, pas un voisin choisi en linéaire
BRIGHT = .65  # en dessous : terre, sang séché, fumée ; ces matières ne disent aucun danger
# Vues et gardées : des matières et des lueurs tièdes, pas un code de danger. (fichier, nombres) : ce que c'est
KEPT = {
    ("BSAaaExtra.cpp", (.72, .36, .14)): "copeaux de cuivre d'une mort (DeathTone)",
    ("BSEnemyFx.cpp", (.9, .16, .05)): "tranche encore chaude d'une plaque de fer",
    ("BSEnemyFx.cpp", (1.0, .34, .12)): "étincelles de fer frappé",
    ("BSVfxRecipes.cpp", (1.0, .24, .17)): "éclair pâle du héros blessé, autour d'une braise déjà rouge",
    ("BSPvpFx.h", (.9, .5, .2)): "lueur tiède du joug",
    ("BSPvpFx.cpp", (.9, .45, .2)): "base d'une flamme de bougie",
}


def shown(v):
    v = min(max(v, 0.0), 1.0)
    return v * 12.92 if v <= .0031308 else 1.055 * v ** (1 / 2.4) - .055


def hexa(c):
    return "#" + "".join("{:02X}".format(round(v * 255)) for v in c)


def role(color, base, tolerance):
    """Rôle le plus proche et sa distance, comme FBSDangerPalette::RoleOf ; None au-delà de la tolérance."""
    best = min(base, key=lambda k: sum((a - b) ** 2 for a, b in zip(color, base[k])))
    gap = sum((a - b) ** 2 for a, b in zip(color, base[best])) ** .5
    return best if gap <= tolerance else None


def faults(root, base, tolerance):
    out, strong = [], {k: [c / max(v) for c in v] for k, v in base.items()}
    for folder, _, names in os.walk(root):
        for name in sorted(names):
            path = os.path.join(folder, name)
            if not name.endswith((".cpp", ".h")) or os.sep + "Tests" + os.sep in path:
                continue
            with open(path, encoding="utf-8") as f:
                text = f.read()
            lines = text.split("\n")
            for m in LITERAL.finditer(text):
                raw = [float(v) for v in m.groups()]
                peak = max(raw)
                if peak < BRIGHT or (name, tuple(raw)) in KEPT:
                    continue
                full = [max(v, 0) / peak for v in raw]
                as_screen, as_shown = role(full, strong, NEAR), role([shown(v) for v in full], base, tolerance)
                line = text.count("\n", 0, m.start()) + 1
                if "HexToLinear(" in lines[line - 1]:
                    continue   # repli d'un « #RRGGBB » : déjà converti
                if as_screen and not as_shown:
                    c = [round(min(v, 1.0) * 255) for v in raw]
                    out.append("{}:{} : {} s'affiche {}, pas {} ({}) ; écrire FLinearColor::FromSRGBColor(FColor({}, {}, {}))".format(
                        os.path.relpath(path, root), line, m.group(0), hexa([shown(v) for v in full]), hexa(full), as_screen, *c))
    return out


def palette():
    with open(FEEDBACK, encoding="utf-8") as f:
        block = json.load(f)["colorblind"]
    return {k: [int(v[i:i + 2], 16) / 255 for i in (1, 3, 5)] for k, v in block["base"].items()}, float(block["match_tolerance"])


if __name__ == "__main__":
    found = faults(sys.argv[1] if len(sys.argv) > 1 else SOURCE, *palette())
    print("\n".join(found) or "couleurs : aucune valeur d'écran servie comme linéaire")
    sys.exit(1 if found else 0)
