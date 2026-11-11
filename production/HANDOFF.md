# Journal de passation — Claude ↔ Codex

> À lire au début de chaque session, à mettre à jour à la fin. Règles : `AGENTS.md`.

## Version de référence
- `main` = la version la plus avancée (4 héros, modèles/animations, forge, augments, arène La Fonderie).
  Depuis 2026-11-11 : la fusion Claude/Codex est la base commune ; intégration gameplay Codex issue de `5d291cc`.
  L'ancien `main` est gardé dans `backup/main-avant-fusion` (f33f8ad) : ne pas l'utiliser pour travailler.
- **État du dépôt distant** : intégration Codex fusionnée et poussée sur `origin/main` à `052a143` le 2026-11-11 ; ce journal accompagne la publication, sans réécriture d'historique.
- Ne plus travailler sur `claude/dev-2026-11-10*`, `claude/dev-2026-11-11`, `claude/reprise-2026-11-09` :
  anciennes lignes, déjà intégrées ou abandonnées.

## Fait
- 2026-11-11 (Codex) : modules de composition, rythme et placement des vagues branchés dans `wave_manager.gd`, annonces déclenchées en ticks, survivants et plafonds suivis par vague, état d'ancrage conservé à la suspension.
- 2026-11-11 (Codex) : IA commune à phases, ciblage par menace, séparation, interruptions, Élites et affixes intégrés dans `enemy_base.gd` et les quatre types ; identifiants Bastion/Pétard corrigés dans leurs scènes.
- 2026-11-11 (Codex) : sélection d'attaques, transitions et déséquilibre des boss raccordés aux modèles dans `boss_base.gd`, tirage intermédiaire stabilisé, silhouette et arme des boss préservées dès l'initialisation.
- 2026-11-11 (Codex) : HUD de compétence en vol et durée de vague raccordés, flashs du joueur et des ennemis reliés aux réglages, options de photosensibilité et taille des chiffres exposées, affichage des critiques corrigé.
- 2026-11-11 (Codex) : générateur d'Uniques commun utilisé par `item_database.gd`, noms et compteur sauvegardés via `rng.gd`, bonus multiplicatif de vie corrigé dans le budget de `loot_items.json`.
- 2026-11-11 (Codex) : tous les tests de `production/port-pending/tests/` réactivés ; 610 tests / 98 suites verts (rapport local 73), captures OpenGL inspectées dans `production/qa/evidence/integration-2026-11-11-*.png`, détails dans `production/qa/integration-gameplay-2026-11-11.md`.
- 2026-11-11 (Codex) : commits d'intégration fusionnés et poussés sur `main` à `052a143`, branche de travail intégrée ; prochaine étape : parties complètes pour le ressenti et l'équilibrage.

- 2026-11-11 (Claude) : HUD de combat (bas centre, icônes, haut/coins, alerte de vie basse), chiffres de dégâts
  colorés, Tableau des records avec historique et graines, confirmation avant d'écraser une partie suspendue,
  profil v2 (migrations, verrou, secours, suspension atomique).

- 2026-11-11 (Claude) : DA du héros sur dash/ultime/boomerang (`src/vfx/dash_trail.gd`, `hero_ghost.gdshader`), arc d'épée
  (`sword_arc.gd`), attaque de dash « percée » (`fantassin.json` > `dash_attack`), hitbox cylindre du joueur,
  nouvelle épée (`tools/blender/build_fantassin.py`), arène La Fonderie d'après le moodboard (`src/levels/arena/`),
  4 modèles 3D d'ennemis TRELLIS décimés (`assets/models/enemies/enm_*.glb`, `enemy_shapes.gd`, `enemy_motion.gd`),
  musique locale de test (`music_service.gd`, fichier ignoré par git, ne jamais publier).
  Reste à valider en jeu par Juan David.
