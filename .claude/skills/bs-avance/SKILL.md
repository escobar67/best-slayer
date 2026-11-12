---
name: bs-avance
description: "Point d'entrée unique Best Slayer : « avance », « continue », « fais avancer le jeu ». Lit l'état, choisit la prochaine étape, appelle la bonne équipe bs-team-*, puis livre sur GitHub sans questions inutiles."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# bs-avance — un seul appel, le jeu avance

Réponds en français. Juan David veut le moins de clics possible : **décide, fais, livre, rends compte**. Pose une question seulement dans ces cas : tu ne sais pas sur quoi avancer, plusieurs priorités se valent, une décision est irréversible, ou le GDD et le code se contredisent sur un point qui change le résultat.

Entrée : « avance » (tu choisis) ou « avance sur <sujet> » (le sujet impose l'équipe).

## 1. Préparation (silencieuse)
1. Dépôt `escobar67/best-slayer` à jour : `git fetch origin`, `git status -sb`, `git branch -vv`. Si `main` local diverge de `origin/main` ou si l'arbre contient des changements qui ne sont pas les tiens : **stop**, le dire en une phrase (AGENTS.md §6).
2. Lire `AGENTS.md`, `production/HANDOFF.md` (Fait, En cours, Prochaine étape, Ne pas toucher), `project.yaml`, `production/sprint-status.yaml`.
3. Respecter « Ne pas toucher » : `assets/models/`, `assets/animations/`, `design/art/animation-workshop/`.

## 2. Choisir la tâche
- Sujet donné : l'utiliser.
- Sinon, liste les candidats : tâche « En cours » laissée par Claude, « Prochaine étape » du HANDOFF, story prête du sprint, plus petite amélioration à fort effet sur le ressenti du combat.
- **Un candidat domine clairement** : prends-le sans demander.
- **Aucun candidat clair, ou plusieurs priorités de poids comparable** (le HANDOFF et le sprint pointent ailleurs, deux tâches en cours, un bug et une fonctionnalité au même niveau) : pose UNE question avec AskUserQuestion, 2 à 4 options courtes, ta recommandation en premier, chacune avec ce qu'elle apporte au jeu en une ligne. Pas d'autre question ensuite, sauf décision irréversible.
- Personne ne répond (session lancée sans lui) : prends l'option recommandée et dis-le en tête du compte rendu.
- Annonce en une phrase : « Je prends X avec l'équipe Y. »
- Écris la tâche dans « En cours » du HANDOFF (avec « Claude ») avant de commencer.

## 3. Exécuter
1. Charge `bs-studio` puis l'équipe `bs-team-*` adaptée (enchaîne-en plusieurs si besoin).
2. **Mode autonome guidé** : pas de « puis-je écrire ? » pour les fichiers du périmètre de la tâche. Les décisions de design prises seul sont notées dans le compte rendu et le HANDOFF.
3. Plus petit lot utilisable. Ajouter, ne pas écraser. Valeurs d'équilibrage dans `assets/data/*.json`. Tests écrits avec la fonctionnalité.
4. Portes de contrôle de `bs-studio`. Les tests GdUnit4 et captures ne tournent pas dans le cloud (Godot absent) : le dire, marquer « tests à lancer sur le PC », ne jamais déclarer vert un test non exécuté.

## 4. Livrer
Charge `bs-livraison` et suis-le : branche, commits, push, PR, HANDOFF.

## 5. Résumé final (court, toujours)
Termine chaque déroulé par ce résumé, en langage de joueur d'abord :
- **En jeu** : ce qu'on voit, entend ou ressent de différent (visuel, comportement, équilibrage, interface). Décris l'effet, pas les noms de fichiers. S'il n'y a rien de visible, écris « Rien de visible en jeu ».
- **Sous le capot** : ce qui a changé sans se voir (données, tests, code, docs), en une ou deux lignes.
- **Vérifié / non vérifié** : ce qui a réellement tourné et son résultat ; ce qui reste à lancer sur le PC.
- **À regarder par toi** : la scène ou la commande exacte, et quoi observer.
- Lien de la PR, puis la prochaine étape en une ligne.

## Ne jamais
force push, reset --hard, supprimer une branche, committer `assets/audio/music/_local/` ou des `.blend` sans git-lfs, pousser un secret, inventer des fichiers audio.
