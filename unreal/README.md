# Best Slayer sur Unreal Engine

**Unreal Engine 5.9 est le moteur du jeu complet** (décision du créateur, 2026-12-22). Tout le jeu y est réécrit :
héros, ennemis, boss, arènes, vagues, objets, cartes, menus, sons, effets, réseau. Le jeu Godot (racine du dépôt) sert de
référence de comportement et n'est pas modifié.

## Dossier

| Chemin | Rôle |
|---|---|
| `BestSlayer/BestSlayer.uproject` | Le projet Unreal (ouvrir avec Unreal 5.9) |
| `BestSlayer/Source/BestSlayer/` | Code C++ du jeu |
| `BestSlayer/Source/BestSlayer/Private/Data/` | Lecture des JSON d'équilibrage du jeu Godot (`assets/data/`) |
| `BestSlayer/Source/BestSlayer/Private/Tests/` | Tests automatiques (`BestSlayer.*`) |
| `BestSlayer/Content/` | Assets Unreal (`.uasset`, `.umap`, en Git LFS) |
| `BestSlayer/Data/reglages/` | Réglages propres à Unreal, posés sur ceux de Godot (`-BSSansReglages` les coupe) |
| `tools/matin.ps1` | La commande du PC : `-Retour` fait tout |
| `tools/build-and-test.ps1` | Compilation + tests seulement |
| `tools/livrer.ps1` | Jeu empaqueté pour un testeur |
| `.gdignore` | Godot ignore ce dossier |

## Règles

- **Une seule source d'équilibrage** : les JSON de `assets/data/`. Unreal les lit au lancement
  (`Config/DefaultEngine.ini > DataDirectory`). Changer une valeur dans un JSON la change dans les deux versions,
  sauf si `Data/reglages/` la remplace.
  Pour s'écarter de Godot sans le modifier : `BestSlayer/Data/reglages/` (voir son README).
- Unités des JSON gardées telles quelles (mètres, secondes, ticks à 60 Hz) ; conversion à l'usage (`BSUnits`).
- Chemins `res://assets/…` des JSON → `/Game/BestSlayer/<Dossier>/…` (`BSAssetPaths`) : les assets importés
  suivent la même arborescence que dans Godot.
- Gameplay en C++ ; Blueprints seulement pour le réglage visuel.
- `.uasset` / `.umap` en Git LFS ; les cartes sont verrouillables (`git lfs lock`).

## Sur le PC

Prérequis : Unreal Engine 5.9 (Epic Games Launcher), Visual Studio avec « Développement Desktop en C++ » et
« Développement de jeux en C++ », Git LFS (`git lfs install`).

Tout préparer et tout vérifier, tous programmes Unreal fermés (c’est long ; ne pas toucher au PC quand le jeu s’ouvre) :

```powershell
cd C:\Users\escoj\Documents\best-slayer-neuf
git fetch origin
git checkout --detach origin/claude/project-thread-4xk2a2-cloud
git lfs pull
powershell -ExecutionPolicy Bypass -File unreal\tools\matin.ps1 -Retour
```

