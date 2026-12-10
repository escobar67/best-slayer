# Pipeline Tripo → Godot (modèles 3D du jeu)

> Rédigé le 2026-12-06 à partir du Fantassin (PR 247), premier modèle Tripo intégré au jeu. Juan David veut refaire
> tous les modèles 3D du jeu via Tripo : cette procédure est la référence. Comportement vérifié sur le Fantassin
> seulement ; les parties « ennemis » et « boss » sont des déductions à confirmer au premier essai.

## Vue d'ensemble

| Étape | Qui / quoi | Outil | Sortie |
|---|---|---|---|
| 1. Générer | Juan David, sur Tripo (texture PBR + auto-rig) | Tripo | `xxx.glb` dans les fichiers du projet |
| 2. Contrôler | Claude | inspection du GLB (script Python, voir § 2) | rapport : os, matériaux, textures, taille |
| 3. Importer | Claude | `.glb.import` (échelle) | `assets/models/characters/chr_<id>_tripo.glb` |
| 4. Retoucher le GLB | Claude | `tools/art/patch_fantassin_tripo_glb.py` (à généraliser) | émission, double face, poids, textures 2K |
| 5. Cuire les animations | Claude | `tools/art/cuire_animations_tripo.gd` + `src/gameplay/player/rig_retarget.gd` | `assets/animations/<id>_tripo*.res` |
| 6. Scène Godot | Claude | `chr_<id>_tripo.tscn` (scène héritée du GLB) | AnimationPlayer, attaches (armes), méta `rig` |
| 7. Brancher | Claude | `TripoSwap.replace_model` (jeu), `TripoSwap.scene` (menus, hub) | le héros en jeu |
| 8. Vérifier | Claude | `tools/qa/mesure_pieds_fantassin.gd`, `capture_fantassin_eclats.gd`, `capture_cape_jeu.gd`, GdUnit4 | mesures, captures, tests verts |
| 9. Valider | Juan David, en jeu | — | fusion de la PR |

## 1. Générer sur Tripo (côté Juan David)

- Pose de départ en **A** ou **T**, bras **écartés du corps** : bras le long du corps = la cape, le tablier et les
  pans de tissu près des mains sont peints sur la main et les doigts par l'auto-rig (cause n° 1 des « éclats » du
  Fantassin).
- Demander le rig **humanoïde Mixamo** (noms `mixamorig:*`) : c'est ce que le reciblage sait lire.
- Générer **sans l'arme en main** quand c'est possible, ou l'arme comme objet séparé : une arme fondue dans la main
  ne peut ni être lancée, ni tourner, ni changer d'échelle.
- Garder l'image source à côté du GLB (même nom en `.png`) pour comparer.

## 2. Contrôler le GLB avant tout

Sur le Fantassin, le GLB Tripo avait : 1 seul maillage et 1 seul matériau, UV « en miettes » (des milliers d'îlots),
couleur et normales en 4096, rugosité/métal en PNG 4K, **pas d'émission**, matériau **simple face**, 65 os Mixamo
avec des **axes locaux différents** de nos anciens modèles, hauteur ≈ 1 unité (et non 1,75 m).
Points à relever à chaque nouveau GLB : nombre d'os et noms, ordre des enfants des os à plusieurs enfants (voir
§ 5, piège n° 1), hauteur, taille des textures, simple/double face, émission.

## 3. Importer (échelle)

- Échelle dans le `.glb.import` : `nodes/root_scale` + `nodes/apply_root_scale=true`. Le GLB sort alors à la bonne
  taille **sans échelle dans la hiérarchie** (une échelle sur un nœud se propage aux armes attachées). Fantassin :
  1,712844 pour que le haut du crâne soit à 1,754 m comme l'ancien modèle.
- Référence de taille : la hauteur de crâne de l'ancien modèle du même personnage (os `HeadTop_End`).

## 4. Retoucher le GLB (sans toucher au squelette)

