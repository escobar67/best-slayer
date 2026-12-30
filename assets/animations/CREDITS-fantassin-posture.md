# Crédits — posture de repos du Fantassin (2026-11-27)

`assets/animations/fantassin_posture.res` (idle + 5 variantes d'attente) est fabriqué par
`tools/art/fabriquer_posture_fantassin.gd` : poses-clés décrites par des cibles et résolues par `pose_builder.gd`.
**Aucune image d'animation des banques ci-dessous n'est copiée dans la ressource** : elles ont servi de référence
(clips reciblés sur le Fantassin par `tools/art/recibler_ual_fantassin.gd`, regardés, puis posture refaite à la main).
Crédit donné par courtoisie (CC0 n'en exige pas).

| Banque | Auteur | Licence | Source | Clips regardés | Gardé |
|---|---|---|---|---|---|
| Universal Animation Library (Standard) | Quaternius | CC0 1.0 (fichier `LICENSE` du dépôt) | https://quaternius.itch.io/universal-animation-library, copie glTF publiée sur GitHub : https://github.com/J-Ponzo/gltf-universal-animation-library (téléchargée le 2026-11-27, hors dépôt) | `Sword_Idle`, `Idle_Loop` | Référence de la garde basse et du repos (pieds, bras) ; `Sword_Idle` rejeté (accroupi, lame à l'horizontale) |
| Universal Animation Library 2 (Standard) | Quaternius | CC0 1.0 (licence annoncée par Quaternius ; la copie du PC, `.scratch/roster-motion/UAL2_Standard.glb` du 2026-11-10, n'a pas de fichier de licence) | quaternius.com / quaternius.itch.io (page « Universal Animation Library 2 » ; URL exacte non revérifiée, quaternius.com bloqué depuis la session) | `Idle_Rail_Loop`, `Idle_Shield_Loop`, `Sword_Block`, `Idle_No_Loop` | Idée de l'appui (canne) ; clips rejetés (poids sur une rambarde, bouclier, garde haute) |
| Universal Animation Library (Standard, FBX) | Quaternius | CC0 1.0 | https://github.com/IAFahim/quaternius.universalAnimationLibrary.standard | — | Téléchargée, non utilisée (même contenu que la copie glTF) |

Non utilisés : Mixamo (compte requis), banques payantes, génération par IA.

Les clips Mixamo d'origine du GLB (`idle`, `run`, attaques…) restent dans `chr_fantassin_anim.glb` ; seul le repos
change. **Écran de crédits du jeu à prévoir** : Quaternius (UAL, déjà utilisée pour l'ultime du Fantassin et les
clips de Brèche via `bake_roster_motion.gd`), ambientCG et Blender Studio (`tools/blender/fantassin_refonte/CREDITS-*`),
sons (`assets/audio/CREDITS.md`), polices (`assets/ui/fonts/CREDITS.md`).

## Modèle Tripo : clips de la UAL appliqués (2026-12-07)

Demande de Juan David (« trouve une nouvelle pose de base, elle est nulle ; applique les nouvelles animations ») :
sur le modèle Tripo, trois clips de la **Universal Animation Library (Standard)** de Quaternius (CC0 1.0) remplacent
ceux d'avant (`src/gameplay/player/hero_animator.gd > TRIPO_CLIPS`). Ces clips **sont** copiés (reciblés) dans les
ressources, ce que permet CC0 ; crédit donné par courtoisie.

| Rôle en jeu | Clip UAL | Remplace |
|---|---|---|
| Repos (pose de base) | `Sword_Idle` (garde d'épée basse, jambes écartées) | `posture/idle` (posture appuyée, jugée « nulle ») |
| Saut (en l'air) | `Jump_Loop` | `jump` Mixamo (montait les pieds jusqu'à 1 m au-dessus du saut réel) |
| Coup reçu | `Hit_Chest` | `hit` Mixamo |

Source : copie glTF « Godot Standard » publiée sur GitHub, https://github.com/J-Ponzo/gltf-universal-animation-library
(fichier `LICENSE` CC0, téléchargée le 2026-12-07, hors dépôt ; os Rigify `DEF-*`, lus par
`tools/art/recibler_ual_fantassin.gd`). Chaîne : `recibler_ual_fantassin.gd` (UAL → ancien squelette,
`assets/animations/fantassin_ual.res`) puis `tools/art/cuire_animations_tripo.gd` (→ squelette Tripo,
`assets/animations/fantassin_tripo_ual.res`, pieds recalés au sol). Autres clips reciblés et disponibles, non branchés :
`Idle_Loop`, `Jog_Fwd_Loop`, `Sprint_Loop`, `Walk_Loop`, `Roll`, `Sword_Attack`, `Jump_Start`, `Jump_Land`, `Hit_Head`,
`Death01`, `Punch_Jab`, `Spell_Simple_Shoot` (la main de la UAL tient l'épée à plat : course et attaques Mixamo gardées).
Course, attaques, dash, mort, lancer et ultime ne changent pas. Variantes d'attente (`posture/idle_*`) gardées.
UAL 2 et Mixamo : non accessibles depuis le cloud (téléchargement bloqué, compte requis).

## Clips dédiés du kit et de la locomotion (2026-12-09, audit AAA constat 9)

`assets/animations/fantassin_kit.res` (ancien squelette) puis `fantassin_tripo_kit.res` (modèle Tripo, en jeu) :
chaque pièce du kit a son geste, joué à vitesse 1 (`src/gameplay/player/hero_animator.gd > KIT_CLIPS`). Clips
**copiés** (reciblés, tranchés) depuis deux banques CC0 de Quaternius, téléchargées le 2026-12-09 sur OpenGameArt
(hors dépôt) ; crédit donné par courtoisie.

| Banque | Licence | Source | Clips → pièce |
|---|---|---|---|
| Universal Animation Library 2 (Standard) | CC0 1.0 (`License.txt` de l'archive) | https://opengameart.org/content/universal-animation-library-2 | `Sword_Regular_A` → coup 1 ; `Sword_Regular_B` → coup 2 ; `Sword_Regular_C` → Lame montante, Estoc chargé (tenue et fente) ; `Melee_Hook` → Moulinet ; `Sword_Dash_RM` → attaque en dash ; `Shield_Dash_RM` → dash ; `OverhandThrow` → Lame boomerang ; `Idle_Shield_Break` → gros coup reçu |
| Universal Animation Library (Standard) | CC0 1.0 (`License.txt` de l'archive) | https://opengameart.org/content/universal-animation-library | `Sword_Attack` → finisher ; `Jump_Start` → impulsion ; `Jump_Land` → réception ; `Hit_Chest` → coup reçu de face |

Démarrage et arrêt de course : composés par `tools/art/fabriquer_kit_heros.gd` (garde `Sword_Idle` ↔ course
Mixamo, buste penché, genoux fléchis). Chaîne : `recibler_ual_fantassin.gd` (UAL → ancien squelette, sur place) →
`fabriquer_kit_heros.gd` (tranches à vitesse 1, moment d'impact mesuré) → `cuire_animations_tripo.gd -- kit`.

## Clips dédiés du kit de Sévère, Demain-9 et Brèche (2026-12-10, audit AAA constat 9)

`assets/animations/{severe,demain_9,breche}_tripo_kit.res` (squelette Mixamo des modèles Tripo, en jeu) : chaque
pièce du kit a son clip, joué à vitesse 1 (`src/gameplay/player/roster_animator.gd > KIT_CLIPS`). Fabriqués par
`tools/art/fabriquer_kit_heros.gd` (généralisé depuis l'outil du Fantassin) à partir de la banque Mixamo déjà dans le
dépôt (`*_tripo_anims.res`, `*_banque`) et, pour Demain-9 et Brèche, de clips UAL reciblés directement sur le squelette
Mixamo (`recibler_ual_fantassin.gd --cible=<scène>`). Mêmes archives CC0 de Quaternius que ci-dessus (hors dépôt).

| Héros | Banque | Clips UAL → pièce |
|---|---|---|
| Sévère | — | aucun clip UAL : uniquement la banque Mixamo du héros (la robe reste portée par le tronc) |
| Demain-9 | UAL 1 et 2 (CC0) | `Shield_Dash_RM` → Élan (charge relâchée) ; `Roll` → Aller (compétence) ; `Slide_Exit` → Retour ; `NinjaJump_Land` → appui de l'ultime ; `Jump_Land` → réception ; `Idle_Shield_Break` → gros coup reçu |
| Brèche | UAL 1 et 2 (CC0) | `Jog_Fwd_Loop` → course (2026-12-30) ; `Push_Loop` → Poussée des remparts (charge relâchée) ; `NinjaJump_Start` → Bond ; `Melee_Hook` → attaque en dash ; `Sword_Attack` → Plongée (tenue et impact) ; `Sword_Block` → garde (tenue de charge, bouclier levé) ; `Spell_Simple_Enter` → préparation de l'ultime ; `Sword_Regular_C` → ultime ; `Jump_Land` → réception ; `Idle_Shield_Break` → gros coup reçu |
