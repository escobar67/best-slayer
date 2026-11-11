# Journal de passation — Claude ↔ Codex

> À lire au début de chaque session, à mettre à jour à la fin. Règles : `AGENTS.md`.

## Version de référence
- `main` = la version la plus avancée (4 héros, modèles/animations, forge, augments, arène La Fonderie).
  Depuis 2026-11-11 : la fusion Claude/Codex est la base commune ; intégration gameplay Codex issue de `5d291cc`.
  L'ancien `main` est gardé dans `backup/main-avant-fusion` (f33f8ad) : ne pas l'utiliser pour travailler.
- **État du dépôt distant** : `origin/main` vérifié à `5d291cc` ; commits d'intégration encore locaux, publication normale en cours après validation, sans réécriture d'historique.
- Ne plus travailler sur `claude/dev-2026-11-10*`, `claude/dev-2026-11-11`, `claude/reprise-2026-11-09` :
  anciennes lignes, déjà intégrées ou abandonnées.

## Fait
- 2026-11-11 (Codex) : modules de composition, rythme et placement des vagues branchés dans `wave_manager.gd`, annonces déclenchées en ticks, survivants et plafonds suivis par vague, état d'ancrage conservé à la suspension.
- 2026-11-11 (Codex) : IA commune à phases, ciblage par menace, séparation, interruptions, Élites et affixes intégrés dans `enemy_base.gd` et les quatre types ; identifiants Bastion/Pétard corrigés dans leurs scènes.
- 2026-11-11 (Codex) : sélection d'attaques, transitions et déséquilibre des boss raccordés aux modèles dans `boss_base.gd`, tirage intermédiaire stabilisé, silhouette et arme des boss préservées dès l'initialisation.
- 2026-11-11 (Codex) : HUD de compétence en vol et durée de vague raccordés, flashs du joueur et des ennemis reliés aux réglages, options de photosensibilité et taille des chiffres exposées, affichage des critiques corrigé.
- 2026-11-11 (Codex) : générateur d'Uniques commun utilisé par `item_database.gd`, noms et compteur sauvegardés via `rng.gd`, bonus multiplicatif de vie corrigé dans le budget de `loot_items.json`.
- 2026-11-11 (Codex) : tous les tests de `production/port-pending/tests/` réactivés ; 610 tests / 98 suites verts (rapport local 73), captures OpenGL inspectées dans `production/qa/evidence/integration-2026-11-11-*.png`, détails dans `production/qa/integration-gameplay-2026-11-11.md`.
- 2026-11-11 (Codex) : commits d'intégration validés localement sur `codex/2026-11-11-integration-gameplay`, fusion et publication normales sur `main` en cours ; prochaine étape : parties complètes pour le ressenti et l'équilibrage.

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
- Aucune tâche réservée.

## Prochaine étape
- Tester une partie complète avec chacun des quatre héros pour ajuster le rythme, les ressources de forge et la difficulté des boss après cette intégration.
- Les anciens tests en attente sont tous réactivés dans `tests/` ; détails et captures dans `production/qa/integration-gameplay-2026-11-11.md`.

## Ne pas toucher sans en parler
- `assets/models/`, `assets/animations/`, `design/art/animation-workshop/` (travail visuel et d'animation de Codex).
