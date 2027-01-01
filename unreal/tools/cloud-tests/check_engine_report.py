"""Regroupe les diagnostics de check-engine.sh par fichier. Usage interne."""
import os
import re
import sys
from collections import defaultdict
from pathlib import Path

src, out = Path(sys.argv[1]), Path(sys.argv[2])
# Traités en erreur par la chaîne d'Unreal sous MSVC (ou par UHT) ; le reste n'est qu'une alerte.
FATAL = re.compile(r"\[-W(shadow[\w-]*|return-type|delete-incomplete|c\+\+11-narrowing|address-of-temporary|vla|mismatched-tags|unused-result|inconsistent-missing-override)\]")
LINE = re.compile(r"^(.*?):(\d+):(\d+): (fatal error|error|warning): (.*)$")


def named(path, line, col, text):
	"""clang tait le nom masqué : on le relit dans le source, à la colonne donnée (en octets)."""
	if not text.startswith("declaration shadows") or "uht_check" in str(path) or path.endswith(".h") and "/gen/" in path:
		return text
	row = Path(path).read_bytes().splitlines()[line - 1][col - 1:].decode("utf-8", "replace")
	return text.replace("declaration shadows", f"declaration of '{re.match(r'[A-Za-z_0-9]*', row).group(0)}' shadows", 1)


def read(path, only=""):
	seen = []
	for l in path.read_text(encoding="utf-8", errors="replace").splitlines():
		m = LINE.match(l)
		# Déclarations sans corps des faux en-têtes : pas une faute du code
		if m and only in m.group(5) and not re.match(r"declaration of '(struct|class|enum) ", m.group(5)) and "is used but not defined in this translation unit" not in m.group(5):
			seen.append((m.group(1).replace(str(src) + "/", ""), int(m.group(2)), "ERREUR" if "error" in m.group(4) or FATAL.search(m.group(5)) else "ALERTE", named(m.group(1), int(m.group(2)), int(m.group(3)), m.group(5))))
	return seen


found, order = {}, defaultdict(list)
for l in (out / "uht.txt").read_text(encoding="utf-8").splitlines():
	m = re.match(r"ERREUR (.*?):(\d+): (.*)", l)
	if m:
		found[(m.group(1), int(m.group(2)), "ERREUR", "[règle Unreal] " + m.group(3))] = 1
for log in sorted((out / "log").glob("*.log")):
	for d in read(log):
		found[d] = 1
# g++ ne garde que ce que clang n'a pas déjà dit à la même ligne
for log in sorted((out / "log").glob("*.gcc")):
	for p, n, k, t in read(log, "[-Wshadow"):
		if not any(q == p and m == n and "shadow" in u for q, m, _, u in found):
			found[(p, n, k, t)] = 1
for log in sorted((out / "log").glob("*.nopch")):
	missing = [d for d in read(log) if d[2] == "ERREUR" and d not in found and re.search(r"undeclared|incomplete type|unknown type|no type named|expected|file not found|no member named|inclure", d[3])]
	if missing:
		p, n, _, t = missing[0]
		found[(p, n, "ALERTE", f"[include] tient seulement grâce au PCH partagé : {t}")] = 1
# Un compilateur qui plante ou refuse ses options ne donne aucun diagnostic situé : ne jamais le prendre pour un succès
broken = []
partial = bool(os.environ.get("BS_SINCE"))   # contrôle rapide : seulement les unités touchées, sans la passe unity
total = len((out / "units.txt").read_text(encoding="utf-8").splitlines()) if partial else len(list(src.rglob("*.cpp")))
for f in list((out / "log").glob("*.rc")):
	rc, text = int(f.read_text() or 255), f.with_suffix("").read_text(encoding="utf-8", errors="replace")
	located = any(m and "error" in m.group(4) for m in map(LINE.match, text.splitlines()))
	if rc > 1 or rc == 1 and not located or "PLEASE submit a bug" in text:
		broken.append(f.stem)
if not (total or partial) or len(list((out / "log").glob("*.rc"))) != 3 * (total + 1) + (0 if partial else 1):
	broken.append(f"{total} .cpp trouvés, tous n'ont pas été contrôlés")
if broken:
	print(f"Outil en panne, résultat non fiable : {', '.join(broken[:5])}", file=sys.stderr)
	sys.exit(2)
alone = {(p, n, t) for p, n, _, t in found}
seen = set()
for p, n, k, t in [] if partial else read(out / "log" / "unity.txt"):
	# Un nom en double entraîne une erreur par usage : une alerte par nom et par fichier suffit
	key = (p, re.sub(r"\(.*", "", t))
	if k == "ERREUR" and (p, n, t) not in alone and key not in seen:
		seen.add(key)
		found[(p, n, "ALERTE", "[unity] " + t)] = 1
for p, n, k, t in found:
	order[p].append((n, k, t))
for p in sorted(order):
	print(f"\n{p}")
	for n, k, t in sorted(order[p]):
		print(f"  {k} {p.split('/')[-1]}:{n} {t}")
e = sum(k == "ERREUR" for _, _, k, _ in found)
print(f"\n{total} .cpp contrôlés : {e} erreur(s), {len(found) - e} alerte(s)")
sys.exit(1 if e else 0)
