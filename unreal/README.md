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
