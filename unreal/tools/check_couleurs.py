"""Couleurs écrites à la main dans le C++ : une valeur d'écran donnée pour une valeur linéaire est refusée.

FLinearColor(1, 0.54, 0.12) s'affiche en or (#FFC261), pas en orange du feu (#FF8A1F) : il faut
FLinearColor::FromSRGBColor(FColor(255, 138, 31)). Chaque FLinearColor chiffré, et chaque FVector qui porte une couleur, est lu des
deux façons, à pleine force, contre les cinq couleurs de danger de feedback.json > colorblind > base :
  - ses nombres, pris pour des valeurs d'écran, sont une couleur de danger à très peu près ;
  - affiché pour de bon, il n'en est plus une.
C'est alors l'erreur, et le mode daltonien ne reconnaît plus la couleur non plus. Un nombre peut être une constante nommée du même
fichier (« constexpr float Vert = 0.54f »). FColor(…).ReinterpretAsLinear() est la même erreur écrite en octets : il ne convertit rien.

  python3 check_couleurs.py [dossier]      0 : rien à dire ; 1 : une ligne par faute
"""
import json
import os
import re
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "..", "BestSlayer", "Source", "BestSlayer")
FEEDBACK = os.path.join(HERE, "..", "..", "assets", "data", "feedback.json")
NUMBER = r"\s*(-?\d+\.?\d*f?|-?\.\d+f?|[A-Za-z_][\w:]*)\s*"
THREE = r"\s*[({]" + NUMBER + "," + NUMBER + "," + NUMBER
LITERAL = re.compile(r"\b(?:FLinearColor|FVector(?:3f|3d|4|4f)?)(?:\s+\w+)?" + THREE + r"[,)}]")
BYTES = re.compile(r"\bFColor(?:\s+\w+)?" + THREE + r"(?:,[^)}]*)?[)}]\s*\.\s*ReinterpretAsLinear\s*\(")
NAMED = re.compile(r"\bconst(?:expr)?\s+(?:static\s+)?(?:float|double|int32|uint8|auto)\s+(\w+)\s*(?:=\s*|\{\s*)(-?\d*\.?\d+)f?\s*[;}]")
# une constante peut aussi nommer la couleur entière : « const FColor Feu(255, 138, 31); … Feu.ReinterpretAsLinear() »
NAMED_BYTES = re.compile(r"\bFColor\s+(\w+)\s*(?:=\s*FColor\s*)?" + THREE + r"(?:,[^)}]*)?[)}]\s*;")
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
            names = {}
            for m in NAMED.finditer(text):
                names.setdefault(m.group(1), []).append((m.start(), float(m.group(2))))

            def value(word, at):
                """Nombre écrit, ou dernière constante de ce nom définie plus haut ; None si on ne sait pas."""
                if re.match(r"-?\.?\d", word):
                    return float(word.rstrip("f"))
                known = [v for start, v in names.get(word.split("::")[-1], []) if start < at]
                return known[-1] if known else None
            found = [(m, 1.0) for m in LITERAL.finditer(text)] + [(m, 255.0) for m in BYTES.finditer(text)]
            for m in NAMED_BYTES.finditer(text):
                use = re.compile(r"\b" + m.group(1) + r"\s*\.\s*ReinterpretAsLinear\s*\(").search(text, m.end())
                found += [(m, 255.0)] if use else []
            for m, unit in found:
                raw = [value(w, m.start()) for w in m.groups()[-3:]]
                if None in raw:
                    continue
                raw = [v / unit for v in raw]
                peak = max(raw)
                if peak < BRIGHT or (name, tuple(raw)) in KEPT or ("FVector" in m.group(0) and peak > 1.0):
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


PROBES = {   # ce que le contrôle doit prendre, et ce qu'il doit laisser
    "FLinearColor(1.f, 0.54f, 0.12f)": True, "constexpr float Vert = 0.54f;\nconst FLinearColor Feu(1.f, Vert, 0.12f);": True,
    "FVector Tint = FVector(1.0, 0.54, 0.12);": True, "FColor(255, 138, 31).ReinterpretAsLinear()": True,
    "const FColor Feu(255, 138, 31);\nX = Feu.ReinterpretAsLinear();": True, "FLinearColor::FromSRGBColor(FColor(255, 138, 31))": False,
    "FVector Up = FVector(0.0, 0.0, 1.0);": False, "FVector(100.0, 54.0, 12.0)": False, "FLinearColor(R, G, B)": False}


def probe(base, tolerance):
    """Le contrôle se contrôle : chaque forme de l'erreur est prise, aucune forme juste ne l'est."""
    with tempfile.TemporaryDirectory() as root:
        for text, wrong in PROBES.items():
            with open(os.path.join(root, "Essai.cpp"), "w", encoding="utf-8") as f:
                f.write(text + "\n")
            if bool(faults(root, base, tolerance)) != wrong:
                raise SystemExit("check_couleurs.py se trompe sur : " + text)


if __name__ == "__main__":
    probe(*palette())
    found = faults(sys.argv[1] if len(sys.argv) > 1 else SOURCE, *palette())
    print("\n".join(found) or "couleurs : aucune valeur d'écran servie comme linéaire")
    sys.exit(1 if found else 0)
