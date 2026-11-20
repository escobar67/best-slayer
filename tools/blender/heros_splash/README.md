# Héros refaits d'après les splash arts (Brèche, Sévère, Demain-9)

Chaîne qui a produit les modèles du 2026-11-20 (`assets/models/characters/chr_<héros>_rig.glb`).
Tout part de zéro : aucun ancien maillage n'est réutilisé, seuls les squelettes et les animations du jeu le sont.

## Étapes
1. **Pièces** (Python 3 + numpy, scipy, Pillow, opencv) : `python3 run9_<héros>.py <dossier de sortie>`
   (`<héros>` = `breche`, `severe`, `demain`). Écrit un `.npz` par pièce (corps, tête, yeux, cheveux, plaques, col, chaussures…),
   les textures et `pieces.json`.
2. **Assemblage dans Blender** (4.5) : dans la console Python de Blender, définir `HERO_DIR` (dossier de l'étape 1),
   `SRC_GLB` (le GLB du jeu, pour son squelette et ses animations) et `OUT_GLB`, puis
   `exec(open("assemble_fb.py", encoding="utf-8").read())`. Pièces sur le squelette, tissus simulés, un seul maillage, export GLB.
3. **Version jeu** : garder le nom du squelette d'origine (Brèche : `Breche_Rig.001`, sinon ses animations ne le trouvent plus),
   séparer les épines de Sévère sur l'os `Spine2` (objet `Epines`, verrouillé par `tests/integration/heroes/heroes_models_anim_test.gd`),
   alléger les plaques d'armure (décimation), puis exporter vers `assets/models/characters/`.
4. **Croissants de Sévère** : `python3 croissants_severe.py <sortie.glb> [aperçu.png]` (bpy). Même structure de nœuds que
   l'ancien `wpn_croissant_severe.glb` (`Croissant` > `Fragment`, `Fragment2`), lue par `src/gameplay/player/severe_crescents.gd`.

## Fichiers
- `heroes_fb.py` : classe `Hero` (corps en anneaux texturés depuis la référence T-pose HD, tête, cheveux, cols, mains).
- `face_fb.py`, `hair_fb.py`, `plates_fb.py`, `cloth_fb.py`, `shoe_fb.py`, `bodyref.py`, `build_hero.py` : visage, mèches,
  plaques d'armure, cape et tissus, chaussures, recalage planche → référence HD, utilitaires.
- `reperes/` : 478 repères MediaPipe du visage sur chaque référence (`<héros>.json`) et sur la tête MakeHuman (`mh_<héros>.npz`),
  scripts qui les produisent (`detect.py`, `mh_landmarks.py`), squelettes du jeu (`rigs.json`).
- Références : `design/art/trellis/<héros>_tpose_face.png` (face et corps), `design/art/concepts/chr_*_poses_v1.png` (dos, profil),
  `design/art/concepts/wpn_demain_9_sneakers_v1.png`, `wpn_severe_croissant_v1.png`. Tête de base : `tools/blender/makehuman/`.
- Variable `BS_ROOT` : racine du dépôt (par défaut, trois dossiers au-dessus de ce fichier).

## Méthode de la tête (ce qui a marché, voir `production/lecons.md`)
Visage calé dans la pose du dessin (menton levé : Brèche -15°, Sévère -12°), tête MakeHuman étirée d'un seul bloc
(`aniso`), puis remise droite. Ne pas retoucher le crâne ni les oreilles séparément. Contrôler la géométrie **sans texture**,
de profil et de dos. Cheveux : coque posée sur le crâne, épaisseur mesurée dans la tête droite et nulle à la lisière.