`matin.ps1 -Retour` compile, teste, importe modèles, matières, sons et décors, joue des parties, puis empaquette le jeu (`-SansLivrer` pour s'en passer).
Arrêté en route : relancer la même commande. Le bilan s'affiche à la fin et part sur la branche des preuves ; la suite est dans
`production/qa/a-juger-sur-pc.md`. Pour compiler et tester seulement : `unreal\tools\build-and-test.ps1`.

Puis ouvrir `unreal\BestSlayer\BestSlayer.uproject`.

## La Fonderie (arène)

Construite en C++ depuis `assets/data/arena_fonderie.json` et `arena_maps.json` (aucune valeur recopiée) :
`Source/BestSlayer/*/Arena/` (`ABSArenaActor`). Collisions identiques à Godot (sol, muret invisible à `half`,
2 socles sautables, 4 îlots), 13 points d'apparition, départ du héros, porte du boss, arcades et alcôves,
haut-fourneau, 8 feux de forge, éclairage de base. Repère : nord = +X, est = +Y (`BSArenaSpace`).

| Fichier | Rôle |
|---|---|
| `Data/arena_render.json` | Calibration propre à Unreal (énergies de Godot → lux / candelas, exposition, brouillard) |
| `tools/arena/build_fonderie.py` | Importe les textures CC0, crée les matériaux `MI_Fonderie_*` et la carte `L_Fonderie` |
| `tools/arena/validate-fonderie.ps1` | Compile, construit, lance `BestSlayer.Arena.*`, puis la validation en jeu |

Validation en jeu (`ABSArenaProbeGameMode`) : le héros (capsule et vitesse du Fantassin) court contre le muret, bute
sur un socle, saute dessus, glisse le long d'un îlot ; un ennemi part de chaque point d'apparition et contourne les
obstacles jusqu'au centre ; captures depuis la caméra de jeu. Résultats : `BestSlayer/Saved/ArenaProbe/`.

## La Cour des Astres Morts et l'observatoire (arènes)

Construits en C++ depuis `assets/data/arena_layout.json`, `arena_waves.json` et `arena_grade.json` : `Source/BestSlayer/*/Arena/Cour/`
(`ABSCourArenaActor`). Relief tiré par la graine de la partie et points de porte des vagues identiques à Godot, comparés à des cas
écrits par le jeu Godot. Cartes : `cour` (nuit), `cour_jour`, `astres_morts` (observatoire, hors des menus : `-BSMap=astres_morts`).

| Fichier | Rôle |
|---|---|
| `Data/arena_render_cour.json` | Conversion des lumières de Godot vers Unreal, brouillard, valeurs de l'observatoire |
| `tools/arena/cour/build_cour.py` | Sur le PC : textures, matières `MI_Cour_*`, cartes `L_Cour`, `L_CourJour`, `L_AstresMorts` |
| `tools/arena/cour/check_cour.py` | Au cloud : chaque matière lue par le C++ existe, chaque nœud HLSL compile (`pip install slangpy`) |
| `tools/arena/cour/preview_export.sh` + `preview_hlsl.py` | Au cloud : images du vrai décor avec le vrai HLSL, sans Unreal |

Lancer : `UnrealEditor.exe <uproject> "/Game/BestSlayer/Maps/L_Fonderie?game=/Script/BestSlayer.BSMatchGameMode" -game -NoLiveCoding -BSMap=cour -BSHero=severe -BSSeed=12`.

## Modèles 3D (étape 2)

Les modèles de la tranche (`tools/models.json`) : le **Fantassin** (corps Tripo, épée, lames et 53 clips,
préparé par `tools/heros/fantassin_sans_cape.py`, cape posée par `tools/heros/fantassin_cape.py` dans `tools/props/` ; Godot n'y sert plus ; aperçu sans Unreal :
`tools/heros/apercu.py` ; `models.json > budget` : 71 000 triangles au plus (corps et armes 53 000, cape 17 000) et cartes 4K, au-dessus de la norme, voulu), Faucheur, Tank, Pétard, Tireur et Contremaître (GLB Tripo du jeu).

Ajoutés pour la partie complète (Match) : **Sévère, Demain-9, Brèche** tels qu'en jeu (scènes `chr_<id>_tripo.tscn`
exportées par `tools/export_roster_glb.gd <id>` : banque reciblée, kit, incantation de Demain-9 ; clips et accessoires
listés dans `<nom>.clips.json`), leurs armes en pièces StaticMesh à part (`kind: static`) : éclats d'obsidienne de
Sévère tels qu'en jeu (`tools/export_severe_shards.gd`, le croissant du GLB est caché par le jeu), remparts de Brèche
(look de Brèche, ivoire forcé) ; **Mère-Crachat, Grand Recycleur, Astrarique** (GLB Tripo de
`bosses.json > <boss> > model > scene`) et les accessoires de boss (poids, œuf, cube, scie, crochet : `kind: prop`). `tools/check_models.py` (module cloud `modeles`)
contrôle sans Unreal que `models.json`, `presentation.json`, les JSON du jeu et les GLB s'accordent.

