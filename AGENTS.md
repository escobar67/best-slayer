# Règles de travail communes — Claude et Codex (Best Slayer)

> Ce fichier est lu par Codex (`AGENTS.md`) et pointé par `CLAUDE.md` pour Claude.
> **Les deux outils suivent exactement les mêmes règles.** Juan David passe de l'un à l'autre
> (limite de crédits, préférence) : le jeu doit toujours avancer dans la même direction, sans écrasement.

## 1. Une seule version de référence : `main`
- `main` est TOUJOURS la version la plus avancée du jeu (héros, modèles, forge, augments, arène, HUD…).
- Tout le monde part de `main`, jamais d'une vieille branche, jamais d'une copie locale ancienne.
- Début de session : `git fetch origin`, puis `git checkout main && git pull`, puis créer sa branche
  (`claude/<date>-<sujet>` ou `codex/<date>-<sujet>`).
- Fin de session (tests verts) : fusionner dans `main` et pousser. Une branche qui reste ouverte des jours
  est ce qui a causé la divergence du 2026-11-11 (plus de 40 conflits) : à éviter absolument.

## 2. Ajouter, ne jamais écraser
- Ne jamais remplacer un fichier entier par sa propre version. Faire de petites modifications ciblées dans le
  fichier existant, en gardant ce que l'autre a fait.
- Si un système existe déjà sous une autre forme (même nom de fonction, même donnée), l'améliorer ou le brancher :
  ne pas en écrire un deuxième à côté.
- Ne pas supprimer ni remplacer un asset (modèle `.glb`, animation, image, son) sans le remplacer par mieux.
- Les fichiers très modifiés (`player.gd`, `wave_manager.gd`, `hud.gd`, `enemy_base.gd`) : petits commits,
  fréquents, pour limiter les conflits.

## 3. Avant de coder : lire le journal
- Lire `production/HANDOFF.md` : ce qui est fait, ce qui est en cours, ce qu'il ne faut pas toucher.
- Prendre une tâche = l'écrire dans « En cours » (avec son nom d'outil) AVANT de commencer ; la déplacer dans
  « Fait » à la fin. Cela évite que les deux outils fassent la même chose.

## 4. Qualité
- La suite de tests doit rester verte avant toute fusion dans `main`
  (`godot --headless -s -d --remote-debug tcp://127.0.0.1:0 res://addons/gdUnit4/bin/GdUnitCmdTool.gd -a res://tests --ignoreHeadlessMode`,
  code 101 sans échec = OK).
- Une fonctionnalité visible se vérifie en jeu ou par capture (`production/qa/evidence/`), pas seulement par des tests.
- Valeurs d'équilibrage dans `assets/data/`, jamais en dur dans le code.
- Commits en français, style Conventional Commits.

## 5. Fin de session : toujours laisser le journal à jour
Une phrase par ligne dans `production/HANDOFF.md` : quoi, où (fichiers), état, et la prochaine étape logique.

## 6. Garde-fous Git (leçons du 2026-11-11)
- Avant de commencer : `git status -sb` et `git branch -vv`. Si `main` local diverge de `origin/main`, ne rien coder :
  le dire à Juan David.
- Jamais de `push --force`, `reset --hard`, suppression de branche ou réécriture d'historique sans demande explicite.
  Pour remplacer `main`, garder d'abord l'ancien dans une branche `backup/...`.
- Jamais de copie de dossier ni de ZIP du projet comme « nouvelle base » : toujours une branche issue de `main`.
- Ne pas commiter `design/art/animation-workshop/*.blend` sans git-lfs actif (sinon on pousse un pointeur cassé).
  La VM de Claude n'a ni git-lfs ni accès GitHub : Juan David pousse depuis son PC.
- Fichiers locaux jamais publiés : `assets/audio/music/_local/` (musique sous droits).
- Quand un outil termine, il écrit dans `production/HANDOFF.md` si ses commits sont poussés ou seulement locaux.
