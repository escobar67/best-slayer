---
name: bs-livraison
description: "Protocole de sauvegarde Best Slayer : branche, commits Conventional en français, push, PR GitHub et mise à jour de HANDOFF.md. À charger en fin de tâche (appelé par bs-avance) ou pour « commit et pousse »."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# bs-livraison — enregistrer proprement, sans clic

Ce skill vaut **autorisation explicite de commiter et pousser** sur une branche de travail. Il ne vaut jamais autorisation de pousser sur `main`, de forcer ou de réécrire l'historique.

## 1. Avant de commiter
1. `git status -sb`. Ne stager que les fichiers de la tâche (`git add <fichiers>`), jamais `git add -A` à l'aveugle.
2. Exclure et signaler : `assets/audio/music/_local/`, `*.blend` sans git-lfs, `.env*`, `.claude/settings.local.json`, fichiers très lourds.
3. Les hooks (`validate-commit.sh`, `validate-push.sh`) s'appliquent : corriger la cause, ne jamais les contourner.

## 2. Branche
`git fetch origin` puis `git checkout -b claude/<AAAA-MM-JJ>-<sujet-court> origin/main`. Réutiliser la branche `claude/…` de la tâche si elle existe.

## 3. Commits
Petits commits fréquents, un sujet chacun, **en français**, Conventional Commits (`feat:`, `fix:`, `test:`, `docs:`, `refactor:`, `chore:`). Corps : quoi et pourquoi, puis `Story: <ID>` ou `GDD: design/gdd/<fichier>.md`. Terminer par les lignes d'attribution demandées par la session.

## 4. HANDOFF
Dans le même lot, mettre à jour `production/HANDOFF.md` : « En cours » → « Fait » (date, « Claude », fichiers, état, prochaine étape) et indiquer « poussé sur la branche X, PR #N » ou « local ». Ajouter sans réécrire les lignes de l'autre outil.

## 5. Pousser et ouvrir la PR
1. `git fetch origin` ; si `origin/main` a avancé, rebaser ou fusionner `origin/main` dans la branche (jamais de force). Conflit : s'arrêter, lister les fichiers, le dire.
2. `git push -u origin <branche>`.
3. PR (`gh pr create`, ou l'API GitHub si `gh` n'est pas authentifié) : titre Conventional, description en français = résumé, fichiers, vérifications faites et NON faites (tests GdUnit4 et captures à lancer sur le PC), points à valider, ligne d'attribution PR.

## 6. Fusion dans `main`
Défaut : Juan David clique « Merge » après ses tests (AGENTS.md exige des tests verts). Fusion automatique (`gh pr merge --squash`) seulement s'il l'a demandé ET que les tests ont réellement tourné et sont verts.

## 7. Compte rendu
Branche, commits (hash + titre), lien de la PR, état de la fusion, reste à tester en local.
