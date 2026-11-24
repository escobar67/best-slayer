# Leçons — Best Slayer

Journal des erreurs déjà faites et des attentes de Juan David. Lu au début de chaque session (`bs-avance`, section 0).
Répéter une erreur notée ici est la faute la plus grave. Une correction de Juan David s'ajoute ici, dans ses mots.
Garder ce fichier sous 150 lignes : fusionner les leçons proches plutôt qu'empiler.

## Attentes déjà connues
- Pas de rendu toon ni de contour noir : rendu peint façon League of Legends.
- Les visuels validés de `design/art/PNG/` font foi pour ce qu'ils montrent ; `moodboard/` donne la direction artistique
  générale ; les modèles des héros suivent `design/art/concepts/`.
- Jamais le strict minimum : tout ce qui se voit sur une référence est réellement fait (visage, mains, cape…). Un modèle se juge
  en le comparant vraiment à sa référence, depuis la caméra de jeu.
- Juan David ne gère pas les fusions : tout doit être sur `main` quand il teste. Aucun doublon avec les autres sessions.
- Pas de ralenti propre à un seul joueur (multijoueur).

## Modèles 3D des héros (2026-11-17 au 2026-11-23) — détail dans `production/lecons-modeles-3d.md`
- À lire EN ENTIER avant de toucher un modèle de héros : refus de Juan David point par point, causes, méthode approuvée
  (« c'est quasiment parfait »), articulations, corps MakeHuman, comparaison à la planche (`comparer_planche.py`).
- L'essentiel : repartir de zéro, jamais d'un ancien maillage ; contrôler face, 3/4, profil, dos ET la géométrie sans
  texture ; comparer chaque partie en gros plan à la planche (pieds, mains, tête, accessoires) ; contrôler dans les
  poses du jeu, pas en T-pose ; juger la matière sur la capture en jeu, la forme sur l'argile et la planche ; lister
  honnêtement ce qui ne va pas encore.

## Sessions de conception (nuit du 2026-11-21, multijoueur)
- Réussite : agents en parallèle (état des lieux, technique, coop, augments, prototype) puis **relecture croisée par un
  agent qui n'a rien écrit** : elle a trouvé 4 vrais bloquants (sécurité de l'hôte, jeton de reconnexion, réapparition coop
  absente du code, stick droit partagé caméra / choix de carte). Garder ce schéma pour tout document de conception.
- Une estimation ne vaut pas une mesure : le prototype jetable a donné 230 ko/s en « naïf » quand l'estimation disait 148.
  Pour une question technique chiffrable, mesurer avec un prototype dans `prototypes/` avant d'écrire la recommandation.
