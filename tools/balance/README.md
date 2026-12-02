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

## Calculs multijoueur (2026-11-21)

Voir `multijoueur/README.md`.
