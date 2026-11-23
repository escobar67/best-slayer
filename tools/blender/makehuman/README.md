# Données MakeHuman (CC0)

Maillage de base `hm08` (`3dobjs/base.obj`) et cibles de forme (`targets/`) du projet MakeHuman, publiés sous licence
CC0 1.0 (voir `LICENSE.ASSETS.md`). Source : https://github.com/makehumancommunity/mpfb2 (`src/mpfb/data`).

Utilisés par `tools/blender/mh_head.py` et `tools/blender/build_hero_head.py` pour les têtes des héros. Seuls les
fichiers de données sont copiés ici (aucun code). Pour utiliser d'autres cibles : cloner le dépôt et pointer
`MPFB_DATA` sur son dossier `src/mpfb/data`, ou copier les cibles voulues ici en gardant leur chemin.

Cibles copiées (même chemin que dans MPFB2) : `macrodetails/` (homme jeune, homme âgé africain et caucasien, femme
jeune caucasienne et asiatique, femme jeune mince), `head/`, `chin/`, `cheek/`.

`rigs/` (ajout du 2026-11-22) : squelette par défaut (`default.mhskel`, 163 os) et ses poids de peau
(`default_weights.mhw.gz`), même licence CC0. Source : https://github.com/makehumancommunity/makehuman
(`makehuman/data/rigs`). Utilisés par `tools/blender/heros_splash/articuler_heros.py` pour les articulations des héros.

Cibles de corps ajoutées le 2026-11-22 dans `targets/macrodetails/` (même source que `rigs/`, CC0) : musculature et
corpulence (`universal-female-young-*`, `universal-male-old-*`, `universal-male-young-*`). Utilisées par
`tools/blender/heros_splash/corps_mh.py`, qui fait du corps MakeHuman le corps des héros.
