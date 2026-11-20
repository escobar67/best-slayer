---
name: "bs-livraison"
description: "Enregistrer proprement le travail sur Best Slayer : branche, commits, push, PR, fusion, journal, sans clic. À utiliser quand Juan David dit « commit », « pousse », « ouvre la PR », « fusionne », « enregistre sur GitHub », ou en fin de déroulé de bs-avance."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# bs-livraison — enregistrer proprement, sans clic

Ce skill vaut **autorisation explicite de commiter et pousser** sur une branche de travail (Juan David l'a demandé). Il ne vaut jamais autorisation de pousser sur `main`, de forcer, ou de réécrire l'historique.

## 1. Avant de commiter
1. `git status -sb` : lister ce qui change. Ne stager que les fichiers de la tâche (`git add <fichiers>`), jamais `git add -A` à l'aveugle.
2. Exclure et signaler si présents : `assets/audio/music/_local/`, `*.blend` sans git-lfs, `.env*`, `.claude/settings.local.json`, tout fichier de plusieurs dizaines de Mo.
3. Les hooks du dépôt (`validate-commit.sh`, `validate-push.sh`) s'appliquent. S'ils bloquent, corriger la cause ; ne jamais les contourner.

## 2. Branche
- Partir de `origin/main` à jour : `git fetch origin` puis `git checkout -b claude/<AAAA-MM-JJ>-<sujet-court> origin/main` (nom exigé par AGENTS.md).
- Si on est déjà sur une branche `claude/…` de la tâche, la réutiliser.

## 3. Commits
- Petits commits fréquents, un sujet par commit, **en français**, format Conventional Commits : `feat:`, `fix:`, `test:`, `docs:`, `refactor:`, `chore:`.
- Corps : quoi et pourquoi en deux lignes, puis la référence `Story: <ID>` ou `GDD: design/gdd/<fichier>.md`.
- Terminer chaque message par les lignes d'attribution demandées par la session (Co-Authored-By et Claude-Session).

## 4. HANDOFF
Mettre à jour `production/HANDOFF.md` dans le même lot : déplacer la tâche de « En cours » vers « Fait » (date, « Claude », fichiers, état, prochaine étape) et indiquer **« commits poussés sur la branche X, PR #N »** ou « locaux ». Ajouter, ne pas réécrire les lignes de l'autre outil.

## 5. Pousser et ouvrir la PR
1. `git fetch origin`. Si `origin/main` a avancé : `git rebase origin/main` ou `git merge origin/main` sur la branche de travail (pas de force). En cas de conflit : s'arrêter, lister les fichiers, laisser la branche locale intacte et le dire.
2. `git push -u origin <branche>` (jamais `--force`).
3. Si une PR brouillon `[En cours] …` a été ouverte pour réserver la tâche : la mettre à jour (titre Conventional sans `[En cours]`, description complète) et la passer en prête, au lieu d'en créer une autre. Sinon, `gh pr create` (ou l'API REST si `gh` échoue) : titre Conventional, description en français = résumé, fichiers, vérifications faites (et celles NON faites, avec la raison), points à valider. Terminer la description par la ligne d'attribution PR de la session.

## 6. Fusion dans `main`
- Défaut (demande explicite de Juan David : il ne gère pas les fusions lui-même) : **Claude fusionne sa PR** avec `gh pr merge --squash` dès que la suite GdUnit4 complète a réellement tourné et qu'elle est verte (AGENTS.md exige des tests verts avant fusion ; Godot tourne dans le cloud, voir `bs-avance`). Squash : un commit par fonctionnalité, retour arrière facile.
- Après la fusion : `git checkout main && git pull` dans la copie de travail. Si son PC est connecté, mettre aussi à jour sa copie locale ; sinon, lui donner la commande `git checkout main && git pull` dans le compte rendu.
- Ne pas fusionner si la suite n'a pas tourné, si elle a échoué, si la PR touche un dossier « Ne pas toucher » sans accord, ou en cas de conflit. Dans ces cas, le dire **en première ligne** du compte rendu, avec ce qui bloque.

## 7. Compte rendu
Branche, commits (hash court + titre), lien de la PR, état de la fusion, ce qui reste à tester localement.

## Pièges
- La connexion GitHub de Claude peut ne pas voir le dépôt. Le push échoue alors, et les commits restent locaux sans que personne le remarque (c'est arrivé le 9 nov.). Si le push échoue, le dire en première ligne avec la solution : autoriser `escobar67/best-slayer` dans les connecteurs GitHub de claude.ai. Ne jamais le reléguer en fin de rapport.
- Une PR fusionnée alors que le HANDOFF indique encore la tâche « En cours » trompe la tâche de nuit. Vérifier le HANDOFF avant de fusionner.
- La tâche de nuit pousse aussi sur le dépôt : refaire un `git fetch origin` juste avant le push et avant la fusion, pas seulement en début de session.