- 2026-11-11 (Claude, branche `claude/2026-11-11-impacts`, **commits locaux non poussés**) :
  étincelles d'impact (`src/vfx/impact_sparks.gd`, `feedback.json` > `sparks`) ;
  thème d'interface « métal peint » (autoload `UiTheme` = `src/ui/ui_theme.gd`, plaques générées par
  `tools/ui/gen_ui_plates.py`, polices OFL dans `assets/ui/fonts/`) appliqué au HUD, menu principal, pause, options,
  forge et cartes d'objet ; ennemis renommés partout : Rouillard → Faucheur, Cracheur → Tireur, Bastion → Tank
  (`bastion.*` → `tank.*`, anciens identifiants acceptés à la reprise via `wave_manager.LEGACY_TYPES`).
  613 tests verts. Prochaine étape : Juan David pousse la branche et la fusionne dans `main` ; écrans restants à habiller
  (hub 3D, sélection de héros, tableau de bord Tab, boîte de confirmation).

- 2026-11-11 (Claude, branche `claude/2026-11-11-ui-astrale`, **commits locaux non poussés**) : nouvelle direction
  visuelle décidée par Juan David = `design/art/PNG/` (« Cour des Astres Morts »). Interface refaite avec ces visuels :
  thème `src/ui/ui_theme.gd` (éclats de verre sombre, Cinzel), textures préparées par `tools/ui/import_astral_ui.py`
  dans `assets/ui/astral/`, logo et fond sur le menu, HUD selon la maquette (kills, vague, ressources en icônes, vie/XP),
  fonds sur montée de niveau, forge, victoire, défaite, choix du héros. L'ancien thème « métal peint » est retiré.
  613 tests verts. Reste : décor 3D de l'arène et du hub, héros et ennemis à rapprocher de cette direction ; réécrire
  l'art bible (note ajoutée en section 7) ; icônes de compétences du HUD.

- 2026-11-11 (Claude, branche `claude/2026-11-11-vfx-heros`, **commits locaux non poussés**, issue de
  `claude/2026-11-11-ui-astrale`) : effets des héros dans la direction « Cour des Astres Morts ». `src/core/fx.gd` :
  éclairs brisés (`beam`, paramètre `jag`), éclat d'impact au sol avec fissures lumineuses (`impact`, appelé par les
  anneaux brefs, soumis au budget de lisibilité), colonne de lumière (`pillar`, shader `assets/shaders/fx_pillar.gdshader`),
  éclairs rayonnants (`nova`). Ultimes des 4 héros (colonne + éclairs), charge d'ultime, montée de niveau, réapparition,
  dernier souffle, étincelles au dash. Marques de Rouille en losanges compacts (◆◇◇) au lieu de « ROUILLE III ».
  613 tests verts. Reste : effets propres à Brèche, Sévère et Demain-9 (seules les couleurs suivent la direction).

- 2026-11-11 (Claude, branche `claude/2026-11-11-vfx-heros`, **commits locaux non poussés**) : sound design refait.
  Les 27 événements sont montés par `tools/audio/build_sfx.py` (recettes : couches, filtres, transposition, réverbération
  de cour) à partir des banques Sonniss GDC 2026 et Flame Sound (zips dans Téléchargements, jamais dans le dépôt) ;
  50 variantes dans `assets/audio/sfx/<événement>_<n>.wav`, `audio.json` > `files`, AudioService tire une variante sans
  répétition. Niveaux réglés au calcul (RMS) : à valider à l'oreille par Juan David. Dépôt à garder privé (licence Flame
  Sound). Correctif : `levelup_ui._prewarm` ne plante plus si la scène est quittée pendant le préchauffage.

## En cours
- Aucune tâche réservée.

## Prochaine étape
- Tester une partie complète avec chacun des quatre héros pour ajuster le rythme, les ressources de forge et la difficulté des boss après cette intégration.
- Les anciens tests en attente sont tous réactivés dans `tests/` ; détails et captures dans `production/qa/integration-gameplay-2026-11-11.md`.

## Ne pas toucher sans en parler
- `assets/models/`, `assets/animations/`, `design/art/animation-workshop/` (travail visuel et d'animation de Codex).
