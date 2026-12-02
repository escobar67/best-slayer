#!/usr/bin/env python3
"""Agrège les parties mesurées (`tools/balance/partie_mesuree.gd`) en un tableau Markdown.

Usage : python3 tools/balance/rapport_parties.py <dossier des .json> [> rapport.md]

Observe, ne juge pas : les cibles affichées en regard viennent des GDD (Gestion de partie F1 et F7, Boss scriptés,
tests `tests/balance/boss_ttk_test.gd`), à titre de repère.
"""
import json
import statistics
import sys
from collections import defaultdict
from pathlib import Path

CIBLES = {
    "durée totale": "25 à 30 min (F7)",
    "boss 1": "à 10:00 ou après la vague 8",
    "boss 2": "à 20:00 ou après la vague 16",
    "boss final": "25:00 à 27:00",
    "combat de boss mi-parcours": "60 à 90 s",
    "combat de boss final": "120 à 180 s",
}


def mmss(seconds):
    if seconds is None:
        return "—"
    seconds = int(round(seconds))
    return f"{seconds // 60}:{seconds % 60:02d}"


def moyenne(values):
    values = [v for v in values if v is not None]
    return statistics.mean(values) if values else None


def charger(dossier):
    parties = []
    for path in sorted(Path(dossier).glob("*.json")):
        with open(path, encoding="utf-8") as f:
            data = json.load(f)
        data["_fichier"] = path.name
        parties.append(data)
    return parties


def ligne_partie(p):
    bosses = p.get("bosses", [])
    debut = [mmss(b["start"]) for b in bosses]
    durees = [f"{b['duration']:.0f} s" for b in bosses]
    defaite = p.get("real_defeat") or {}
    vague_defaite = f"v{defaite['wave']} ({mmss(defaite['clock'])})" if defaite else "aucune"
    derniere = p["waves"][-1]["wave"] if p.get("waves") else 0
    return (f"| {p['hero']} | {p.get('skill', 'moyen')} | {p['seed']} | {p['result']} | {mmss(p['clock'])} | {derniere} "
            f"| {len(p.get('deaths', []))} | {vague_defaite} | {' / '.join(debut) or '—'} | {' / '.join(durees) or '—'} "
            f"| {p['final'].get('level', '?')} |")


def courbe(parties, cle, vagues=(1, 5, 8, 10, 12, 15, 18, 20)):
    """Moyenne d'une grandeur par vague, sur les parties données."""
    par_vague = defaultdict(list)
    for p in parties:
        for w in p.get("waves", []):
            par_vague[w["wave"]].append(w.get(cle))
    return {v: moyenne(par_vague.get(v, [])) for v in vagues}


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(2)
    parties = charger(sys.argv[1])
    if not parties:
        print("Aucune partie mesurée dans", sys.argv[1])
        sys.exit(1)
    print("## Parties mesurées\n")
    print("| Héros | Jeu | Graine | Fin | Horloge | Vague atteinte | Morts | Défaite réelle (3e mort) "
          "| Arrivée des boss | Durée des combats de boss | Niveau final |")
    print("|---|---|---|---|---|---|---|---|---|---|---|")
    for p in parties:
        print(ligne_partie(p))
    print("\nRepères des GDD : " + " ; ".join(f"{k} {v}" for k, v in CIBLES.items()) + ".\n")

    groupes = defaultdict(list)
    for p in parties:
        groupes[(p["hero"], p.get("skill", "moyen"))].append(p)
    vagues = (1, 5, 8, 10, 12, 15, 18, 20)
    for titre, cle, fmt in (("Durée de chaque vague (s)", "duration", "{:.0f}"),
                            ("DPS réel du héros pendant la vague", "dps", "{:.0f}"),
                            ("PV moyens d'un ennemi apparu", "enemy_hp_avg", "{:.0f}"),
                            ("Dégâts reçus pendant la vague", "taken", "{:.0f}"),
                            ("Morts pendant la vague", "deaths", "{:.1f}")):
        print(f"\n## {titre}\n")
        print("| Héros (jeu) | " + " | ".join(f"v{v}" for v in vagues) + " |")
        print("|---|" + "---|" * len(vagues))
        for (hero, skill), ps in sorted(groupes.items()):
            c = courbe(ps, cle, vagues)
            cells = [fmt.format(c[v]) if c[v] is not None else "—" for v in vagues]
            print(f"| {hero} ({skill}) | " + " | ".join(cells) + " |")

    print("\n## Horloge de début de vague (moyenne)\n")
    print("| Héros (jeu) | " + " | ".join(f"v{v}" for v in vagues) + " |")
    print("|---|" + "---|" * len(vagues))
    for (hero, skill), ps in sorted(groupes.items()):
        c = courbe(ps, "start", vagues)
        print(f"| {hero} ({skill}) | " + " | ".join(mmss(c[v]) for v in vagues) + " |")

    print("\n## Ce qui fait le plus de dégâts au héros (toutes parties, part du total)\n")
    total = defaultdict(float)
    for p in parties:
        for src, amount in p.get("taken_by_source", {}).items():
            total[src] += amount
    somme = sum(total.values()) or 1.0
    for src, amount in sorted(total.items(), key=lambda kv: -kv[1])[:8]:
        print(f"- {src} : {100 * amount / somme:.0f} %")


if __name__ == "__main__":
    main()
