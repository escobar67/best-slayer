# Best Slayer sur Unreal Engine : mini-version

Réécriture de Best Slayer sur **Unreal Engine 5.9**, étape 1 : une tranche courte du jeu
(le Fantassin, La Fonderie, Faucheur / Tank / Pétard, le Contremaître). Le jeu Godot (racine du dépôt) reste la
référence et n'est pas modifié. Plan : `/mnt/project-files/unreal/plan-mini-version.md` (dossier du projet Claude).

## Dossier

| Chemin | Rôle |
|---|---|
| `BestSlayer/BestSlayer.uproject` | Le projet Unreal (ouvrir avec Unreal 5.9) |
| `BestSlayer/Source/BestSlayer/` | Code C++ du jeu |
| `BestSlayer/Source/BestSlayer/Private/Data/` | Lecture des JSON d'équilibrage du jeu Godot (`assets/data/`) |
| `BestSlayer/Source/BestSlayer/Private/Tests/` | Tests automatiques (`BestSlayer.*`) |
| `BestSlayer/Content/` | Assets Unreal (`.uasset`, `.umap`, en Git LFS) |
| `tools/build-and-test.ps1` | Compilation + tests sur le PC |
| `.gdignore` | Godot ignore ce dossier |

## Règles

- **Une seule source d'équilibrage** : les JSON de `assets/data/`. Unreal les lit au lancement
  (`Config/DefaultEngine.ini > DataDirectory`). Changer une valeur dans un JSON la change dans les deux versions.
- Unités des JSON gardées telles quelles (mètres, secondes, ticks à 60 Hz) ; conversion à l'usage (`BSUnits`).
- Chemins `res://assets/…` des JSON → `/Game/BestSlayer/<Dossier>/…` (`BSAssetPaths`) : les assets importés
  suivent la même arborescence que dans Godot.
- Gameplay en C++ ; Blueprints seulement pour le réglage visuel.
- `.uasset` / `.umap` en Git LFS ; les cartes sont verrouillables (`git lfs lock`).

## Sur le PC

Prérequis : Unreal Engine 5.9 (Epic Games Launcher), Visual Studio avec « Développement Desktop en C++ » et
« Développement de jeux en C++ », Git LFS (`git lfs install`).

```powershell
cd C:\Users\escoj\Documents\best-slayer-neuf
git fetch origin
git checkout claude/project-thread-4xk2a2
git lfs pull
powershell -ExecutionPolicy Bypass -File unreal\tools\build-and-test.ps1
```

Puis ouvrir `unreal\BestSlayer\BestSlayer.uproject`.

## Modèles 3D (étape 2)

Les 6 modèles de la tranche (`tools/models.json`) : le **Fantassin du jeu** (modèle Tripo, épée, lames et 53 clips,
exporté depuis la scène Godot `chr_fantassin_tripo.tscn` par `tools/export_fantassin_glb.gd` ; l'ancien
`chr_fantassin_anim.glb` n'est qu'un repli de dépannage), Faucheur, Tank, Pétard, Tireur et Contremaître (GLB Tripo du jeu).

| Étape | Commande (racine du clone, éditeur Unreal fermé) | Sortie |
|---|---|---|
| 1. Préparer | `powershell -ExecutionPolicy Bypass -File unreal\tools\prepare-models.ps1` | `BestSlayer\SourceArt\` (hors Git) |
| 2. Importer + contrôler | `UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script=<abs>\unreal\tools\import_models.py -unattended -stdout` | `/Game/BestSlayer/Models/…`, `Saved\import-modeles.json` |
| 3. Matériaux | même commande avec `setup_materials.py`, plus `-AllowCommandletRendering` (obligatoire en 5.9) | `M_BS_Personnage`, `MI_<modèle>_<slot>`, `Saved\materiaux-modeles.json` |
| 4. Captures | `UnrealEditor.exe <uproject> -NoLiveCoding -ExecCmds="py <abs>/unreal/tools/capture_models.py"` (l'éditeur s'ouvre puis se ferme seul ; GPU partagé : voir l'en-tête du script pour les `-dpcvars` sans ray tracing) | `Saved\Captures\modeles\*.png` |

Règles :
- **Noms** (posés par `import_models.py`, stables pour le code) : `/Game/BestSlayer/Models/<dossier>/<nom>/SK_<Id>`,
  `SKEL_<Id>`, `PA_<Id>`, `Animations/<clip>` (ex. `…/chr_fantassin_tripo_jeu/Animations/kit__combo_1`). Chaque
  import repart d'un dossier vide (le contenu se régénère par les scripts).
- **Sens** : à yaw 0 les modèles regardent +Y ; le maillage se tourne de −90° dans l'acteur pour regarder +X.
- **Échelle** : assets à l'échelle 1 du GLB (1 m glTF = 100 cm). L'échelle du jeu (`models.json > game_scale` :
  `stature.scale` du héros, `contremaitre.model.scale` = 3,15) est appliquée par le code au composant, jamais
  dans l'asset : une seule source, les JSON.
- **Pivot** aux pieds (bas du maillage à z = 0), contrôlé à ±2 cm ; **hauteur** contrôlée à ±5 %. Le GLB du Fantassin
  exporté par Godot a une pose de liaison différente de la pose de repos : `glb_rest_pose.py` (lancé par
  `prepare-models.ps1`) les fait coïncider, sinon Unreal le pose enfoncé de 86 cm. Il skinne aussi à 100 % sur leur
  os les maillages seulement accrochés (épée dans la main, lames dans le dos) : sans cela Interchange 5.9 sortait
  les lames en StaticMesh à part, absentes du héros. Le contrôle `un_seul_maillage` échoue s'il reste un StaticMesh.
- **Contrôles** (`Saved\import-modeles.json`) : échelle et pivot jugés sur la boîte du SkeletalMesh **Unreal**,
  triangles et côté de texture contre l'art-bible § 8 (héros 25 k / 2048 px, ennemi 10 k / 1024 px, boss 50 k),
  3 LOD générés par Unreal.
- **Relief** (Tank, Pétard, Tireur : couleur seule dans le jeu) : normales et rugosité cuites une fois par
  `tools/bake_relief.py` (Blender/bpy, réglages `models.json > relief`) dans `tools/relief/`, ajoutées au GLB par
  `prepare-models.ps1` (`glb_add_relief.py`). Recuire après un changement de réglage ou de texture.
- **Clips** : `required_clips` = ceux que le jeu joue ; noms du Fantassin `<bibliothèque>__<clip>` et
  correspondance pièce du kit → clip dans `SourceArt\characters\chr_fantassin_tripo_jeu.clips.json`
  (durées, boucles, instant d'impact).
- **Matériaux** : `M_BS_Personnage` (PBR glTF + réglages du rendu Godot : saturation, teinte, luminosité,
  lueur, liseré, échelles rugosité/métal). Les valeurs viennent des blocs `look` des JSON : relancer
  `setup_materials.py` après un changement.
- Non porté (à refaire côté Unreal) : chaîne vivante du Contremaître (`chaine_vivante.gd`, SpringBone),
  bras sous la cape et réaction au coup du Fantassin (modificateurs d'os Godot), variété de foule
  (`feedback.json > crowd_variety`).