- Coûts évitables : consigne d'agent trop large (cadrer, donner les fichiers clés) ; agent en worktree qui écrit hors du
  dépôt ; captures en PNG (JPEG d'emblée) ; recherche web = titres seulement (faire lire les pages par `web-fetch`).
- Les relecteurs indépendants ont aussi trouvé des **erreurs de calcul dans mes propres modèles** (dash « relançable »
  qui n'existe pas dans le code, recul calculé avec une formule de GDD inexacte) : toute affirmation chiffrée sur le
  comportement du jeu doit citer la ligne de code qui la prouve, et les scripts de calcul vont dans le dépôt
  (`tools/balance/`), pas dans le bloc-notes.

## Graphismes (session planifiée du 2026-11-22, priorité « niveau LoL »)
- Réussite : **captures Forward+ dans le cloud** — `apt-get install mesa-vulkan-drivers` (lavapipe) puis
  `--rendering-driver vulkan` : SSR, SSIL, brouillard volumétrique et glow s'affichent comme sur le PC (opengl3 bascule en
  Compatibility et ne montre rien de tout ça). Avec `--fixed-fps 30`, chaque image avance le jeu de 1/30 s : les effets
  de 0,1 s tombent enfin dans les captures (`tools/qa/capture_graphismes.gd`).
- Erreur corrigée avant livraison : ma 1re passe noyait l'image (brouillard volumétrique 0,014 = scène laiteuse, reflet
  du contre-jour = tache blanche au sol, éclats d'impact qui effaçaient le rouge des ennemis). Le relecteur indépendant
  l'a vu tout de suite. Leçon : un effet d'impact ne doit jamais effacer la couleur de lecture de la cible (cœur blanc
  plafonné) ; un brouillard global se règle à quelques millièmes ; pas de spéculaire sur une lumière face caméra.
- Le relecteur a répondu « NON, pas au niveau de LoL » : l'écart principal vient des modèles et de l'échelle des
  personnages à l'écran, pas seulement de la lumière. Le dire honnêtement dans le rapport plutôt que d'annoncer un
  « niveau LoL » atteint.
- **Correction de Juan David (même jour)** : « ya aucun changement pratiquement graphiquement parlant », « on voit juste
  des cercles avec des sortes d'éclairs par terre », « ça sent un jeu qui a 2 jours », « des effets vraiment très
  différents entre chaque personnage ». Leçons : un changement de rendu doit se voir au premier coup d'œil (sinon il
  n'existe pas) ; **plus de cercles + éclairs génériques au sol pour les héros** (réservés aux télégraphes ennemis) ;
  chaque héros a son propre langage visuel (formes, matières, couleur), jamais une fonction d'effet partagée.
- Capture d'effets : l'outil doit **relâcher** les touches (`_tap`) — la dernière trame est répétée, une attaque
  « appuyée » devient un coup chargé. Figer les ennemis et rendre le héros invulnérable pour juger un effet
  (`tools/qa/capture_kit_fx.gd`) ; une fente au sol dans l'axe du coup est masquée par le héros vu de dos : la faire
  aussi en travers.
- Validé par Juan David (2026-11-22) : « le résultat me plaît » pour le Fantassin refait (coupes nettes, dalle fendue,
  plus de cercles). Méthode qui a marché : un langage visuel par héros, un module d'effets par héros, captures en
  rafale avec ennemis figés, relecture DA indépendante, itérer jusqu'à ce que l'avant/après soit évident.
- Piège vu sur Brèche et Demain-9 : une déchirure trop en zigzag ou un arc presque fermé au sol **relisent comme
  l'éclair ou le cercle** que Juan David a refusés. Vérifier chaque forme contre ce refus avant de livrer.


## Chantier coop (21-22 novembre)
- Le test d'or du solo rend chaque refonte vérifiable : ne le régénérer que pour un écart voulu, commit séparé.
- Les relectures indépendantes ont trouvé des bloquants à presque chaque étape : ne jamais fusionner sans elle.
- Pertes réseau réelles en rafales : tester la prédiction avec un modèle en rafales.
- Deux conversations fusionnent en parallèle : relire `origin/main` juste avant de fusionner ; `data_version` +1 si les
  deux branches l'ont montée.
- Un exe Windows se contrôle sans Windows : Wine 9.0 (`tools/release/wine_run.sh`, environnement vidé `env -i`,
  `dinput8` désactivé) ; il joue en réseau avec un poste Linux.
- Le transport en mémoire livre tout dans le même poll : un défaut d'ORDRE entre deux messages (« go » puis l'image du
  monde) n'y apparaît jamais. Pour chaque attente côté invité, un test appelle le premier message seul et laisse passer
  des images avant le second.
- Un fichier `user://` écrit par le code réseau a un chemin injectable, réglé par la fixture de CHAQUE machine de test
  (sinon deux machines du même processus le partagent et un test de sécurité passe par accident).
- `-d` sans `--remote-debug` : la moindre erreur de script ouvre le débogueur en console et la suite attend pour
  toujours. Lancer gdUnit en arrière-plan avec un délai, ou avec la commande complète d'`AGENTS.md`.
- Session réseau sur plusieurs parties (« Rejouer ensemble ») : ce qui est créé à l'admission d'un joueur et vidé avec
  la partie se recrée au retour au salon ; seul le harnais à deux processus l'a vu (`tools/net/run_two.sh replay`).
- Un drapeau d'écran ouvert envoyé par un client (« forge ouverte ») qui retient toute l'équipe doit être borné par
  l'état du serveur (offres réellement en réserve) et par un plafond de temps, et n'être envoyé qu'au changement.

## Lisibilité en mêlée (session planifiée du 2026-11-23)
- Un constat d'audit n'est pas un fait : « aucune répulsion entre ennemis » était faux (R6 existe, 1,2 m mesurés).
  Chercher dans le code (`git grep`) et mesurer avant de construire ce qu'un audit dit manquant.
- Les données chargées (`GameData`) sont en lecture seule : modifier `Feedback.cfg` en place lève une erreur de script
  qui fige une capture sans rien écrire. Copier le dictionnaire (`duplicate(true)`) et le reposer sur l'autoload.
- Placer des éléments à l'écran avec une caméra qui bouge : mesurer les positions réelles au moment du placement, pas
  un historique en pixels ; un chiffre qui monte occupe tout son couloir de montée.
- La relecture DA a dit NON à la 1re passe (trait blanc « autocollant », chiffres trop éparpillés, recul inutile quand
  des ennemis sont entre caméra et héros : monter vaut mieux que reculer). Itérer avec ses valeurs chiffrées a marché.

