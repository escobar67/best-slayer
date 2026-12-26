# Réglages propres à Unreal

Posés par-dessus `assets/data/` au chargement (`BSDataTuning`), sans changer le jeu Godot ni les tests qui comparent les deux jeux.

- Même chemin que le fichier du jeu : `reglages/bosses.json` complète `assets/data/bosses.json`.
- Les listes d'images d'`assets/ui/` suivent la même règle : `reglages/ui/cards/card_art.json` complète `assets/ui/cards/card_art.json`.
- N'écrire que les clés changées. Un objet se fond, une liste ou une valeur remplace, `null` retire.
- Une liste d'objets à `id` se retouche par id, sans la recopier : `"items": {"aimant_rouille": {"name": "…"}}`. Un id inconnu s'ajoute à la fin (à déclarer : `items.<id>`).
- Une clé nouvelle se déclare dans `"_nouveau": ["chemin.a.points"]` en tête du fichier, sinon le contrôle échoue (faute de frappe).
- Un comportement nouveau dans le code reste éteint tant que sa clé manque.
- Contrôle : `python3 unreal/tools/cloud-tests/tuned_data.py . --check`. En jeu, `-BSSansReglages` les coupe pour comparer.
- Tests du PC : ils tournent avec `-BSSansReglages`. Un test qui a besoin des réglages les lit au cloud (`$BS_OUT/reglages`).
