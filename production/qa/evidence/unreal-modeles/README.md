# Preuves — import des 6 modèles de la mini-version Unreal (21/12/2026)

Unreal 5.9.0 (5.9.0-61469031+++UE5+Release-5.9), Visual Studio 2026 / MSVC 14.44, RTX 4060 (pilote 610.88).

## Rapports

- `import-modeles.json` : rapport de `unreal/tools/import_models.py`, après la correction de pose du Fantassin
  (`glb_rest_pose.py`). Les 6 modèles (Tireur compris) étaient « ok » sur échelle, pivot, clips, textures, matériaux et physique.
  **Méthode de hauteur / pivot** (`checks > echelle > methode`) : corps seul, c'est-à-dire la boîte des maillages
  skinnés du GLB importé en pose de repos (= pose de référence Unreal), armes accrochées aux os exclues. La boîte
  du SkeletalMesh Unreal est notée à côté (`boite_unreal_cm`) : pour le Fantassin elle va de -37,8 à 171,2 cm, car
  l'épée pend sous les pieds en pose de référence ; son haut (171,2 cm) concorde avec le corps seul.
- `materiaux-modeles.json` : rapport de `setup_materials.py` (maître `M_BS_Personnage` corrigé, 6 instances).

## Captures (1280×720, mode allégé : sans ray tracing, Lumen, ombres virtuelles ni Nanite)

- `captures-1846-avant-correction-pose/` : 1re série, AVANT la correction de pose. Le Fantassin y est enfoncé de
  86 cm. La mise en scène de l'ancien script est ratée (cadrage, contre-jour, sol absent sous les plans 3 et 4).
  Gardées comme preuve du défaut.
- `captures-1906-apres-correction-pose/` : série de vérification, APRÈS la correction. Le Fantassin est debout,
  pieds au sol. Les modèles ont le même sens d'import : avec un yaw de -90°, le héros est vu de dos
  (`camera-jeu.png`) et les ennemis lui font face. Restent deux défauts du script de capture :
  1. l'idle ne joue pas (pose de liaison : Faucheurs en T-pose, épée du Fantassin hors de la main) ;
  2. `alignement.png` et `profil.png` coupent le bas des modèles.
  Les deux sont corrigés dans `capture_models.py` (`play_animation`, cadrage calculé sur le plus grand modèle),
  mais cette correction n'a pas encore été revérifiée par une capture.

## Journal

- `journal-plantage-gpu.txt` : extrait du journal du plantage GPU de 18:38, provoqué par ma première capture
  (ray tracing actif, compilation du path tracing, DXGI_ERROR_DEVICE_REMOVED), puis de la capture sans plantage
  de 18:45 (`-dpcvars` sans ray tracing).

## Sens de marche

Les GLB importés regardent +Y d'Unreal à yaw 0, et les 6 modèles sont dans le même sens. Le code de jeu doit
tourner le maillage de **-90°** (`MESH_YAW_OFFSET` dans `capture_models.py`) pour qu'un acteur orienté +X
(l'avant d'Unreal) montre sa face.

## Relecture AAA (relecteur neuf, sans contexte) : 4,5/10, sous AAA

Points fondés, à reprendre :
- idle non joué (T-pose), épée du héros invisible ;
- alignement et profil coupés en bas, Pétard hors cadre ;
- héros absent de `boss.png` ;
- Tank à contre-jour sur `camera-jeu.png` ;
- Tank et Pétard n'ont qu'une texture de couleur, sans normale ni ORM (c'est le cas des GLB du jeu Godot) ;
- émission cyan du héros proche du bleu électrique réservé à la foudre (look du jeu Godot) : à trancher par la
  direction artistique.

Script corrigé pour les trois premiers points (`play_animation`, cadrage, plan du boss), mais pas encore revérifié.

Points écartés :
- les 941 cm du boss et les 186 cm du héros sont leurs tailles en jeu, voulues (`game_scale` 3,15 et 1,088 dans
  les JSON) ; l'échelle de l'asset (299 et 171 cm) est juste ;
- le « bloc flottant » de `profil.png` est la masse du boss, bras à l'horizontale, à 9 m de haut ;
- le fragment rouge est l'écharpe du Faucheur en T-pose.

## Relecture AAA finale (relecteur neuf) : assets 6,5/10, preuves 2,5/10, sous AAA

Corrigé ensuite dans les scripts, PAS encore revérifié sur le PC (le rapport `import-modeles.json` ci-dessus est
celui d'avant ces corrections) :
- lames du dos en StaticMesh à part, hors du héros → `glb_rest_pose.py` skinne épée et lames sur leur os (vérifié
  dans la VM : écart < 0,001 mm avec la pose du jeu ; épée de 22 à 88 cm au repos, plus sous les pieds) ;
- échelle et pivot comparaient le GLB à lui-même → verdict sur la boîte du SkeletalMesh Unreal ;
- triangles comptés (héros : 44 383 avec épée et lames, au-dessus des 25 k de l'art-bible) et 3 LOD Unreal ;
- textures d'ennemis plafonnées à 1024 px (`max_texture_size`) ;
- documentation (6 modèles, règle « Sens » en double) et chemin personnel retiré du journal.

Reste : nouvelles captures (Tireur, idle, planches boss et silhouettes) depuis la scène jouable ; choix de
direction artistique (rouges du Contremaître, normales et rugosité de Tank / Pétard / Tireur, cyan du héros).
