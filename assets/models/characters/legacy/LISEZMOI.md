# Ancien Fantassin du jeu (avant v22) — sauvegarde de retour arrière

Modèle et textures du Fantassin utilisés en jeu jusqu'au 2026-11-27 (33 os, 10 clips Mixamo), et `fantassin_quaternius.res`
(clip d'ultime cuit sur cet ancien squelette).
Le dossier a un `.gdignore` : Godot ne l'importe pas, le jeu n'en charge rien (seuls `tools/art/fantassin_glb_jeu.py`,
`tools/art/recibler_ultime_fantassin.gd` et `tools/qa/verif_fantassin_v22.gd` le lisent).

Retour arrière (depuis la racine du dépôt) :

    git mv -f assets/models/characters/legacy/chr_fantassin_anim* assets/models/characters/

puis supprimer les `chr_fantassin_anim_*.webp` v22 restés à côté, remettre l'ultime d'origine
(`cp assets/models/characters/legacy/fantassin_quaternius.res assets/animations/`), mettre `"model_blade": false`
dans `assets/data/heroes/fantassin.json > weapon` (épée d'énergie) et rouvrir l'éditeur (réimport).
Plus simple : `git revert <commit de l'intégration v22>`.
Le script `tools/art/fantassin_glb_jeu.py` lit ce GLB pour recibler ses clips sur le squelette v22.
