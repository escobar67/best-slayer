# Outils d'équilibrage

Ces outils observent le jeu et ne décident rien : ils lisent `assets/data/` et le jeu lui-même sans rien modifier.

## Parties mesurées (2026-12-02)

`partie_mesuree.gd` joue une vraie partie complète de l'Arène (20 vagues, 3 boss) avec un bot, sans écran, environ
6 fois plus vite que le temps réel. Il écrit un fichier JSON avec, vague par vague, l'horloge, la durée, les
éliminations, les dégâts infligés et reçus, les morts, le niveau, le DPS réel du héros et les PV moyens des ennemis.
Pour chaque boss : l'heure d'arrivée, la durée du combat, les morts, la part du combat passée vivant et au contact
(à moins de 7 m), et le DPS au contact.

```
# une partie (Linux, Godot 4.7.2)
<godot> --headless --path . --fixed-fps 60 --audio-driver Dummy -s res://tools/balance/partie_mesuree.gd \
  -- fantassin 1 /tmp/mesures/fantassin_moyen_1.json jeu=moyen

# plusieurs parties, deux à la fois, chacune avec son profil joueur
tools/balance/lancer_parties.sh <godot> /tmp/mesures fantassin:1:moyen breche:1:moyen severe:1:moyen demain_9:1:moyen

# tableau Markdown de toutes les parties d'un dossier
python3 tools/balance/rapport_parties.py /tmp/mesures

# DPS sur cible unique prévu par le modèle de tests/balance/balance_model.gd, pour comparaison
<godot> --headless --path . -s res://tools/balance/dps_modele.gd
```

Le bot n'est pas un joueur humain. Le profil `jeu=moyen` va au contact (ou garde ses distances pour un héros à
distance), frappe en continu par appuis brefs, lance compétence et ultime dès que possible, recule 0,75 s quand il perd
plus de 25 % de ses PV en une seconde et longe un obstacle qui le bloque. Il ne lit aucun télégraphe, n'utilise ni la
forge ni les autels, et prend la carte la plus rare de chaque offre. Le profil `jeu=habile` esquive en plus d'un dash
latéral chaque préparation d'attaque proche (0,2 s de réaction) ; dans les mesures du 2026-12-02, il n'a pas fait
mieux que `moyen`.

Ce que ces mesures permettent de juger : le rythme de la partie (heure des boss, durée des vagues), l'ordre de grandeur
de la puissance réelle face au modèle, et surtout les **écarts entre héros**, puisque le même bot joue les quatre.
Ce qu'elles ne permettent pas de juger : le nombre de morts d'un humain (le bot meurt bien plus), et tout ce qui dépend
du placement fin (le bot recule parfois contre un mur ou dans une zone dangereuse).

Les morts ne terminent pas la mesure : la partie reçoit autant de vies que nécessaire, et la défaite réelle
(3e mort en solo) est notée à son heure dans `real_defeat`.

## Banc d'essai au mannequin (2026-12-02, refait le 2026-12-08)

`banc_mannequins.gd` mesure dans le jeu les dégâts de chaque kit, au niveau 1 sans objet ni ultime. Cinq essais :

| Essai | Ce qu'il mesure |
|---|---|
| cible | DPS sur une cible au gabarit du Contremaître (boss) |
| groupe | DPS sur 8 mannequins serrés et figés |
| vague | DPS sur 8 mannequins étalés et figés (affiché seulement) |
| meute | DPS sur 8 Faucheurs aux PV sans fin qui convergent sur le héros, qui reste sur place |
| nettoyage | secondes pour tuer une vraie vague (10 Faucheurs, 2 Tanks, PV réels) qui converge |

Dans la meute et le nettoyage, le héros ne subit aucun dégât (comme au hub) : on mesure ses coups, pas sa survie.
Les gemmes d'XP sont retirées (pas de montée de niveau pendant l'essai).

Le bot joue plusieurs **tactiques** par héros (`TACTICS`) :

| Tactique | Héros | Geste |
|---|---|---|
| base | tous | clic toutes les 9 images, compétence toutes les 61 (bot du 2026-12-02) |
| charge | tous | clic maintenu jusqu'à pleine charge, relâché (Estoc, Poussée, Éventail, Élan) |
| rappel | Fantassin | rappelle la lame 18 images après le lancer, la relance dès qu'elle est prête |
| plongeon | Fantassin, Demain-9 | saut, clic en l'air (Estoc plongeant, Piqué), puis clic |
| belier | Brèche | dash vers la cible avec un clic pendant le dash (onde à l'arrivée) |
| proche | Demain-9 | se tient plus près de la cible (l'élan de ses coups l'éloigne) |

Gestes communs : le Sceau de Sévère est visé au pied de la cible ; Brèche relance les remparts 6 images après
avoir posé sa garde (depuis l'audit du 2026-12-05, la garde interdit le combo) ; pendant le nettoyage, le bot contourne
un Tank qui lui fait face (son bouclier avant retire l'essentiel des coups).

Ce qui va dans `assets/data/heroes/<id>.json > balance > measured` :
- `boss_dps_l1` (cible, tactique base), réparti en `boss_melee_dps_l1` (combo + finisher) et `boss_skill_dps_l1` ;
- `wave_dps_l1` : moyenne de groupe et meute (tactique base) ;
- `clear_s_l1` : temps de nettoyage (tactique base) ;
- `expert_boss_dps_l1`, `expert_wave_dps_l1`, `expert_clear_s_l1` : meilleure tactique par essai (plafond de maîtrise).

Ces mesures recalent le modèle des tests (`tests/balance/balance_model.gd > calibration`), la jauge de déséquilibre
(`tests/unit/bosses/boss_stagger_kits_test.gd`) et le profil de dégâts par rôle (`heroes/roles.json >
damage_profile`, `tests/unit/heroes/heroes_balance_test.gd`). L'axe « wave » du profil lit le temps de nettoyage
quand `damage_profile.wave_metric` vaut `clear`, sinon `wave_dps_l1`. Relancer le banc après tout changement de kit.
Une passe complète prend environ 3 min 30.

```
<godot> --headless --path . --fixed-fps 60 --audio-driver Dummy -s res://tools/balance/banc_mannequins.gd \
  -- /tmp/banc.json [fantassin,severe] [secondes=20] [tactiques=base,charge] [trace]
```

Limites connues : le bot ne fuit pas et ne coince pas un Tireur qui recule (pas de Tireur dans le nettoyage) ; la
tactique « charge » ne joue que des charges pleines ; d'une passe à l'autre, quelques résultats varient de 1 à 3 %
(physique des ennemis qui convergent).

## Calculs multijoueur (2026-11-21)

Voir `multijoueur/README.md`.

## Simulateur du Débordement (PvP 2v2, 2026-12-16)

`pvp/debordement_sim.gd` joue des parties de Débordement au niveau des règles (fonctions pures du jeu + modèle
d'équipes `pvp/modele_equipes.json`), sans scène : environ 0,2 s par partie. `pvp/lancer_sim.gd` affiche le tableau par
profil, la matrice des stratégies d'invasion et le temps pour tuer le boss commun. Commandes, résultats et limites :
`pvp/RESULTATS.md`. Les scripts Python de `multijoueur/pvp/` sont plus anciens et ne suivent plus les règles du jeu.
