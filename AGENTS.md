# Règles de travail (Best Slayer)

> Pointé par `CLAUDE.md`. Claude et Codex suivent le même workflow de coordination.
> Le jeu doit toujours avancer dans la même direction, sans écrasement.

## Déclencheur « avance »

- Quand la demande est « avance », « avance encore », « avance sur <sujet> » ou « continue le jeu », charger le skill `bs-avance` avant de choisir une tâche. Dans Codex, lire [le point d’entrée Codex](.agents/skills/bs-avance/SKILL.md). Dans Claude, utiliser [.claude/skills/bs-avance/SKILL.md](.claude/skills/bs-avance/SKILL.md).

## 1. Une seule version de référence : `main`
- `main` est TOUJOURS la version la plus avancée du jeu (héros, modèles, forge, augments, arène, HUD…).
- Tout le monde part de `main`, jamais d'une vieille branche, jamais d'une copie locale ancienne.
- Début de session : `git fetch origin`, puis `git checkout main && git pull`, puis créer sa branche
  (`claude/<date>-<sujet>`).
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
  La VM de Claude n'a pas git-lfs : les `.blend` se poussent depuis le PC de Juan David.
- Jamais de push direct sur `main` : chaque outil pousse sa branche (`claude/...`, `codex/...`) et passe par une PR,
  fusionnée seulement quand la suite GdUnit4 complète a tourné et est verte (`bs-livraison` §6). Côté Claude Code,
  `.claude/hooks/validate-push.sh` bloque ce push (2026-12-02, feuille de route M0).
- Fichiers locaux jamais publiés : `assets/audio/music/_local/` (musique sous droits).
- Quand un outil termine, il écrit dans `production/HANDOFF.md` si ses commits sont poussés ou seulement locaux.

## 7. Coordination entre sessions : pas de doublon (leçon du 2026-11-12)
Le 2026-11-12, la tâche de nuit et une session de jour ont fait la même story (écrans de fin) chacune de son côté :
la réservation n'était écrite que dans le `HANDOFF.md` d'une branche, invisible depuis `main`.
- **Réserver = ouvrir une PR brouillon tout de suite.** Dès qu'une tâche est choisie, et avant d'écrire du code : créer la
  branche, y ajouter la ligne « En cours » du `HANDOFF.md`, pousser, puis ouvrir une PR **brouillon** vers `main` dont le
  titre commence par `[En cours]` et nomme la tâche (ex. `[En cours] hud-006 écrans de fin`). La PR brouillon est le
  registre visible par tous ; on retire `[En cours]` et le statut brouillon à la livraison.
- **Avant de choisir une tâche, lire ce qui n'est pas encore dans `main`** :
  `gh pr list --state open` (titre + branche), `git ls-remote --heads origin` (branches `claude/*` récentes),
  et le `HANDOFF.md` de chaque PR ouverte (`git show origin/<branche>:production/HANDOFF.md`). Une story, un système ou un
  fichier déjà présent dans une PR ouverte est **pris** : ne pas le refaire, choisir autre chose.
- **Partir du travail le plus récent.** S'il existe des PR ouvertes de Claude (`claude/*`) dont la suite de tests est
  verte, les fusionner dans `main` en premier (fusion classique, jamais de force push), puis partir de `main`. Si l'une
  est rouge ou en conflit, ne pas la fusionner : partir de `main`, ne pas toucher à ses fichiers, et le signaler.
- **Pour vérifier ce qui existe déjà, chercher dans le code**, pas seulement dans les stories : `git grep` du nom du
  système ou du fichier visé, sur `main` et sur les branches des PR ouvertes.
