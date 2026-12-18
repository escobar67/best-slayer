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
- Audit extérieur : seulement sur demande de Juan David (questionnaire du 2026-12-13), pas à date fixe.
- Visée (Juan David, 2026-12-02, sur le curseur flottant de la PR #162) : « Pas un grand fan du tout du viseur, j'imaginais
  vraiment plus un viseur comme dans les jeux AAA. Le viseur doit être fixe […] il faut bien viser avec le viseur. Même si
  on vise vers le haut, le projectile part vers le haut » (ennemis volants à venir). Décidé : un viseur unique, tout suit
  le viseur en 3D, mêlée comprise ; aide légère à la manette.
- Mission « à la demande » lancée sans son message (id + intitulé) : lire `lecons.md` d'abord, puis `ps -o lstart -p 1`
  = `run_at` d'UNE mission « running » de la base de la page ; recouper avec les PR brouillon (attendre quelques
  minutes que les sessions lancées en même temps réservent) ; sinon ne rien deviner.

## Modèles 3D des héros (2026-11-17 au 2026-11-23) — détail dans `production/lecons-modeles-3d.md`
- À lire EN ENTIER avant de toucher un modèle de héros : refus de Juan David point par point, causes, méthode approuvée
  (« c'est quasiment parfait »), articulations, corps MakeHuman, comparaison à la planche (`comparer_planche.py`).
- L'essentiel : repartir de zéro, jamais d'un ancien maillage ; contrôler face, 3/4, profil, dos ET la géométrie sans
  texture ; comparer chaque partie en gros plan à la planche (pieds, mains, tête, accessoires) ; contrôler dans les
  poses du jeu, pas en T-pose ; juger la matière sur la capture en jeu, la forme sur l'argile et la planche ; lister
  honnêtement ce qui ne va pas encore.

## Sessions de conception (nuit du 2026-11-21, multijoueur)
- Agents en parallèle puis **relecture croisée par un agent qui n'a rien écrit** (4 vrais bloquants trouvés, et des
  erreurs de calcul dans mes propres modèles) : garder ce schéma pour tout document de conception.
- Une estimation ne vaut pas une mesure (230 ko/s mesurés pour 148 estimés) : prototype dans `prototypes/` d'abord ;
  toute affirmation chiffrée sur le jeu cite la ligne de code qui la prouve ; scripts de calcul dans `tools/balance/`.
- Coûts évitables : consigne d'agent trop large, agent en worktree hors du dépôt, captures PNG (JPEG), web = titres seuls.

## Graphismes (session planifiée du 2026-11-22, priorité « niveau LoL ») — condensé le 2026-12-02
- Captures Forward+ dans le cloud : `apt-get install mesa-vulkan-drivers` puis `--rendering-driver vulkan` (opengl3 =
  Compatibility, sans SSR/SSIL/brouillard/glow) ; `--fixed-fps 30` pour que les effets brefs tombent dans les captures.
- Effet d'impact : jamais effacer la couleur de lecture de la cible (cœur blanc plafonné) ; brouillard global à quelques
  millièmes ; pas de spéculaire sur une lumière face caméra. Dire honnêtement « pas au niveau LoL » quand c'est le cas.
- **Juan David** : « ya aucun changement pratiquement graphiquement parlant », « on voit juste des cercles avec des
  sortes d'éclairs par terre », « des effets vraiment très différents entre chaque personnage ». Un changement de rendu
  se voit au premier coup d'œil ; plus de cercles + éclairs au sol pour les héros (réservés aux télégraphes ennemis) ;
  un langage visuel et un module d'effets par héros. Validé (« le résultat me plaît ») pour le Fantassin refait :
  captures en rafale ennemis figés (`capture_kit_fx.gd`, touches relâchées), relecture DA indépendante, itérer.
- Une déchirure en zigzag ou un arc presque fermé au sol relit comme l'éclair ou le cercle refusés : vérifier.
  Une fente dans l'axe du coup est cachée par le héros vu de dos : la faire aussi en travers.