| Étape | Commande (racine du clone, éditeur Unreal fermé) | Sortie |
|---|---|---|
| 1. Préparer | `powershell -ExecutionPolicy Bypass -File unreal\tools\prepare-models.ps1` | `BestSlayer\SourceArt\` (hors Git) |
| 2. Importer + contrôler | `UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script=<abs>\unreal\tools\import_models.py -unattended -stdout` | `/Game/BestSlayer/Models/…`, `Saved\import-modeles.json` |
| 3. Matériaux | même commande avec `setup_materials.py`, plus `-AllowCommandletRendering` (obligatoire en 5.9) | `M_BS_Personnage`, `M_BS_Personnage_Pieces` (boss qui s'assemble), `M_BS_Personnage_Dissolution` (corps vaincus), `MI_<modèle>_<slot>`, `Saved\materiaux-modeles.json` |
| 4. Captures | `UnrealEditor.exe <uproject> -NoLiveCoding -ExecCmds="py <abs>/unreal/tools/capture_models.py"` (l'éditeur s'ouvre puis se ferme seul ; GPU partagé : voir l'en-tête du script pour les `-dpcvars` sans ray tracing) | `Saved\Captures\modeles\*.png` |

Règles :
- **Noms** (posés par `import_models.py`, stables pour le code) : `/Game/BestSlayer/Models/<dossier>/<nom>/SK_<Id>`,
  `SKEL_<Id>`, `PA_<Id>`, `Animations/<clip>` (ex. `…/chr_fantassin_tripo_jeu/Animations/kit__combo_1`). Chaque
  import repart d'un dossier vide (le contenu se régénère par les scripts).
- **Sens** : à yaw 0 les modèles regardent +Y ; le maillage se tourne de −90° dans l'acteur pour regarder +X.
- **Échelle** : assets à l'échelle 1 du GLB (1 m glTF = 100 cm). L'échelle du jeu (`models.json > game_scale` :
  `stature.scale` du héros, `contremaitre.model.scale` = 3,15) est appliquée par le code au composant, jamais
  dans l'asset : une seule source, les JSON.
- **Pivot** aux pieds (bas du maillage à z = 0), contrôlé à ±2 cm ; **hauteur** contrôlée à ±5 %. Un GLB exporté par Godot a une pose de liaison différente de la pose de repos : `glb_rest_pose.py` (lancé par
  `prepare-models.ps1`) les fait coïncider, sinon Unreal le pose enfoncé de 86 cm. Il skinne aussi à 100 % sur leur
  os les maillages seulement accrochés (épée dans la main, lames dans le dos) : sans cela Interchange 5.9 sortait
  les lames en StaticMesh à part, absentes du héros. Le contrôle `un_seul_maillage` échoue s'il reste un StaticMesh.
- **Contrôles** (`Saved\import-modeles.json`) : échelle et pivot jugés sur la boîte du SkeletalMesh **Unreal**,
  triangles et côté de texture contre l'art-bible § 8 (héros 25 k / 2048 px, boss 50 k ; ennemi 24 k / 2048 px, propre à Unreal),
  3 LOD générés par Unreal (`models.json > lods` : 1 pour les ennemis Tripo et les héros, que la réduction dégradait
  de près ; coût de 60 ennemis en maillage plein à mesurer sur PC). Un modèle en échec est nommé dans le rapport,
  l'import continue.
- **Maillages denses** (`models.json > dense` : Tank, Pétard, Tireur, Faucheur, Fissureur) : 15 à 22 000 triangles au lieu de 6 000, tirés des
  modèles d'origine par `tools/matieres/maillages_denses.py` (au cloud) dans `tools/dense/`, posés dans le GLB par `glb_dense_mesh.py`. Même
  squelette, mêmes UV, mêmes clips ; le GLB du jeu Godot ne change pas. Niveaux réduits : `models.json > lod_triangles` (5 000 et 1 800),
  relevés au rapport d'import (`checks > lod`, « a_verifier » si le moteur ne les suit pas).
- **Matière de près** (`Data/matieres.json`) : chaque corps a une planche de détail par matière (métal, peinture, tissu, chair, cristal), répétée à
  sa taille réelle et collée à la pose de repos, un masque (`tools/matieres/masques/`), des arêtes usées. Les boss ont en plus une carte de pièces
  posées à la main (`tools/matieres/pieces.json` → `pieces.py`) : soudures, tôles rapportées, griffures, coulures, cadrans, de 30 à 200 cm, lisibles
  depuis la caméra de jeu. Calcul : `tools/matieres/matiere.hlsl` ; nœuds : `tools/matiere_noeuds.py`. Trois niveaux : complet (boss, héros),
  simple (`niveau: simple`, ennemis ordinaires ; tout le monde en qualité Moyenne), éteint (qualité Basse, ou corps lointain). Régler : éditer
  `matieres.json` ou `pieces.json` (puis `pieces.py`), lancer `accorder.py <dossier des GLB préparés>` (au cloud, g++), puis `setup_materials.py`.
  Voir sans Unreal : `tools/matieres/vue.py` (rapide, quadrillé en cm) et `tools/matieres/apercu.py` (`--annonce`, `--coup`, `--fonte`, `--lieu radome`).
- **Finition commune** (`matieres.json > familles`) : bornes de rugosité, métal, luminance, saturation, les mêmes pour héros, ennemis, boss et
  décors. `tools/check_matieres.py` (module cloud `modeles`) refuse une matière (jugée après usure,
  crasse et poudre), une surface de décor hors de sa famille, ou une zone de corps qui a perdu sa couleur.
- **Relief** (Tank, Pétard, Tireur : couleur seule dans le jeu) : normales et rugosité cuites une fois par
  `tools/bake_relief.py` (Blender/bpy, réglages `models.json > relief`) dans `tools/relief/`, ajoutées au GLB par
  `prepare-models.ps1` (`glb_add_relief.py`). Recuire après un changement de réglage ou de texture.
  Détails chauds (`enemies.json > materials > <id> > warm_glow`, laiton du Tank, lave du Fissureur) : masque cuit par
  `tools/bake_warm_glow.py` (`tools/relief/<id>_warm.png`, même règle que `painted_look.gd > warm_mask`), ajouté en
  émission par `glb_add_relief.py` (`--warm-only` pour un modèle qui a déjà ses cartes) ; `setup_materials.py` signale
  un warm_glow sans émission. Tank et Tireur (`models.json > smooth_normals`) : normales soudées aux coutures
  d'UV par `glb_smooth_normals.py` (plis des îlots Tripo, vus comme des facettes).
- **Clips** : `required_clips` = ceux que le jeu joue ; noms du Fantassin `<bibliothèque>__<clip>` et
  correspondance pièce du kit → clip dans `SourceArt\characters\chr_fantassin_tripo_jeu.clips.json`
  (durées, boucles, instant d'impact).
- **Matériaux** : `M_BS_Personnage` (PBR glTF + réglages du rendu Godot : saturation sur les valeurs sRGB comme
  `Image.adjust_bcs`, teinte, luminosité, lueur, liseré, rugosité/métal/reflet par matériau). Les valeurs viennent des
  blocs `look` et `materials` des JSON, règles de `painted_look.gd` dans `tools/material_look.py` (matière cuite :
  la carte ; matière peinte : rugosité ≥ 0,75, métal ≤ 0,15, reflet 0,3). Conversions : reflet Unreal = 2 × s²
  (même F0 que Godot), luminosité appliquée à la teinte avant le passage en linéaire. Propre à Unreal :
  `models.json > look > roughness_min` (Contremaître, Grand Recycleur, Fissureur : carte cuite remappée
  lerp(min, 1, r), le facteur reste 1) et le liseré `presentation.json > readability` (remplace celui
  du jeu ; `albedo` = part de la teinte de la matière). Relancer `setup_materials.py` après un changement. Contrôle sans Unreal : `tools/check_materials.py` (module cloud `modeles`).
- **Cape du Fantassin** : pièce à part (matière `FANTASSIN_CAPE`), modelée par `tools/heros/fantassin_cape.py` dans `tools/props/chr_fantassin_tripo_jeu.glb` :
  patron, plis, os, poids et quatre cartes 2K, d'après le splash art ; doublure prune et pan de devant (sans simulation) compris. Refaire après un changement de `points` (`etoffes.json > heroes > fantassin`) ou de `fantassin_sans_cape.py`, puis
  `cloth-preview/bake_clips.py` et `prepare-models.ps1` ; l'ancienne cape est retirée d'abord. `free_arm` : la cape pend derrière le bras gauche, qui garde ses gestes
  et la soulève (`colliders`) ; `bs_lame_haut` et `bs_lame_bas`, repères rigides, la font passer sur la pointe basse de la lame gauche. `waiting` reste possible pour un corps sans cape.
  Deux os cuits dans les gestes : `bs_epauliere` (l'épaulière suit l'épaule sans entrer dans le cou ; la cape y est accrochée) et `bs_pan_g` (ourlet turquoise).
- **Étoffes** (cape du Fantassin, robe de Sévère, voile de Demain-9) : une seule fiche, `BestSlayer/Data/etoffes.json`,
  donne les chaînes d'os (`tools/glb_cloth.py`, lancé par `prepare-models.ps1`), leur simulation
  (`Hero/Control/BSHeroCloth`) et le vent de chaque arène. Points, zones ou chaînes changés : refaire les étapes 1 à 3 ;
  les autres valeurs se lisent au lancement. `check_models.py --etoffes <id> <glb>` échoue si une étoffe activée n'a pas
  ses os, s'étire en rideau (plus de 3 fois et de 6 cm) ou laisse des miettes. Tout corps de héros est habillé par
  `Hero/Control/BSHeroDress` (toi, tes alliés, le hub, le tutoriel). Aperçu sans Unreal, avec la vraie simulation :
  `tools/cloth-preview/render.py` (corps vivant compris ; `pres` en dernier argument : le dos de près). Clips, os ou chaînes changés : relancer aussi `tools/cloth-preview/bake_clips.py`,
  qui refait les vrais gestes joués par les tests `BestSlayer.HeroCloth`.
- **Chaîne et chute des boss** : la chaîne du Contremaître (`Presentation/BSChainSim`, posée par `BSBossChain`) pend, traîne
  et se lance avec ses propres maillons ; `bos_contremaitre_maillon` (préparé par `prepare-models.ps1`) lui donne ses
  maillons en plus, sinon l'ancienne chaîne dessinée revient. À leur mort, Contremaître, Mère-Crachat et Recycleur tombent
  de leur poids (`Presentation/BSBodyFall`, `bosses.json > model > ragdoll` et ses blocs dans `Data/reglages/`).

## Lancer le jeu

Lancer : ouvrir le projet (carte par défaut `L_Fonderie`, accueil puis partie complète, `BSMatchGameMode`) et jouer, ou
`UnrealEditor.exe <uproject> /Game/BestSlayer/Maps/L_Fonderie -game -NoLiveCoding`. Prérequis : modèles importés
(ci-dessus), carte construite (`build_fonderie.py`), puis matériaux de la scène :
`UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script=<abs>\unreal\tools\setup_play_materials.py -unattended -stdout`.

Commandes : ZQSD/WASD, souris, clic gauche (attaque), espace (saut), Maj gauche (dash) ; manette : sticks, X, A, B.
Entrée / Start relance en fin de partie. Réglages : `BestSlayer/Data/presentation.json` (modèles, corps de collision
des scènes Godot, clips, caméra). Partie de contrôle sans joueur (captures + mesure des images) :
`UnrealEditor.exe <uproject> "/Game/BestSlayer/Maps/L_Fonderie?game=/Script/BestSlayer.BSGameMode" -game -NoLiveCoding -BSAutoPlay -BSAutoPlayKeepAlive -BSSeed=7`
→ `BestSlayer/Saved/PlayReport/` (`play_report.json` + captures). Partie entière : `BSMatchGameMode`, et pour filmer la mort
d'un boss sans jouer toutes les vagues, `-BSBoss=contremaitre -BSFinalWave=1 -BSAutoPlayPower=4` (avec `-BSAutoPlay` seulement).

