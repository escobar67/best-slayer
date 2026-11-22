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

## Articulations : étape obligatoire avant d'intégrer un héros (2026-11-22)
Les poids de peau ne se calculent plus « au plus près de l'os » : chaque membre tournait d'un bloc (épaules et coudes
cassés, plaques tordues). Trois outils, à lancer dans cet ordre pour tout héros, quelle que soit l'origine de son
maillage (cette chaîne, un GLB généré, une sculpture) :

1. **Poids** : `python3 articuler_heros.py <héros.glb> <sortie.glb> --cibles=<cibles MakeHuman du héros>`
   (numpy + scipy, sans Blender). Le corps MakeHuman (CC0, poids peints à la main sur 163 os, `../makehuman/rigs/`) est
   mis aux mesures du squelette du jeu ; chaque sommet prend les poids du point du corps le plus proche, du même
   membre ; les plaques (matériau `plaques`) suivent un seul os. Seuls JOINTS_0 et WEIGHTS_0 changent dans le GLB.
   Cibles utilisées : Brèche `african-male-old:0.6,caucasian-male-old:0.4,universal-male-young-maxmuscle-averageweight:0.5` ;
   Sévère `caucasian-female-young:1.0,universal-female-young-averagemuscle-minweight:0.5` ;
   Demain-9 `asian-female-young:0.6,caucasian-female-young:0.4,universal-female-young-averagemuscle-minweight:0.7`.
2. **Poses du jeu** : `<godot> --headless --path . -s res://tools/qa/dump_poses_heros.gd -- <poses.json> [héros…]`
   (quelques secondes, sans rendu) : pose réelle de chaque os à 5 instants de chaque clip joué par le jeu.
3. **Planche de contrôle** : `python3 controle_articulations.py <héros.glb> <poses.json> <héros> <planche.png>`
   (bpy, Cycles). Options : `--clips=Idle_Loop:1,Sprint_Loop:1`, `--vues=q34,dos,buste,busteface,bustedos`, `--geo`
   (argile, sans texture : les plis et les trous se voient mieux), `--mesures` (chiffres seuls, 2 s). Le clip `repos`
   montre la pose de liaison. La planche se regarde à côté de la planche de référence du héros (vues bras baissés de
   `design/art/concepts/chr_<héros>_poses_v1.png`) : on n'intègre pas un héros dont la planche montre un membre
   détaché, un tube ouvert ou une plaque tordue.

Le test `tests/integration/heroes/heroes_skin_weights_test.gd` verrouille le résultat dans le jeu.
Limites connues : le squelette du jeu n'a ni clavicule ni os de torsion, et les épaules sont dessinées bras en croix ;
il reste une arête au sommet de l'épaule quand le bras descend. Le Fantassin (squelette Mixamo, maillage d'un seul
tenant) n'est pas traité : son épaulière se déforme tant que le modèle n'est pas refait.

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
