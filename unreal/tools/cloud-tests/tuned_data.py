#!/usr/bin/env python3
"""Pose `unreal/BestSlayer/Data/reglages/` sur `assets/data/`, avec les règles de BSDataTuning.cpp.

Usage : tuned_data.py <racine du dépôt> <dossier de sortie>   écrit tous les JSON du jeu, réglages compris
        tuned_data.py <racine du dépôt> --check               contrôle seulement les réglages
Dans un <module>.fixture.sh : python3 "$BS_HERE/tuned_data.py" "$BS_REPO" "$BS_OUT/reglages", puis lire
"$BS_OUT/reglages/bosses.json" au lieu de "$BS_REPO/assets/data/bosses.json".
Les tests comparés à Godot (golden) lisent toujours assets/data seul.
Une faute de frappe crée une clé morte : --check exige `_nouveau` (liste de chemins à points) pour toute clé absente du jeu.
"""
import json
import pathlib
import sys


def merge(base, tuning):
    for key, value in tuning.items():
        if value is None:
            base.pop(key, None)
        elif isinstance(value, dict) and isinstance(base.get(key), dict):
            merge(base[key], value)
        elif isinstance(value, dict) and isinstance(base.get(key), list):
            merge_by_id(base[key], value)
        else:
            base[key] = value


def merge_by_id(rows, changes):
    """Liste d'objets à « id » : retouche chacun par son id, ajoute les inconnus à la fin, `null` retire."""
    for name, value in changes.items():
        if name.startswith("_"):
            continue
        at = next((i for i, row in enumerate(rows) if isinstance(row, dict) and row.get("id") == name), -1)
        if value is None:
            if at >= 0:
                rows.pop(at)
            continue
        if at < 0:
            rows.append({"id": name})
        merge(rows[at], value)


def check(base, tuning, declared, path, out):
    for key, value in tuning.items():
        where = f"{path}.{key}" if path else key
        if key.startswith("_") or any(where == d or where.startswith(d + ".") for d in declared):
            continue
        if not isinstance(base, dict) or key not in base:
            out.append(f"{where} : clé absente du jeu (faute de frappe, ou à déclarer dans _nouveau)")
        elif isinstance(value, dict) and isinstance(base[key], dict):
            check(base[key], value, declared, where, out)
        elif isinstance(value, dict) and isinstance(base[key], list):
            check({row["id"]: row for row in base[key] if isinstance(row, dict) and "id" in row}, value, declared, where, out)
        elif value is not None and kind(value) != kind(base[key]):
            out.append(f"{where} : {kind(value)} au lieu de {kind(base[key])}")


def kind(v):
    return "booléen" if isinstance(v, bool) else "nombre" if isinstance(v, (int, float)) else type(v).__name__


def main():
    repo, dst = pathlib.Path(sys.argv[1]), sys.argv[2]
    data, tuning = repo / "assets/data", repo / "unreal/BestSlayer/Data/reglages"
    errors = []
    merged = {p.relative_to(data): json.loads(p.read_text("utf-8")) for p in data.rglob("*.json")}
    for p in sorted(tuning.rglob("*.json")):
        rel = p.relative_to(tuning)
        if rel.parts[0] == "ui" and (repo / "assets" / rel).exists():  # listes d'images : assets/ui
            merged[rel] = json.loads((repo / "assets" / rel).read_text("utf-8"))
        changes = json.loads(p.read_text("utf-8"))
        if rel not in merged:
            errors.append(f"{rel} : aucun fichier de ce nom dans assets/data")
            continue
        found = []
        check(merged[rel], changes, changes.pop("_nouveau", []), "", found)
        errors += [f"{rel} > {e}" for e in found]
        merge(merged[rel], changes)
    if errors:
        sys.exit("Réglages Unreal à corriger :\n" + "\n".join(errors))
    if dst == "--check":
        return
    for rel, value in merged.items():
        out = pathlib.Path(dst) / rel
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(json.dumps(value, ensure_ascii=False), "utf-8")


if __name__ == "__main__":
    main()
