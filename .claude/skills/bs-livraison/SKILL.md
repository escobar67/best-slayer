---
name: "bs-livraison"
description: "Enregistrer proprement le travail sur Best Slayer : branche, commits, push, PR, journal, sans clic."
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
3. Si une PR brouillon `[En cours] …` a été ouverte pour réserver la tâche : la mettre à jour (titre Conventional sans `[En cours]`, description complète) et la passer en prête, au lieu d'en créer une autre. Sinon, `gh pr create` (ou l'API REST si `gh` échoue) : titre Conventional, description en français = résumé, fichiers, vérifications faites (et celles NON faites : tests GdUnit4 et captures à lancer sur le PC), points à valider. Terminer la description par la ligne d'attribution PR de la session.

## 6. Fusion dans `main`
- Défaut : **Juan David clique « Merge »** sur la PR après ses tests (AGENTS.md exige des tests verts avant fusion, et ils ne tournent pas dans le cloud).
- Option « tout automatique » seulement si Juan David l'a demandé et que les tests ont réellement été exécutés et sont verts : `gh pr merge --squash`. Sinon, ne pas fusionner.

## 7. Compte rendu
Branche, commits (hash court + titre), lien de la PR, état de la fusion, ce qui reste à tester localement.