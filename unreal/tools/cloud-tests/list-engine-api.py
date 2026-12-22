#!/usr/bin/env python3
"""Liste les API Unreal supposées par engine-shim et utilisées par le jeu.

Usage : list-engine-api.py <Source/BestSlayer> [Source/BestSlayer du dernier vert PC] > engine-shim/API-SUPPOSEES.md
Rapprochement par nom (pas par type) : un nom commun à deux classes compte une fois par en-tête.
"""
import re
import sys
from pathlib import Path

shim = Path(__file__).resolve().parent / "engine-shim"


def words(root):
	out = {}
	for f in sorted(list(Path(root).rglob("*.h")) + list(Path(root).rglob("*.cpp"))):
		t = re.sub(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"', " ", f.read_text(encoding="utf-8-sig"), flags=re.S)
		for w in set(re.findall(r"\b[A-Za-z_]\w{3,}\b", t)):
			out.setdefault(w, []).append(f.name)
	return out


game = words(sys.argv[1])
green = words(sys.argv[2]) if len(sys.argv) > 2 else game
own = set()
for f in Path(sys.argv[1]).rglob("*.h"):
	own |= set(re.findall(r"\b(?:class|struct|enum class)\s+(?:BESTSLAYER_API\s+)?(\w+)", f.read_text(encoding="utf-8-sig")))
CPP = set("class struct enum public private protected virtual static const constexpr override typename template return float double bool true false nullptr void int32 int64 uint8 uint32 uint64 operator explicit using namespace default delete inline requires auto final friend typedef this else while break continue switch case char sizeof define pragma once include TCHAR".split())
rows, new = [], []
for h in sorted(shim.rglob("*.h")):
	rel = str(h.relative_to(shim))
	if rel.startswith("selftest"):
		continue
	t = re.sub(r"//[^\n]*|static_assert\([^;]*;", " ", h.read_text(encoding="utf-8"))
	names = {n for n in re.findall(r"\b[A-Za-z_]\w{3,}\b", t) if n in game and n not in CPP and n not in own and "Shim" not in n}
	if not names:
		continue
	rows.append(f"- `{rel}` : " + ", ".join(sorted(names)))
	fresh = sorted(n for n in names if n not in green)
	if fresh:
		new.append(f"- `{rel}` : " + ", ".join(f"{n} ({', '.join(sorted(game[n])[:3])})" for n in fresh))
print("# API Unreal supposées par le contrôle du code moteur\n")
print("Écrit par `list-engine-api.py`. Les signatures ont été écrites de mémoire, sans les en-têtes d'Epic : le contrôle prouve que le code est cohérent avec elles, pas qu'elles sont celles d'Unreal 5.9.\n")
print("## À surveiller d'abord : utilisées pour la première fois depuis le dernier vert du PC\n")
print("Aucune compilation MSVC n'a encore confirmé ces noms. En cas d'erreur sur le PC, commencer ici.\n")
print("\n".join(new) or "- aucune")
print("\n## Toutes les API utilisées, par en-tête (les autres sont passées sur le PC au moins une fois)\n")
print("\n".join(rows))
