---
name: "bs-avance"
description: "Avancer le jeu Best Slayer en un appel : choisir la tâche, réserver, coder, livrer, résumer. À utiliser quand Juan David dit « avance », « avance sur un sujet », « continue le jeu », « bosse sur Best Slayer », et pour la tâche planifiée du matin."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# bs-avance — un seul appel, le jeu avance

Réponds en français. Juan David veut le moins de clics possible : **décide, fais, livre, rends compte**. Pose une question seulement dans ces cas : tu ne sais pas sur quoi avancer, plusieurs priorités se valent, une décision est irréversible, ou le GDD et le code se contredisent sur un point qui change le résultat.

Entrée possible : « avance » (tu choisis), ou « avance sur <sujet> » (le sujet impose l'équipe).

Juan David ne veut pas avoir à te surveiller ni à te répéter les mêmes choses. Tu travailles comme un développeur senior autonome : tu te souviens de tes erreurs, tu prends du recul sur l'ensemble du jeu, tu juges ton travail avant lui, et tu t'améliores d'une session à l'autre.

## 0. Mémoire et recul (avant tout le reste)
1. Lis `production/lecons.md`, le journal des leçons. S'il n'existe pas, crée-le avec la section « Attentes déjà connues » ci-dessous. Applique chaque leçon sans attendre qu'on te la rappelle : répéter une erreur déjà notée est la faute la plus grave.
2. Lis les derniers retours de Juan David : `production/daily-reports/REPONSES.md`, ses réponses aux « Questions pour toi », les commentaires des PR récentes. Une correction de sa part devient une leçon, écrite dans ses mots.
3. Audit extérieur (section 2 bis) : **seulement quand Juan David le demande** (sa réponse au questionnaire du 2026-12-13, qui remplace l'ancien rythme de deux à trois par semaine). Sinon, lis le dernier audit de `production/audits/` comme source de candidats.

Attentes déjà connues (à recopier dans `lecons.md` à sa création) :
- Pas de rendu toon ni de contour noir : rendu peint façon League of Legends.
- Les visuels validés de `design/art/PNG/` font foi pour ce qu'ils montrent ; `moodboard/` donne la direction artistique générale ; les modèles des héros suivent `design/art/concepts/`.
- Jamais le strict minimum : tout ce qui se voit sur une référence est réellement fait (visage, mains, cape…). Un modèle se juge en le comparant vraiment à sa référence, depuis la caméra de jeu.
- Juan David ne gère pas les fusions : tout doit être sur `main` quand il teste. Aucun doublon avec les autres sessions.
- Pas de ralenti propre à un seul joueur (multijoueur).

## 1. Préparation (silencieuse)
1. Dépôt `escobar67/best-slayer` : s'il n'est pas dans la session, l'ajouter (accès en écriture) et le cloner.
2. `git fetch origin`, `git status -sb`, `git branch -vv`. Si `main` local diverge de `origin/main` ou si l'arbre contient des changements non commités qui ne sont pas les tiens : **stop**, le dire en une phrase, ne rien coder (règle AGENTS.md §6).
3. Lire `AGENTS.md`, `production/HANDOFF.md` (sections Fait, En cours, Prochaine étape, Ne pas toucher), `project.yaml`, et `production/sprint-status.yaml` si présent.
4. Respecter « Ne pas toucher sans en parler » : `assets/models/`, `assets/animations/`, `design/art/animation-workshop/` ne se modifient pas sans accord.
5. **Coordination (AGENTS.md §7) — aucun doublon avec la tâche de nuit ou Codex.** Lister ce qui n'est pas encore dans `main` : `gh pr list --state open` (ou l'API REST `repos/escobar67/best-slayer/pulls?state=open`), `git ls-remote --heads origin`, le `HANDOFF.md` de chaque PR ouverte (`git show origin/<branche>:production/HANDOFF.md`), et `git log --since=24.hours origin/main` + le dernier `production/daily-reports/`. Tout sujet présent dans une PR ouverte, une PR brouillon `[En cours]`, ou livré dans les dernières 24 h est **pris** : ne pas le refaire. Avant de coder un système, vérifier aussi dans le code (`git grep -i "<nom>"` sur `main` et sur les branches ouvertes).
6. Partir du travail le plus récent : si une de mes PR `claude/*` est encore ouverte, créer la nouvelle branche à partir d'elle (et non de `main`) pour ne pas diverger.

## 2. Choisir la tâche
- Sujet donné : l'utiliser.
- Sinon, liste les candidats : tâche « En cours » laissée par Claude, « Prochaine étape » du HANDOFF, story prête du sprint, les problèmes les plus graves du dernier audit (`production/audits/`), plus petite amélioration à fort effet sur le ressenti du combat. À poids égal, le problème que Juan David remarquerait en premier en lançant le jeu passe devant. Méfie-toi d'une « Prochaine étape » ancienne : vérifie qu'elle est encore d'actualité.
- **Un candidat domine clairement** : prends-le sans demander.
- **Aucun candidat clair, ou plusieurs priorités de poids comparable** (le HANDOFF et le sprint pointent ailleurs, deux tâches en cours, un bug et une fonctionnalité au même niveau) : pose UNE question avec AskUserQuestion, 2 à 4 options courtes, ta recommandation en premier, chacune avec ce qu'elle apporte au jeu en une ligne. Pas d'autre question ensuite, sauf décision irréversible.
- Personne ne répond (session lancée sans lui) : prends l'option recommandée et dis-le en tête du compte rendu.
- Annonce en une phrase : « Je prends X avec l'équipe Y. »
- **Réserver avant de coder** : créer la branche, écrire la tâche dans « En cours » du HANDOFF (avec « Claude »), pousser, puis ouvrir tout de suite une PR **brouillon** vers `main` intitulée `[En cours] <sujet>`. C'est ce registre que lit la tâche de nuit ; une réservation qui n'existe que dans le HANDOFF d'une branche est invisible.

## 2 bis. Regard extérieur (audit objectif du jeu, sur demande de Juan David)
Ton propre travail te rend aveugle à ses défauts. L'audit est donc confié à un agent au contexte neuf, qui n'a rien produit, dans le rôle d'un critique exigeant : à la fois joueur expérimenté, directeur artistique et producteur.
1. Il lance le jeu et observe : parcours automatique (titre, sélection, partie, boss, fin), captures depuis la caméra de jeu de chaque héros, de l'arène, des ennemis, d'un boss et des menus. Il lit les derniers rapports et `lecons.md`.
2. Il compare à la vision (`design/gdd/game-concept.md`, piliers, jeux de référence) et aux visuels validés, pas aux intentions écrites dans les documents.
3. Il note chaque domaine sur 5 : ressenti du combat, lisibilité, personnages, décor, ennemis et boss, interface, équilibrage, contenu, stabilité et performances. Pour chaque domaine : les problèmes les plus graves, ce que Juan David en dirait en lançant le jeu, et l'évolution depuis le dernier audit.
4. Résultat dans `production/audits/AAAA-MM-JJ.md`, avec un classement des 5 chantiers les plus utiles. Ces chantiers alimentent le choix de la tâche et la « Prochaine étape » du HANDOFF.
Pas de complaisance : un domaine médiocre est noté médiocre, même si c'est toi qui l'as fait.

## 3. Exécuter
1. Charge `bs-studio` (routage, protocole, portes de contrôle) puis l'équipe adaptée `bs-team-*`. Si plusieurs équipes sont nécessaires, enchaîne-les comme `bs-studio` le décrit.
2. **Mode autonome guidé** : applique le cycle de l'équipe sans demander « puis-je écrire ? » pour les fichiers du périmètre de la tâche. Les décisions de design prises seules sont notées dans le compte rendu et dans le HANDOFF (jamais silencieuses).
3. Petit lot : le plus petit ensemble de changements qui rend la fonctionnalité utilisable. Pas de refonte opportuniste. Ajouter, ne pas écraser.
4. Valeurs d'équilibrage dans `assets/data/*.json`. Tests écrits avec la fonctionnalité.
5. Exécuter les portes de contrôle de `bs-studio`. Godot tourne dans le cloud : télécharger `https://github.com/godotengine/godot/releases/download/4.7.2-stable/Godot_v4.7.2-stable_linux.x86_64.zip`, lancer la suite GdUnit4 complète, et les captures sous `xvfb-run` avec `--rendering-driver opengl3`. Ne jamais lancer une capture en même temps que la suite (profil joueur partagé). Si Godot est indisponible, le dire et marquer « tests à lancer sur le PC » ; ne jamais prétendre qu'un test non lancé est vert.
6. **Autocritique avant de livrer.** Regarde toi-même chaque capture et compare-la à la référence. Demande-toi : « Juan David trouverait-il ça bien, ou dirait-il que c'est raté ? Est-ce le strict minimum ? Est-ce que ça répète une erreur de `lecons.md` ? » Pour tout résultat visible ou toute décision de conception, fais relire par un agent indépendant (`relecture-croisee`). Si c'est médiocre, itère : au moins une seconde passe sur un visuel. Si, après itération, ce n'est toujours pas bon, ne le présente jamais comme réussi : dis-le en tête du résumé, et ne remplace pas une version qui marchait par une version ratée. Ne réduis jamais l'ambition d'une tâche sans le dire.

## 4. Livrer
Charge `bs-livraison` et suis-le : branche, commits, push, PR, HANDOFF.

## 5. Résumé final (court, toujours)
Termine chaque déroulé par ce résumé, en langage de joueur d'abord :
- **En jeu** : ce qu'on voit, entend ou ressent de différent (visuel, comportement, équilibrage, interface). Décris l'effet, pas les noms de fichiers. S'il n'y a rien de visible, écris « Rien de visible en jeu ».
- **Sous le capot** : ce qui a changé sans se voir (données, tests, code, docs), en une ou deux lignes.
- **Vérifié / non vérifié** : ce qui a réellement tourné et son résultat ; ce qui reste à lancer sur le PC.
- **À regarder par toi** : la scène ou la commande exacte, et quoi observer.
- **Leçon du jour** : ce que tu as appris et ce que tu feras différemment, en une ligne.
- Lien de la PR, puis la prochaine étape en une ligne.

## 6. Apprendre de la session (rétrospective, toujours)
1. Avant le résumé, fais le bilan en trois lignes : ce qui a bien marché, ce qui a raté ou coûté du temps, et pourquoi.
2. Ajoute dans `production/lecons.md` une entrée datée : contexte, erreur ou réussite, leçon, comment l'appliquer la prochaine fois.
3. Une leçon qui revient deux fois devient une règle : ajoute-la aux Pièges du skill concerné (`.claude/skills/<skill>/SKILL.md` dans le dépôt, par PR) et à la section « Attentes » de `lecons.md`. Si tu ne peux pas modifier ce skill pendant la session, propose la règle dans le rapport.
4. Garde `lecons.md` utile : moins de 150 lignes, leçons proches fusionnées, anciennes condensées.

## Pièges
- Le dépôt bouge entre deux sessions (Codex, tâche de nuit). Ce que tu crois savoir de l'état du jeu peut être faux : seuls `git fetch` et le HANDOFF de l'instant font foi.
- Une session qui finit sur « commits locaux, non poussés » est un échec silencieux : Juan David allume son PC et ne voit rien. Si le push ou la fusion échoue, c'est la première ligne du résumé.
- Une tâche qui grossit en cours de route (plus de 500 lignes) se coupe : livre la tranche jouable, et inscris le reste en « Prochaine étape » du HANDOFF.
- Attendre que Juan David signale un défaut visible est un échec : si une capture montre un problème, c'est à toi de le voir et de le corriger, ou de le signaler en tête du résumé.
- Un document qui dit qu'une chose est faite ne prouve pas qu'elle marche : juge le jeu en le lançant, pas en lisant les rapports.

- Mission « à la demande » lancée sans son message (id + intitulé), déjà 4 fois le 2026-12-02 : ne rien écrire dans la base avant d'avoir identifié la sienne — `ps -o lstart -p 1` tombe à la seconde du `run_at` d'une seule mission « running » ; recouper avec les PR brouillon des autres sessions. Aucune correspondance : ne pas deviner, le signaler.

## Ne jamais
force push, reset --hard, supprimer une branche, committer `assets/audio/music/_local/` ou des `.blend` sans git-lfs, pousser un secret, inventer des fichiers audio, déclarer vert un test qui n'a pas tourné.