## Barres de vie à taille fixe (2026-11-23)
- Une capture qui « a l'air bonne » ne prouve pas la valeur visée : la 1re capture montrait toutes les barres à 58 px
  (borne basse) au lieu de 104 au premier plan, parce que `PROJECTION_MATRIX[1][1]` était négatif en Compatibilité
  (opengl3). Le relecteur l'a soupçonné ; la recapture après `abs()` l'a prouvé. Mesurer en pixels sur la capture la
  grandeur qu'on vient de régler avant de dire que c'est bon.

## Code couleur (2026-11-23)
- Changer une couleur d'un élément de HUD oblige à revoir ses voisins : l'ivoire de la mi-vie effaçait la traînée
  blanche de vie perdue (relecture DA). Vérifier chaque état voisin (traînée, texte, fond) sur la capture.
- Un retour d'impact dans la couleur d'un télégraphe peut imiter le télégraphe : raccourcir la pulsation sous le
  rythme du combo et laisser la couleur d'alerte prioritaire.

## Attaques AAA de Sévère (session planifiée du 2026-11-24)
- Un héros à distance ne se juge pas comme le Fantassin : ses coups éclatent derrière le groupe d'ennemis, cachés par
  eux et par sa cape. Le relecteur DA a répondu NON à la 1re passe (« je clique et je ne vois rien partir »). Ce qui a
  marché : un signe près d'elle (flammes qui jaillissent des mains au finisher), une lame de feu en volume qui tourne
  sur chaque croissant lancé, et la pièce jouée seule à découvert (scénario `pieces` de `capture_fx_lab.gd`) pour juger
  sa forme avant de la juger en mêlée.
- Un shader de feu qui lit la texture de filets dans le mauvais axe donne des « pommes de pin » rayées : vérifier le sens
  des canaux de `fx_noise.png` (B = filets le long de X) avant de les poser sur un maillage.
- Les outils de capture rendaient le héros invulnérable, ce qui le fait clignoter (`player.gd > body.visible`) : il
  disparaissait d'une image sur deux. Les ennemis étant figés, l'invulnérabilité est inutile (retirée le 2026-11-24).
- Deux Godot en même temps (deux séries de captures qui se chevauchent) affichent « profil en lecture seule » dans
  l'image : attendre la ligne FIN d'une série avant d'en lancer une autre.
- La banque Oculus n'était pas téléchargeable depuis la session (dépôt source non autorisé) : sons de Sévère en synthèse
  pure, contrôlés au spectre (`tools/audio/check_attack_sfx.py`). Le dire, ne pas prétendre l'avoir utilisée.
## Arène du Radôme 12 (2026-11-24)
- Une scène de test d'arène valide la géométrie, pas le jeu réel : les apparitions en partie passent par `SpawnPlacer`
  (carré de 27 m), pas par les marqueurs de la scène. Pour une arène qui n'est pas carrée, vérifier le placement réel
  avant de la brancher (relecture level design).
- Un test de connexité sur grille échoue pour un passage tout juste à la cote (3,2 m pour 3 m) : laisser une marge
  (3,6 m) plutôt que de tricher sur la grille.

## Attaques AAA de Brèche (2026-11-24)
- **Correction de Juan David en cours de session** : « j'aimerais bien que Brèche ait un kit plus noble et réserve tout
  l'aspect vraiment très Faille à un futur personnage », « il me fait penser à Galio : un rempart pour un royaume, un
  vrai protecteur ». J'étais parti sur la Faille (roche brute fendue, cristaux violets) parce que la consigne disait
  « violet de la Faille ». Leçon : avant de fixer le langage visuel d'un héros, relire sa planche (`design/art/concepts/`)
  et proposer la direction à Juan David en une phrase quand il est là ; la couleur d'un code ne dit pas le caractère.
- Une matière claire (marbre ivoire, albédo 0,8) sature en blanc sous l'éclairage de l'arène : des « morceaux de sucre ».
  Partir d'un albédo autour de 0,4 et vérifier sur une capture avant d'allumer les joints ; un joint lumineux de 4 cm
  devient une grille blanche à l'écran (effet « tech ») — joints presque éteints sur la pierre du sol.
- Relecture de code : un plafond commun fait perdre ses dalles à la vague de l'ultime (les tours levées pendant la
  préparation prennent toute la place) : réserver une part du plafond aux pièces essentielles d'un coup.
- Les captures du kit complet en OpenGL logiciel prennent ~35 s par image à 1280×720 : `timeout` d'au moins 1 500 s
  (600 s a coupé la série « avant » après le dash).
