# Journal de passation — Claude ↔ Codex

> À lire au début de chaque session, à mettre à jour à la fin. Règles : `AGENTS.md`.

## Version de référence
- `main` = la version la plus avancée (4 héros, modèles/animations, forge, augments, arène La Fonderie).
  Depuis 2026-11-11 : `main` pointe sur l'ancienne `claude/fusion-2026-11-11` (cf61ee8).
  L'ancien `main` est gardé dans `backup/main-avant-fusion` (f33f8ad) : ne pas l'utiliser pour travailler.
- **État du dépôt distant** : le push de `main` (force-with-lease) et de `backup/main-avant-fusion` doit être fait
  par Juan David tant que ce n'est pas écrit « poussé » ici. Vérifier avec `git status -sb` avant de travailler.
- Ne plus travailler sur `claude/dev-2026-11-10*`, `claude/dev-2026-11-11`, `claude/reprise-2026-11-09` :
  anciennes lignes, déjà intégrées ou abandonnées.

## Fait
- 2026-11-11 (Claude) : HUD de combat (bas centre, icônes, haut/coins, alerte de vie basse), chiffres de dégâts
  colorés, Tableau des records avec historique et graines, confirmation avant d'écraser une partie suspendue,
  profil v2 (migrations, verrou, secours, suspension atomique).

- 2026-11-11 (Claude) : DA du héros sur dash/ultime/boomerang (`src/vfx/dash_trail.gd`, `hero_ghost.gdshader`), arc d'épée
  (`sword_arc.gd`), attaque de dash « percée » (`fantassin.json` > `dash_attack`), hitbox cylindre du joueur,
  nouvelle épée (`tools/blender/build_fantassin.py`), arène La Fonderie d'après le moodboard (`src/levels/arena/`),
  4 modèles 3D d'ennemis TRELLIS décimés (`assets/models/enemies/enm_*.glb`, `enemy_shapes.gd`, `enemy_motion.gd`),
  musique locale de test (`music_service.gd`, fichier ignoré par git, ne jamais publier).
  Reste à valider en jeu par Juan David. À faire : renommer Rouillard→Faucheur, Cracheur→Tireur, Bastion→Tank ?

## En cours
- (rien)

## À reporter depuis l'ancienne ligne (Claude, 2026-11-10/11) — pas encore dans la version de référence
- Vagues : composition par budget, vagues spéciales, anneau d'apparition (`wave_composer`, `wave_schedule`, `spawn_placer`
  existent déjà comme modules mais ne sont pas branchés dans `wave_manager.gd`).
- IA ennemie : squelette à phases, télégraphes, ciblage par menace, Élites/affixes.
- Boss scriptés : jauge de déséquilibre, phases sans saut de seuil, sélection d'attaques en ticks.
- Arrêt sur image, secousse de caméra, mode photosensibilité.
- Les tests d'intégration correspondants sont rangés dans `production/port-pending/` (à remettre dans `tests/`).

## Ne pas toucher sans en parler
- `assets/models/`, `assets/animations/`, `design/art/animation-workshop/` (travail visuel et d'animation de Codex).
