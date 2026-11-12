---
name: bs-avance
description: "Point d'entrée unique Best Slayer : « avance », « continue », « fais avancer le jeu ». Lit l'état, choisit la prochaine étape, appelle la bonne équipe bs-team-*, puis livre sur GitHub sans questions inutiles."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# bs-avance — un seul appel, le jeu avance

Réponds en français. Juan David veut le moins de clics possible : **décide, fais, livre, rends compte**. Ne pose une question que si une décision est irréversible ou si le GDD et le code se contredisent sur un point qui change le résultat.

Entrée : « avance » (tu choisis) ou « avance sur <sujet> » (le sujet impose l'équipe).

## 1. Préparation (silencieuse)
1. Dépôt `escobar67/best-slayer` à jour : `git fetch origin`, `git status -sb`, `git branch -vv`. Si `main` local diverge de `origin/main` ou si l'arbre contient des changements qui ne sont pas les tiens : **stop**, le dire en une phrase (AGENTS.md §6).
2. Lire `AGENTS.md`, `production/HANDOFF.md` (Fait, En cours, Prochaine étape, Ne pas toucher), `project.yaml`, `production/sprint-status.yaml`.
3. Respecter « Ne pas toucher » : `assets/models/`, `assets/animations/`, `design/art/animation-workshop/`.

## 2. Choisir la tâche
- Sujet donné : l'utiliser. Sinon : tâche « En cours » laissée par Claude, puis « Prochaine étape » du HANDOFF, puis story prête du sprint, puis la plus petite amélioration à fort effet sur le ressenti du combat.
- Annonce en une phrase : « Je prends X avec l'équipe Y. »
- Écris la tâche dans « En cours » du HANDOFF (avec « Claude ») avant de commencer.

## 3. Exécuter
1. Charge `bs-studio` puis l'équipe `bs-team-*` adaptée (enchaîne-en plusieurs si besoin).
2. **Mode autonome guidé** : pas de « puis-je écrire ? » pour les fichiers du périmètre de la tâche. Les décisions de design prises seul sont notées dans le compte rendu et le HANDOFF.
3. Plus petit lot utilisable. Ajouter, ne pas écraser. Valeurs d'équilibrage dans `assets/data/*.json`. Tests écrits avec la fonctionnalité.
4. Portes de contrôle de `bs-studio`. Les tests GdUnit4 et captures ne tournent pas dans le cloud (Godot absent) : le dire, marquer « tests à lancer sur le PC », ne jamais déclarer vert un test non exécuté.

## 4. Livrer
Charge `bs-livraison` et suis-le : branche, commits, push, PR, HANDOFF.

## 5. Compte rendu (court)
Fichiers changés ; vérifications réellement faites et résultats ; ce qui reste à valider par Juan David (commande ou scène exacte) ; lien de la PR ; prochaine étape en une ligne.

## Ne jamais
force push, reset --hard, supprimer une branche, committer `assets/audio/music/_local/` ou des `.blend` sans git-lfs, pousser un secret, inventer des fichiers audio.
