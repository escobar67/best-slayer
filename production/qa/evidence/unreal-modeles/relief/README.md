# Relief cuit de Tank, Pétard et Tireur (22/12/2026)

Décision de Juan David (21/12) : générer le relief des ennemis Tripo qui n'ont qu'une texture de couleur.

- Cuisson : `unreal/tools/bake_relief.py` (Blender 5.3 / bpy, cloud), réglages `models.json > relief`, cartes
  commitées dans `unreal/tools/relief/` (1024 px). `prepare-models.ps1` les ajoute au GLB préparé
  (`glb_add_relief.py`) ; les GLB du jeu Godot ne changent pas.
- Normales : grandes formes (passe-bande de la peinture adoucie : bords de plaques, cerclages, rivets), détail fin
  faible, grain coulé léger. Rugosité : peinture satinée (0,72), arêtes usées plus lisses (0,42, usure cassée par un
  bruit), creux plus mats. Pas de métal (en glTF le métal prendrait la peinture brune comme reflet : arêtes noires).
- Faces inversées du maillage Tripo, mises à plat dans la carte : Pétard 1 %, Tank 3,8 %, Tireur 5,9 % des texels.
- Images : aperçus Blender Cycles (pas Unreal). `taille-camera-jeu.jpg` = paires avant/après à la taille de l'écran.

Relecture AAA (relecteurs neufs) : 6/10, puis 5/10, puis 6/10 ; corrections faites après la 3e (passe-bande,
force par modèle, anticrénelage, grain réduit), non relue.

À vérifier dans Unreal (PC) : sens du vert des normales (glTF = OpenGL), tangentes MikkTSpace importées,
scintillement en mouvement, rendu sous Lumen d'une peinture qui porte déjà un éclairage.
