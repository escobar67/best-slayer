# Best Slayer — Prototype « Arène »

## Hypothèse testée
Un combat 3e personne simple à prendre en main (combo, dash, lame boomerang) devient
**addictif et profond** quand on y ajoute : des attaques ennemies lisibles à esquiver,
des montées de niveau avec choix d'objets aléatoires, et des objets qui changent le gameplay.
Critère de réussite : un joueur extérieur dit « encore une partie ».

## Lancer
Ouvrir le projet dans Godot 4.7 → F5 (scène principale : `scenes/arena.tscn`).

## Contrôles
ZQSD bouger · Souris caméra · Clic G combo x3 · Clic D lame boomerang (re-clic = rappel)
· Espace saut · Shift dash · Échap libérer la souris · 1/2/3 choisir un objet · R relancer

## Équilibrage sans code (dossier `assets/data/`)
- `loot_items.json` : objets, raretés, poids de tirage, effets spéciaux, générateur d'Uniques
- `arena_waves.json` : composition des 5 vagues, difficulté, rythme d'apparition
- `progression.json` : courbe d'XP, relances par partie, portée de ramassage

## Statut
En cours. Contenu : 1 héros, 2 ennemis + 1 Élite, 5 vagues, 17 objets + Uniques procéduraux.

## Constats (à remplir après les tests de jeu)
-
