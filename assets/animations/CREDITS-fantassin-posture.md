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