## Chantier coop (21-22 novembre) — condensé le 2026-11-25
- Test d'or du solo : ne le régénérer que pour un écart voulu, commit séparé. Jamais de fusion sans relecture indépendante.
- Réseau : tester la prédiction avec des pertes en rafales ; le transport en mémoire livre tout dans le même poll (tester
  les défauts d'ORDRE en séparant les messages) ; un `user://` réseau a un chemin injectable par machine de test ;
  « Rejouer ensemble » : ce qui naît à l'admission se recrée au retour au salon (`tools/net/run_two.sh replay`) ; un
  drapeau d'écran envoyé par un client est borné par l'état du serveur et un plafond de temps.
- Deux conversations fusionnent en parallèle : relire `origin/main` juste avant de fusionner, `data_version` +1 si les
  deux l'ont montée. Exe Windows contrôlable par Wine (`tools/release/wine_run.sh`).
- Fusion concurrente pendant la suite : si `git diff <arbre testé> origin/main` est vide (ou hooks/docs), pas de rejeu.
- `-d` sans `--remote-debug` : la moindre erreur ouvre le débogueur et la suite attend pour toujours.

## Lisibilité en mêlée (session planifiée du 2026-11-23)
- Un constat d'audit n'est pas un fait (« aucune répulsion entre ennemis » était faux) : `git grep` et mesurer avant.
- `GameData` est en lecture seule : copier (`duplicate(true)`) et reposer sur l'autoload, sinon la capture fige.
- Caméra qui bouge : placer à l'écran d'après les positions du moment. Relecture DA « NON » à la 1re passe (trait blanc
  « autocollant », recul inutile : monter vaut mieux que reculer) ; itérer avec ses valeurs chiffrées a marché.

## Barres de vie et code couleur du HUD (2026-11-23)
- Mesurer en pixels sur la capture la grandeur réglée (barres à 58 px au lieu de 104 : `PROJECTION_MATRIX[1][1]` négatif
  en Compatibilité) ; changer une couleur oblige à revoir ses voisins ; un retour d'impact ne doit pas imiter un télégraphe.

## Attaques AAA de Sévère (session planifiée du 2026-11-24)
- Un héros à distance ne se juge pas comme le Fantassin : ses coups éclatent derrière le groupe d'ennemis, cachés par
  eux et par sa cape. Le relecteur DA a répondu NON à la 1re passe (« je clique et je ne vois rien partir »). Ce qui a
  marché : un signe près d'elle (flammes qui jaillissent des mains au finisher), une lame de feu en volume qui tourne
  sur chaque croissant lancé, et la pièce jouée seule à découvert (scénario `pieces` de `capture_fx_lab.gd`) pour juger
  sa forme avant de la juger en mêlée.
- Feu en « pommes de pin » rayées = texture de filets lue dans le mauvais axe (`fx_noise.png` : B = filets le long de X).
- Captures : héros invulnérable = il clignote (`body.visible`) ; ne pas le rendre invulnérable (ennemis figés).
- Deux Godot en même temps affichent « profil en lecture seule » : attendre la ligne FIN d'une série avant la suivante.
- Banque Oculus non téléchargeable (dépôt non autorisé) : sons en synthèse contrôlés au spectre ; le dire.
## Arène du Radôme 12 (2026-11-24) et mesure de performance (2026-12-02)
- Scène de test d'arène = géométrie seulement : vérifier `SpawnPlacer` ; passage avec marge (3,6 m pour 3 m).
- Images/s mesurées dans le cloud = sans valeur : livrer l'outil, mesurer sur le PC ; précharger `GameData` hors partie.
- Échec propre à la CI : faire AFFICHER l'état par le test (message détaillé, journal moteur), pas relire le code à l'aveugle.
- Écran qui grandit (récapitulatif de fin, 2026-12-02) : le juger avec les VRAIES données de fin (bandeau « Débloqué » : il débordait).
- La Fonderie jouable (2026-12-03) : une scène de test « validée » n'est pas prête pour la partie. Son décor fait de petites
  boîtes coûtait 3 400 appels de dessin (budget 2 000) : lire la ligne PERF dès la 1re capture. Fusion par matériau ET
  par côté (culling) ; ne fusionner que des primitives : les ogives (ArrayMesh) disparaissaient, vu seulement à l'image.

## Portes des vagues (2026-12-02)
- Repère lu de jour comme de nuit : pas d'additif (rose sur ciel clair), pas de rouge éclairci (orange du feu) ; un
  repère HUD « bord d'écran » pour une cible derrière tombe sous la barre de vie. Juger chaque capture, pas le code.

## Attaques AAA de Brèche (2026-11-24)
- **Corrections de Juan David en cours de session, dans ses mots** : « j'aimerais bien que Brèche ait un kit plus
  noble et réserve tout l'aspect vraiment très Faille à un futur personnage » ; « il me fait penser à Galio : un rempart
  pour un royaume, un vrai protecteur » ; puis, sur la pierre de taille qui sortait du sol : « j'aime pas les remparts
  en vrai… voyons plutôt une vague d'énergie provoquée par ses remparts volants à lui ».
- Leçon : la consigne écrite (« violet de la Faille, pierre qui se soulève ») ne dit pas le caractère du héros. Quand
  Juan David est là, montrer une planche de travail TÔT (une heure de travail, pas cinq) et proposer la direction en une
  phrase ; ses armes (ici les remparts qui volent) sont souvent la source naturelle des effets.
- Une matière claire (marbre ivoire) sature en blanc sous l'éclairage de l'arène ; un joint lumineux de 4 cm devient une grille blanche (effet « tech »). Partir d'un albédo autour de 0,4 et vérifier sur une capture.
- Une forme qui se lève entre la caméra et le héros le cache (relecture DA) : toute vague ou pièce centrée sur le héros part à l'opposé de la caméra du joueur local.

## Attaques AAA, tâche planifiée du 2026-11-25 (Brèche « pierre », écartée)
- **Faute de coordination** : la tâche planifiée a livré et fusionné une Brèche « pierre qui se soulève » alors que Juan
  David avait donné une autre direction (vagues d'énergie, « kit plus noble ») dans une autre conversation, dont le
  travail était sur une branche sans PR à l'ouverture. Avant de prendre un héros ou un sujet : `git ls-remote --heads
  origin | grep <sujet>` et lire le rapport et le HANDOFF de CHAQUE branche du même sujet, pas seulement les PR ouvertes.
- Sons : « on dirait des sons pour des jeux en pixels » puis « des sfx de qualité, type réaliste, dark fantasy » →
  aucune synthèse (R-A9) ; « ça ne fait pas assez feu » (Sévère) → l'élément du héros domine chaque son.
- Un héros massif vu de dos cache ce qui part devant lui : faire porter l'effet par ce qui passe sur ses côtés.
- `Basis.scaled()` met à l'échelle dans le repère du monde : pour étirer un bloc penché, multiplier les colonnes.
- Suivre le chemin réel d'un son jusqu'à l'appel (un `return` plus haut rendait l'ultime muet).
- Sons d'alerte (2026-12-02) : temps fort AVANT la plus courte préparation, niveaux sur ~300 ms ; sinon « à écouter ».

## Lancement de partie et audit (2026-11-30)
- Champ « code BS ou n'importe quel mot » : décoder le code complet d'abord, traiter `BS-`, `BS ` et `BS`+14 caractères
  comme un code mal recopié ; tester le même contrat depuis le menu et le hub, effacer l'erreur dès la modification.
- Un parcours automatisé qui force boss et fin prouve que les scènes s'affichent, pas la durée d'une partie ni le retour par les vrais boutons ; consigner les limites de chaque capture. Les erreurs moteur pendant l'arrivée de Brèche sont une priorité même si la partie continue.
- Augments (2026-11-30) : « Je ne clique jamais dessus, je ne vois pas l'intérêt » pour le Sablier fêlé : tester la valeur d'un légendaire en mêlée et face à un boss sans renfort. Les cartes générales nomment la compétence, les cartes de kit nomment la vraie attaque. Vérifier la jauge, les plafonds et les effets réels des nouveaux ultimes avant d'évaluer leur puissance.

- Sortie de partie (2026-12-03) : une capture d'arène sous llvmpipe à 240 images dépasse 5 min ; 40 images + `--fixed-fps 30` en 720p suffisent. Un chemin de scène se prend sur la plus HAUTE scène qui contient le nœud (le Radôme instancie l'arène).

## Sessions du 2026-12-02 (effets, texte d'objet, cape, projection, typographie, curseur, esquive lue)
- Effet lancé depuis `play`/`_ready` pendant le chargement : `add_child()` refusé, nœud orphelin → déclencher à la 1re image ; reproduire avec le vrai chemin (`MatchSettings.intro = true`). Golden `.linux.json` : la rejouer en début de session cloud. Texte 3D d'info joueur : taille fixe à l'écran, capture avant/après.
- Test de simulation (cape) instable sous charge : pas fixe (`Skeleton3D`/`AnimationPlayer` en mode manuel + `advance(dt)`), phase cosmétique fixée, mesures identiques sous charge comme preuve.
- Un panneau `BILLBOARD_ENABLED` ignore l'échelle du nœud sans `billboard_keep_scale = true` (étoiles de 1 m au lieu de 0,3) ; l'additif tourne au blanc pur en compatibilité et se confond avec les losanges blancs de posture. Un choc plaqué sur la face d'un bloc est caché par le héros et l'ennemi : le faire jaillir au-dessus de l'arête. Forward+ (lavapipe) est tué faute de mémoire au Radôme : captures en `opengl3`, et le dire.
- Typographie : le 1 de Cinzel se lit « I » : tout chiffre à lire va en Inter ; changer une police partagée oblige à revoir chaque écran. Chiffres de dégâts en capture : `--fixed-fps 30` et une cible par chiffre (ils fusionnent).
- Curseur : relecture DA « NON » à la 1re passe (arc fin et croissant perdus sur une arène en courbes) ; signe en jeu = forme pleine ou anguleuse, asymétrique, contour sombre ≈ 90 %, trait ≥ 3 px ; glyphe 2D gardé droit.
- Test d'or rouge : rejouer sur `main` propre (worktree) avant d'accuser son lot ; un nouveau bonus de dégâts le déplace : prouver la cause en coupant le réglage avant de régénérer. Jamais deux Godot à la fois.
- Esquive lue : 2e fois qu'un effet lancé vers l'avant est caché (par la cible, vue de dos) → règle dans `bs-team-vfx`. Le même jour, `main` a avancé 5 fois pendant mes suites de 15 min : fusionner `main` et relancer à chaque fois, `data_version` suivant la plus haute.
- Mesure visuelle (couverture du héros, 2026-12-02) : rendu Forward+ (Vulkan logiciel, comme le PC), jamais `opengl3` :
  la compatibilité ignore `GeometryInstance3D.transparency` (Sévère mesurée à 60 % au lieu de 24 %). Sessions en parallèle :
  reprendre `data_version` juste avant de fusionner.
- Dissolution des ennemis : DA « NON » deux fois (grain blanc saturé ; croûte grise et taches blanches en mêlée : un bruit doux élargit le liseré).
  Marche : fil fin, émission ≤ 1, teinte du corps, bande calcinée ; juger une mêlée de 8 ; « haut » = os du squelette.
- Écran de crédits — licences : une mention ne suffit pas. OFL = texte complet LIVRÉ dans l'export ; CC BY = lien de licence + « modifié » ;
  l'année se lit dans le fichier de licence, pas dans une note du dépôt (Inter était « 2016 » au lieu de 2020).
- Lint des chaînes de `src/ui/` : même `"%s — %s"` compte (lettre + accent) ; concaténer, codes d'erreur sans espace.

## Missions à la demande du 2026-12-02 (bot de parties mesurées, signal de coop, FPS, son des portes)
- Corriger le bot AVANT la série : trois relances perdues (recul permanent sous 35 % de PV alors qu'il n'y a pas de
  régénération = héros collé au mur 10 min ; héros à distance au contact ; fin de boss lue sur `tree_exiting`, que
  l'entrée en scène déclenche). Lire les journaux des deux premières parties avant d'en lancer douze.
- Avec un bot, seuls les écarts entre héros (même bot) sont solides : ne régler ni les morts ni les PV des boss sur ses
  valeurs absolues. Ne pas mélanger dans un tableau deux versions de l'outil (champ absent ≠ 0).
- Signal de coop : mission sans message (4e fois) : base touchée avant de lire ces leçons → règle (Attentes, Pièges de `bs-avance`).
  Erreur de syntaxe = capture `-s` pendue : `timeout` + `SCRIPT ERROR`. Couleur seule ne dit pas QUI : étiquette « J3 ».
- Jour et nuit : un jour « correct » à l'œil était terne (relecture DA : NON, « gris, smog ») : ciel plus clair que la scène = scène
  écrasée. Ce qui a marché : soleil bas et fort, ombres lavande, pierre gris lavande, ciel cobalt, comparé côte à côte.
- Équilibrage : un banc figé sous-estime les zones au sol (Sévère validée au banc vidait les vagues 2× trop vite en partie) ; confirmer tout réglage par 2 parties mesurées avant de le dire fini.

## Son des portes (mission à la demande, 2026-12-02)
- Son jugé sur sa forme d'onde = faux : 97 % sous 400 Hz, muet sur portable et sans direction. Mesurer 400-5 000 Hz
- FPS : une vraie partie mesurée trouve ce qu'aucun test ne voit (aimant du Grand Recycleur : 4 491 erreurs) : lire le journal,
  pas seulement le tableau. Aller vite à la vague N : `--fixed-fps 60` sans écran + suspension (pas `time_scale`).
- Son des portes : son jugé sur sa forme d'onde = faux : 97 % sous 400 Hz, muet sur portable et sans direction. Mesurer 400-5 000 Hz
  (≈ −20 dB/300 ms) et ENREGISTRER le bus Master dans la vraie arène (`AudioEffectRecord`, Dummy) : niveau, gauche/droite.
  Un temps sauté (pause sautée à la reprise) joue deux sons d'un coup : vu par la relecture, pas par moi.

## Enchantement d'objets (2026-12-03)
- Un écran déjà plein (Forgeron) ne prend pas une section de plus : la 1re capture débordait en 1080p, passé en onglets.
  Capturer dès la 1re version d'un ajout d'interface, avant les tests fins.
- Retirer puis reposer une source de stats rend des PV dès qu'elle touche les PV max (F5) : ne poser qu'une fois.
- Une nouvelle clé dans un instantané casse le test d'or : ne l'écrire que si elle sert.
## Couvert contre les zones d'effet (2026-12-03)
- Un outil de capture `extends SceneTree` ne peut pas `preload` une scène dont le script appelle un autoload (Audio) :
  `load()` au moment de l'utiliser. Le cœur du combat (`combat.gd` et ce qu'il précharge) passe par
  `preload("res://src/core/game_data.gd")`, pas par l'autoload `GameData`.
- Trouver une mécanique « dans le GDD, pas dans le code » : les cas limites des GDD sont la mine (ici la ligne de vue).

## Viseur fixe, morceau 2 (nuit du 2026-12-03)
- Hauteur constante fausse dès que le héros quitte le sol (lévitation, rebord) : mesurer au-dessus du vrai sol. Tester
  par la trame (`submit_frame`), avec ET sans visée, pas en écrivant `aim_yaw` à la main (vu par la relecture).

## À-coups des boss (nuit du 2026-12-04)
- Un rapport de perf sans écran (`--headless`) ne dit rien des à-coups de chargement du PC : le préchargement en tâche
  de fond y est coupé. Chronométrer chaque morceau (scène, modèle, `_ready`) avant d'accuser un fichier.

## Coop sur toutes les cartes (nuit du 2026-12-05)
- Un test qui lit les vraies données (`map_catalog_test` sur `online`) casse quand on change la donnée : tester le
  repli avec des données de test, et chercher les tests qui lisent la clé avant de la changer.
- Un outil de capture `extends SceneTree` qui `preload` la session réseau ne compile pas (autoloads) : `load()` dans `_run`.

## Débit de la coop (nuit du 2026-12-06)
- Avant de rogner les instantanés, compter les octets par message (`_rpc_events`, `_rpc_slot`…) : ici l'état
  d'emplacement complet renvoyé à chaque gemme pesait autant que la moitié des événements.
- Une pointe de débit dans la seconde où l'invité fige (image > 250 ms) est un rattrapage, pas du trafic en plus :
  regarder `frame_max_ms` de la même seconde avant d'accuser un message.
- Un préchauffage qui instancie puis libère une scène ne garde rien de ce que son `_ready` a chargé : tenir une
  référence sur chaque ressource lourde (modèle GLB), sinon le cache la libère et la vraie apparition la recharge.

## Audit extérieur (2026-12-08)
- Un outil de mesure qui répond « tenu » n'est pas une preuve : `mesure_couverture_heros.gd` donnait 0 px de silhouette
  (critère M1 aveugle depuis les modèles Tripo et la tonalité commune). Lire la colonne brute (px) avant le verdict.
- Capture lancée depuis le menu : attendre la fin de `LoadingScreen` (30 images ne suffisent plus). `timeout` tue
  `xvfb-run` mais pas toujours Godot : le suivant affiche « profil en lecture seule » ; `pkill -f Godot` entre deux captures.

## Fissures du Fissureur (nuit du 2026-12-13)
- Mise en scène figée (`set_physics_process(false)`) : l'ennemi ne bouge plus, ses 3 zones s'empilent au même endroit
  et l'image montre un défaut qui n'existe pas en partie (rectangle orange = couloir suivant par-dessus). Déplacer
  l'acteur entre deux zones dans l'outil de capture avant de juger.
- Une même mise en scène donne des images à des instants différents d'un passage à l'autre (Vulkan logiciel) : ajouter
  une image en fin d'annonce (`4b-annonce-fin`) pour voir le pire cas du télégraphe, pas seulement un instant chanceux.
- Relecture DA « NON » à la 1re passe : un fil lumineux seul dans l'axe se lit comme l'éclair en racines banni, et des
  dalles noires « papier d'obsidienne ». Ce qui a marché : assombrir TOUTE la bande de danger avec un bord net cassé, et
  faire des plaques avec la texture du sol lui-même, soulevées par le bord côté lave.

## Malédictions et cadeau du Débordement (2026-12-15, `/bs-avance`)
- Une teinte d'équipe en émission sur un petit objet sombre se lit comme une boule de couleur plate (chaînes « roses »
  à la 1re capture) : la couleur va dans une fine rainure ou un ruban à l'albédo, le métal reste du métal.
- Un point d'apparition calculé « vers la Foreuse » tombait DANS sa collision (héros enfoncé à −0,9 m, explosion
  bloquée par le couvert) : poser un objet de jeu devant les défenseurs, et vérifier sa distance aux colliders en test.
- Regarder la 1re capture depuis la caméra de jeu a révélé deux défauts anciens que personne n'avait vus (caméra de départ
  face à sa propre Foreuse, Rancune sous la barre de compétences) : toujours lire tout l'écran, pas seulement l'effet.

## Envois du Débordement derrière le Fanal (2026-12-18, `/bs-avance`)
- Réussite : un défaut noté « reste » dans le HANDOFF avec sa cause chiffrée (x = 26, Fanal à 24) se corrige en une
  heure ; le test qui parcourt TOUS les envois × couloirs × places de l'anneau a vu rouge à 0,5 m de l'axe du Fanal.
- Leçon : un correctif « pour le mini-boss seulement » (retrait de 10 m) laissait le même défaut aux autres envois :
  corriger la règle commune (`clear_of_fanal`), pas le cas qui a été vu.
- Le skill `bs-avance` demandait un audit tous les 2-3 jours alors que Juan David a dit « sur demande » : relire les
  décisions de la mémoire du projet avant d'appliquer la cadence d'un skill.
