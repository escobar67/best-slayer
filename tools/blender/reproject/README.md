# Repeindre un héros d'après ses planches

Rend la texture d'un modèle de héros fidèle à ses planches de référence, sans toucher au maillage, aux UV, au squelette
ni aux animations.

```
python3 -m pip install bpy opencv-python scipy pillow      # une fois
python3 tools/blender/reproject_reference.py <héros> <dossier de contrôle>            # essai : textures et aperçus
python3 tools/blender/reproject_reference.py <héros> <dossier de contrôle> --apply    # écrit dans le GLB du héros
<godot> --headless --path . --import                                                  # réimporte le GLB
```

Héros : `fantassin`, `breche`, `severe`, `demain_9` (réglages dans `heroes/<héros>.json`).
Puis, pour le Fantassin, `python3 tools/blender/build_fantassin_lames.py <dossier>` (croix de lames du dos) et, pour
Sévère, `python3 tools/blender/build_severe_epines.py` (épines de l'épaule). Les deux se relancent sans doublon.

## Lire le dossier de contrôle

- `<héros>_calage_<vue>.png` : contour du modèle (vert) sur la planche (rouge). Un recouvrement sous 0,85 demande de
  vérifier la découpe `x` de la vue.
- `<héros>_apercu_avant.png`, `_apercu_apres.png`, `_apercu_trois_quarts.png` : le modèle sans éclairage.
- `<héros>_albedo.png`, `<héros>_emission.png` : les textures écrites par `--apply`.

## Réglages d'un héros

| Clé | Rôle |
|---|---|
| `views` | Planches utilisées : `name` (`face`, `dos`, `profil_gauche`, `profil_droit`), `image`, découpe `x`, `priority`, `power` (plus haut : la vue ne peint que ce qui lui fait face), `z_ranges` (tranches de hauteur où la vue sert) |
| `old_texture` | Texture d'origine : sert à reconnaître les matières et à remplir ce qu'aucune planche ne montre |
| `fill` | Absent : les zones non vues prennent la couleur de voisins repeints (texture d'origine inutilisable). `"recolor"` : elles gardent leur ancien dessin, ramené aux teintes de la planche (texture d'origine juste de forme) |
| `confidence_floor` | Sous cette confiance, un texel est rempli plutôt que peint |
| `emission` | Détails lumineux : plage de teinte, saturation et valeur minimales, part d'auto-éclairage `fill` |
| `apply` | Matériau du GLB à repeindre (nom ou indice), rugosité, force d'émission |

Vérifier ensuite en jeu : `tools/qa/capture_modeles.gd` (planche neutre) et `tools/qa/capture_modeles_jeu.gd` (caméra de
jeu), fichiers dans `production/qa/evidence/modeles-*.png`.
