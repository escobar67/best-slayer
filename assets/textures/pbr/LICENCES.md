# Bibliothèque de matières PBR (CC0)

Toutes les textures de ce dossier sont sous licence **CC0 1.0** (domaine public) : usage commercial libre, sans
attribution obligatoire. On les cite quand même, par principe.

| Dossier du jeu | Source | Matière d'origine |
|---|---|---|
| `sol_dalles_chateau/` | ambientCG (https://ambientcg.com/a/Tiles130) | Tiles130, 2K JPG |
| `metal_plaques_rouille/` | ambientCG (https://ambientcg.com/a/MetalPlates013) | MetalPlates013, 2K JPG |
| `metal_grille_passerelle/` | ambientCG (https://ambientcg.com/a/MetalWalkway013) | MetalWalkway013, 2K JPG (`mask` = Opacity) |
| `porte_fer_rouille/` | Poly Haven (https://polyhaven.com/a/rusty_metal_02) | rusty_metal_02, 2K JPG (porte de forge, ferrures) |
| `porte_fer_forge/` | ambientCG (https://ambientcg.com/a/Metal038) | Metal038, 2K JPG (porte de forge, cadre) |
| `sol_dalles_cour/` | Poly Haven (https://polyhaven.com/a/stone_tiles_02) | stone_tiles_02, 2K JPG (sol de la Cour et du hub) |
| `pierre_blocs_medievaux/` | Poly Haven (https://polyhaven.com/a/medieval_blocks_02) | medieval_blocks_02, 2K JPG (pierre du Fanal, mobilier PvP) |
| `mur_chateau/` | Poly Haven (https://polyhaven.com/a/castle_wall_varriation) | castle_wall_varriation, 2K JPG (château lointain) |
| `debris_briques/` | Poly Haven (https://polyhaven.com/a/castle_brick_broken_06) | castle_brick_broken_06, 2K JPG (déblais du Fanal) |
| `pierre_grain/` | Poly Haven (https://polyhaven.com/a/rock_surface) | rock_surface, 2K JPG (grain des blocs de la Fonderie) |
| `mur_grand_appareil/` | Poly Haven (https://polyhaven.com/a/large_sandstone_blocks) | large_sandstone_blocks, 2K JPG (murs et arcades de la Fonderie) |
| `cuivre_patine/` | ambientCG (https://ambientcg.com/a/Metal047B) | Metal047B, 2K JPG (cuivre du Fanal) |
| `tissu_laine_caban/` | Poly Haven (https://polyhaven.com/a/caban) | caban, 2K JPG (drap de laine des bannières d'équipe du Débordement) |

Cartes : `albedo` (couleur), `normal` (format OpenGL, Y+), `rough` (rugosité), `ao` (occlusion), `height` (hauteur),
`metal` (métal), `mask` (1 = matière, 0 = trou). Licences : https://docs.ambientcg.com/license/ et https://polyhaven.com/license.

## Bibliothèque complète (PC de Juan David, hors dépôt)

Téléchargée le 2026-12-07 dans `best-slayer/.scratch/textures-cc0/` (618 Mo, ignoré par Git). Pour s'en servir,
copier la matière ici sous un nom de surface (`<surface>_<matière>/`) et ajouter sa ligne au tableau.

- ambientCG (`acg_<id>/`, 2K JPG) : Tiles130, PavingStones142, Road015C, Bricks108A, Granite002A, Marble016,
  Rock058, Ground065, MetalPlates013, MetalWalkway013, MetalPlates017A, Metal038, Metal050C, Metal048A (or),
  Metal008 (bronze), Metal047B (cuivre), Rust009, Fabric086, Leather030, Lava004, Lava001, Ice003.
- Poly Haven (`ph_<id>/`, 2K) : stone_tiles_02, concrete_floor_worn_001, granite_tile, castle_brick_07,
  medieval_blocks_03, rustic_stone_wall_02, cracked_concrete_wall, rock_face_03, rusty_metal_02, metal_plate,
  corrugated_iron, velour_velvet, rough_linen, brown_leather.
| `ardoise_toit/` | Poly Haven (https://polyhaven.com/a/roof_slates_02) | roof_slates_02, 2K JPG (pans de la flèche du Fanal) |

## Planches d'usure d'Unreal

`unreal/BestSlayer/SourceAssets/Usure/` (`relief.png`, `taches.png`, `casse.png`, `gravats.png`), cuites par `unreal/tools/arena/usure/cuire_usure.py`. Toutes les sources sont en CC0.

| Source | Ce qu'on en tire |
|---|---|
| Poly Haven, https://polyhaven.com/a/cracked_concrete | fissures (hauteur) |
| Poly Haven, https://polyhaven.com/a/rock_boulder_cracked | éclats (hauteur) |
| Poly Haven, https://polyhaven.com/a/concrete_floor_damaged_01 | taches (couleur) |
| Poly Haven, https://polyhaven.com/a/rubble | gravats au fond des trous (hauteur, couleur) |
| ambientCG, https://ambientcg.com/view?id=Leaking003 | coulures (opacité) |
| ambientCG, https://ambientcg.com/view?id=Metal053C | rouille (couleur) |