`tools/art/patch_fantassin_tripo_glb.py` modifie le GLB **en place, en Python pur** (pas de Blender : un aller-retour
Blender réécrit les axes des os et casse les clips déjà cuits). Il ne change ni os, ni nœuds, ni l'ordre des sommets.
Il repart toujours du GLB non retouché (commit d'import), donc il est rejouable à l'octet près.

1. **Émission** : carte tirée de la couleur de base (texels de la couleur du héros, vifs et saturés), traits fins à
   100 %, grandes plages à 8 % (`--plage`) pour que le tissu ne s'allume pas en entier ; intensité `--emission-strength`.
   `Toon.stylize` la traite comme « détail lumineux peint ».
2. **Double face** : obligatoire pour toute cape ou tissu d'une seule épaisseur.
3. **Poids** : chaque os de membre a un rayon (`LIMB_RADIUS`, mesuré sur les sommets peints à plus de 90 % sur l'os) ;
   un sommet plus loin que ce rayon cède sa part au tronc le plus proche (hanches, rachis).
4. **Textures** : couleur et normales à 2048 (un héros fait ~250 px de haut à l'écran).
5. **Points parasites** : Tripo crible les tissus de petits points de la couleur vive ; `despeckle` (`--speck`, aire
   max d'une tache) les remplace par la médiane du tissu avant le calcul de la lueur. Fissures et plages gardées.

## 5. Cuire les animations

`tools/art/cuire_animations_tripo.gd` relit les clips de l'ancien modèle et les recible os par os
(`rig_retarget.gd`, orientation monde) en **clips natifs** du squelette Tripo : plus d'ancien modèle caché en jeu.
Recalages : pieds au sol image par image (`FOOT_ANCHOR`, `FOOT_GROUND`), corps jamais sous le sol (`NO_SINK`, mesuré
sur le maillage).

**Nouveaux clips depuis une banque** (2026-12-07) : `tools/art/recibler_ual_fantassin.gd` lit la UAL de Quaternius
(os mannequin ou Rigify `DEF-*`) vers l'ancien squelette, puis la cuisson les porte sur le squelette Tripo (bibliothèque
`ual`). Planches de comparaison : `tools/qa/capture_clips_tripo.gd`. Les mains de la UAL tiennent l'épée à plat :
garder les clips d'épée Mixamo pour la course et les coups, prendre la UAL pour le repos, le saut, les coups reçus.

**Pièges rencontrés (tous sur le Fantassin) :**
1. **« Premier enfant »** : l'ordre des enfants d'un os diffère d'un squelette à l'autre (Hips : Spine ou LeftUpLeg ;
   Spine2 : Neck ou LeftShoulder ; main : Thumb1 ou Index1). Viser un enfant différent tord de ~180° les sommets
   peints sur l'os : pan noir en pointe à la taille, poing à côté de la garde. Correctif : `AIM_CHILD` (enfant choisi
   par nom, le même des deux côtés).
2. **Proportions** : jambes plus longues ou plus courtes = pieds qui flottent ou s'enfoncent. Toujours mesurer
   (§ 8) et recaler.
3. **Clips sans piste de hanche** (ultime Quaternius) : flottent déjà sur l'ancien modèle.
4. **Pistes d'objets** (épée qui tourne, lancer) : à recalculer dans le repère de la nouvelle main.
5. **Pieds sur la pointe** (Demain-9, 2026-12-10) : un ancien pied sans os d'orteil est reporté tel quel ; s'il est
   pointé dans le repos de l'ancien clip, le pied Tripo reste sur la pointe dans tous les clips. Mesure :
   `tools/qa/mesure_pieds_heros.gd -- <scène> [clips]` (angle cheville → orteils, repos puis clip). Correctif :
   `flat_feet` dans `cuire_heros_tripo.gd` (décalage mesuré sur l'Idle, retiré de chaque image).

## 6. Scène Godot

`chr_<id>_tripo.tscn` = scène héritée du GLB + AnimationPlayer (`root_node` « .. ») + méta `rig = "tripo"` (lue par
`HeroAnimator.is_tripo`). Les pièces absentes du GLB (épée, lames du dos) se posent en **BoneAttachment3D enfant
direct du Skeleton3D**, nommé comme l'os, avec la pièce dessous sous son nom attendu par le code (`Epee`, `Lames`).
`tools/art/extraire_armes_fantassin.gd` sort ces pièces de l'ancien modèle en `.res` et calcule leur pose.
Chemin du squelette différent de l'ancien modèle : chercher les nœuds par nom (`find_child`), jamais par chemin.

**Arme générée à part** (épée du Fantassin, 2026-12-07) : `tools/art/epee_fantassin_tripo.py` (textures 2K : couleur,
émission tirée des veines cyan, ORM lu dans la couleur) puis `tools/art/epee_fantassin_tripo.gd` (maillage `.res` :
retourné vers +Y, mis à l'échelle de l'ancienne arme, fusée posée sur celle de l'ancienne pour garder la prise).
Piège : `emission_operator` doit être MULTIPLY avec une couleur d'émission blanche, sinon l'arme sort blanche unie.
Vérifier avec `tools/qa/capture_epee_tripo.gd` (gros plans de la main, lame la plus basse par clip).

## 7. Brancher

- Jeu : `TripoSwap.replace_model(model)` dans `player.gd` (remplace le nœud `Model`).
- Menus et hub : `TripoSwap.scene(ancien)`.
- Repli : `TripoSwap.ENABLED := false` remet l'ancien modèle et ses clips.

## 8. Vérifier (obligatoire avant la PR)

- **Sol** : `tools/qa/mesure_pieds_fantassin.gd` (hauteur des pieds de chaque clip, ancien contre nouveau ; 0 image
  sous −3 cm). Pour les clips couchés, mesurer le maillage (fait par la cuisson, `NO_SINK`).
- **Gros plans** : `tools/qa/capture_fantassin_eclats.gd` (cape, main, lames ; idle, course, attaques, dash, mort).
- **Caméra de jeu** : `tools/qa/capture_cape_jeu.gd` (arène, 5 ennemis : course, arrêt, dash, combo, repos).
- **Parcours** : `tools/qa/audit_parcours.gd -- 40 complete <id>` (aucune « SCRIPT ERROR »).
- **Tests** : `tools/run_tests.sh` (suite complète verte).
- Captures dans `production/qa/evidence/<id>-tripo-<date>/`.

## Ce qui se fait à la main aujourd'hui, et ce qui peut s'automatiser

| À la main aujourd'hui | Automatisable | Comment |
|---|---|---|
| Calcul de l'échelle d'import | Oui | Mesurer `HeadTop_End` ancien / nouveau et écrire le `.import` |
| Rayons des membres, couleur de la lueur | Oui | Mesure automatique (99e centile par os), couleur lue dans `assets/data/heroes/<id>.json` |
| Script de retouche propre au Fantassin | Oui | Un seul `patch_tripo_glb.py --hero <id>` avec un bloc de réglages par héros |
| Cuisson propre au Fantassin (chemins, bibliothèques) | Oui | `cuire_animations_tripo.gd -- <id>` avec la liste des bibliothèques lue dans les données du héros |
| Pose des armes et pièces absentes | En partie | Extraction automatique ; position fine à vérifier à l'œil |
| Scène `.tscn` | Oui | Générée par un outil (héritage du GLB, AnimationPlayer, méta, attaches) |
| Vérifications (pieds, captures, parcours, tests) | Oui | Un seul `tools/qa/verifier_modele_tripo.sh <id>` qui enchaîne tout et range les captures |
| Jugement visuel (éclats, lueur, silhouette) | Non | Captures relues par Claude, puis test en jeu par Juan David |

**Héros du roster (2026-12-07)** : `tools/art/patch_tripo_glb.py --hero <id> --src <GLB brut>` (réglages par héros) et
`tools/art/cuire_heros_tripo.gd -- <id> [mesure]` (échelle d'import, puis clips cuits depuis l'ancien modèle, préfixe
`mixamorig_` retiré). Scène `chr_<id>_tripo.tscn` = Rig (GLB tourné d'un demi-tour) + `RosterMotion` + pièces à part ;
branchée dans `hero_roster.gd > MODELS`. Vérifier : `tools/qa/capture_modele_tripo.gd` (planches), 
`tools/qa/capture_heros_tripo_jeu.gd -- <dossier> <id>` (caméra de jeu), `heroes_tripo_models_test.gd`.
Piège : un os absent de l'ancien squelette (jambes de Sévère, orteils, doigts) garde son repos ; le poser à la cuisson
(`pose`) ou reprendre un clip complet (`overrides`, clips UAL du Fantassin Tripo).

**Prochaine étape conseillée** : généraliser les outils du Fantassin en outils paramétrés par héros (lignes
« Oui » ci-dessus) avant le deuxième modèle. Les autres héros (Brèche, Sévère, Demain-9) ont des squelettes de 15 à
17 os sans doigts : leurs clips devront être reciblés depuis la banque (Quaternius, Mixamo) plutôt que depuis leurs
anciens clips. Les ennemis et les boss non humanoïdes ne passent pas par l'auto-rig humanoïde de Tripo : rig à prévoir
au cas par cas (pièces rigides séparées, comme le Tank, plutôt que peau).
