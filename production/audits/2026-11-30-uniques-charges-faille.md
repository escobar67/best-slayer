# Uniques, attaques chargées et Faille — 30 novembre 2026

## Changements jouables (données v88)

Les Uniques générés conservent leur nom et leurs statistiques aléatoires, mais leur effet est désormais lié à la compétence du héros. Un seul Unique peut toujours être pris par partie.

| Héros | Effet garanti de son Unique |
| --- | --- |
| Fantassin | Le rappel manuel réussi de la lame principale projette quatre nouvelles lames devant lui. Un second rappel ne recrée pas ces lames. |
| Brèche | Le premier coup non périodique encaissé pendant sa garde déclenche une onde autour de lui. Une seule onde par garde. |
| Sévère | Son Sceau de braise explose après sa dernière pulsation, même sans le déclencher avec les croissants. Les pulsations restantes ne sont pas comptées une seconde fois. |
| Demain-9 | Revenir à son ancre provoque une explosion là où elle se trouvait juste avant le retour. |

Les valeurs viennent de `loot_items.json > special_params` et des compétences existantes. Les noms seuls ne permettent pas de reconnaître un effet : lire la description de la carte.

## Attaques chargées

- Fantassin : pleine charge 48 → 72 dégâts bruts ; Brèche : 40 → 64 ; Demain-9 : 34 → 54, avec son écho existant.
- Sévère : tire **devant elle**, conformément à la précision de Juan David. Nombre de projectiles = 2 + bonus de croissants possédés ; ce n'est plus le bonus de tessons du finisher.
- Les projectiles de Sévère traversent les ennemis (une touche par ennemi et par projectile), puis explosent à la fin des 9 m de trajet ou contre un mur. Charge minimale → pleine : impact 14 → 28, explosion 16 → 40, rayon 1,5 m. Le nombre reste le même pendant la charge ; c'est la puissance qui augmente.
- Les niveaux et objets de dégâts étaient déjà raccordés via `_hero_opts` et `damage_multiplier`. Un test de combat sur les quatre héros vérifie désormais cette transmission sur les paquets des attaques chargées, explosion de Sévère comprise.

## Faille

La récompense existante est **40 or + 1 poussière de Faille + choix rare ou mieux**, pour chaque héros vivant après la victoire de la vague renforcée. L'ancien texte promettait à tort un objet épique. L'invite utilise désormais les données réelles, chez l'hôte comme chez l'invité. Son texte est rehaussé et dessiné devant les effets lumineux pour rester lisible.

## Validation

- Tests d'intégration : effets des quatre Uniques, offre générée par héros, récompense de Faille, projectile supplémentaire et explosion de Sévère.
- Simulation des boss : les nouveaux effets sont comptés dans le modèle ; hypothèses de touches conservatrices (50 % des rappels/gardes, 65 % de présence de cible au retour de Demain-9). Ces estimations ne remplacent pas une partie humaine.
- Captures Forward+ sur RTX 4060 : cartes des quatre héros, tir puis explosions de Sévère avec cinq projectiles, texte de Faille dans l'arène (`production/qa/evidence/uniques-*-2026-11-30.jpg`).
- Suite complète locale Godot 4.7.2 : **2163/2163**, 305 suites, zéro échec GdUnit, code 0 (11 min 58 s). Les cinq tests de Faille ont aussi été rejoués après le réglage final de son invite. Le moteur headless émet encore des messages de matériaux du renderer dummy et de ressources restantes à la fermeture ; les captures graphiques ne montrent pas cette erreur de matériaux.

À essayer dans une **nouvelle partie** après livraison : obtenir l'Unique du héros, utiliser sa compétence et comparer charge courte/longue. Les nouveaux effets et leur intérêt tactique restent à apprécier par Juan David en conditions de jeu ; pas de session coop sur deux machines dans cette validation.
