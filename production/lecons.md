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

## Modèles 3D des héros (refonte du 2026-11-17 au 2026-11-20)

### Ce que Juan David a refusé
- **Fantassin, retouches de l'ancien maillage** : deux versions retouchées ont été refusées. « Par pitié, regarde le splash art.
  Est-ce que ça y ressemble ? Recommence le modèle 3D pour ne pas te baser sur tes erreurs actuelles. »
- « C'est horrible mais par pitié regarde ce que tu fais » : jugé sur la seule planche face/dos, sans qu'il ait besoin d'ouvrir
  le jeu. Une planche de contrôle doit donc déjà être juste.
- Fantassin, après refonte : « Tu as très bien réussi pour les habits, mais les mains, la cape, l'épaulière et le visage ça va
  pas du tout. » Cape bleue : « un amas de texture » au lieu d'une cape. Cheveux à retravailler, pieds « un peu tordus ».
- « Ne t'arrête pas au strict minimum : s'il y a un visage avec un nez, le modèle doit en avoir un ; si tu vois des cheveux,
  il y a des cheveux à modéliser. »
- Épée du Fantassin : fine comme sur le splash art de référence, pas énorme comme sur un PNG ; arme et boomerang séparés du
  personnage (« pour qu'il puisse le lancer sans bugs »).
- Brèche, Sévère, Demain-9 : « les visages et coupes de cheveux ne ressemblent même pas aux splash arts », « ce ne sont pas les
  mêmes coupes ». « On est bien d'accord que tu reprends leurs modèles depuis 0 ? Ne repars pas sur tes anciennes erreurs. »
- Brèche : « un crâne LOOOONG », puis « est-ce que c'est un crâne humain, ça ? », « sa tenue a un problème, elle ne ressemble
  pas ». Ses cheveux vus de côté : « ça ne ressemble pas à des cheveux, ça ressemble à une proéminence du crâne », puis
  « ils flottent sur la tête, on dirait un chapeau ».
- Sévère : « elle a toujours un problème aux oreilles : elles sont super tombantes, parce que sur le splash art elle regarde
  d'un air hautain […] ses oreilles sont censées être plus hautes ». Pics « plutôt collés à son outfit, pas en lévitation ».
- Demain-9 : « le cou est retiré quand je regarde le profil, il est mis en arrière » ; cheveux « légèrement plus flottants
  comme sur le splash art » ; baskets à prendre dans le dossier des concepts.
- « Donc là, il n'y a aucun problème pour toi ? » : j'avais livré sans voir des défauts évidents. Ne jamais présenter un
  modèle comme réussi sans l'avoir contrôlé sous tous les angles.

### Pourquoi ces erreurs
- Je comparais seulement la vue de face au dessin. De face tout collait ; de profil et de dos, rien ne tenait.
- Les dessins montrent les têtes **menton levé** (Brèche, Sévère). Caler la tête sur ce dessin écrase le crâne, descend les
  oreilles et aplatit le visage. Il faut caler le visage dans la pose du dessin, puis remettre la tête droite.
- J'empilais des retouches locales (hauteur du crâne forcée, élargissement par rangées, oreilles déplacées) : chacune
  déformait un peu plus une tête humaine. Résultat : crâne carré, oreilles tombantes.
- Je jugeais avec la texture : elle cachait un visage plat comme un masque et des plis entre joue et oreille.
- Cheveux : épaisseur calculée dans la tête penchée au lieu de la tête droite, bord décollé du crâne de 4 à 6 mm,
  d'où l'effet « chapeau ».

### Ce qui marche (approuvé : « c'est quasiment parfait »)
- Repartir de zéro, jamais d'un ancien maillage. Tête MakeHuman (CC0) + 478 repères MediaPipe sur la référence HD
  (`design/art/trellis/<héros>_tpose_face.png`).
- Visage calé dans la pose du dessin, tête entière étirée **d'un seul bloc**, puis remise droite. Crâne et oreilles restent
  ceux d'une tête humaine ; seulement un léger agrandissement des oreilles si le dessin les montre grandes.
- Cheveux courts : coque qui suit le crâne, épaisseur nulle à la lisière, bord collé à la peau, cheveux courts peints sur la
  peau sous le bord, matière mate. Cheveux longs : coque + mèches (cartes alpha) arrêtées sur la silhouette du dessin.
- Corps texturé depuis la référence T-pose HD (recalage SIFT + plaque mince), dos depuis la planche de poses.
- Chaussures modélisées pour de vrai (semelle, empeigne) d'après les concepts, cape modélisée (pas une texture plaquée).
- Habits du Fantassin : réussis du premier coup (projection face/dos de la planche sur un corps en anneaux).

### Méthode pour les héros suivants
1. Lire la planche de poses, la référence HD et les scènes d'attaque (`vfx_*`, `wpn_*`) avant de modéliser.
2. Repartir de zéro ; réutiliser seulement le squelette et les animations du jeu (mêmes noms de nœuds).
3. Contrôler à chaque version : planche référence | face | 3/4 | profil | dos, **plus la géométrie sans texture**.
4. Se poser la question « est-ce une tête humaine ? » de profil et de dos avant d'envoyer quoi que ce soit.
5. Lister honnêtement ce qui ne va pas encore dans le compte rendu.
6. Intégration : mêmes noms de nœuds que l'ancien GLB, tests `tests/integration/heroes/` verts, captures depuis la caméra de jeu.
Outils : `tools/blender/heros_splash/` (voir son README).

### Articulations (2026-11-22)
- Refusé : « de sérieux problèmes d'articulations, bras, coudes, épaules », « je n'ai pas ce ressenti sur les personnages ».
  Les trois héros avaient été validés en T-pose seulement ; dans le jeu, chaque membre était un tube qui tournait d'un bloc.
- Cause : poids de peau calculés à la main le long de chaque tube, et aucun contrôle dans les poses du jeu avant l'intégration.
- Méthode : `tools/blender/heros_splash/README.md`, « Articulations » (poids repris du corps MakeHuman, plaques sur un seul os,
  planche de contrôle dans les vraies poses du jeu). Un héros ne s'intègre plus sans cette planche, comparée aux vues bras
  baissés de sa planche de référence. Une T-pose réussie ne prouve rien sur le héros en mouvement.

### Corps des héros refait (2026-11-22, soir)
- Refusé : après la reprise des poids, « je ne vois aucune diff », « répare les modèles pour qu'ils soient comme il se doit ».
  J'avais livré une correction invisible en jeu et renvoyé vers des fichiers. Une correction se juge dans le jeu, et se
  montre par une capture avant / après depuis la caméra de jeu, pas par un diff.
- Cause de fond : le corps était un assemblage de tubes. Refaire les poids d'une forme fausse ne suffit pas.
- Ce qui marche : corps MakeHuman mis aux mesures du squelette, habillé à la largeur du dessin, lié bras baissés
  (`tools/blender/heros_splash/README.md`, « Le corps »). Plaques sur un seul os, jamais allégées après coup.
- Pièges rencontrés : le dessin n'est ni symétrique ni aux proportions du squelette (repères de hauteur, corps centré
  sur les os) ; redresser la colonne os par os donne un ventre rond (tronc d'un bloc) ; le squelette de Sévère avait
  les épaules 11 cm trop larges (`os_x`) ; les cibles « race » de MakeHuman sont le corps entier, les cibles
  « universal … averageweight » sont vides.
- Blender tourne dans le cloud (module `bpy`) : pas besoin du PC de Juan David ni du MCP pour construire et contrôler.

### Silhouette comparée à la planche (2026-11-23)
- Refusé : « proportions difformes » (Demain-9), « bras en caoutchouc » (Sévère). Le corps du 22 avait été contrôlé en
  argile et dans les poses du jeu, jamais posé à côté de la planche. Toute livraison de personnage passe par
  `comparer_planche.py` : modèle et planche côte à côte, même pose, même hauteur.
- Causes : squelette qui n'a pas les proportions du dessin (bassin trop bas, axe pris au milieu des mains alors qu'un
  bras est dessiné plus long) ; gabarits tracés à la main, faux de 10 à 40 % (bras de Sévère 10 cm au lieu de 6,5, jambes
  de Demain-9 trop fines) ; membre qui prend le profil lisse du gabarit ; main posée dans une manchette ouverte ;
  texture lue sur le fond du dessin.
- Ce qui marche : mesurer les membres sur le dessin lui-même, ne suivre le dessin que dans ses grandes lignes pour garder
  muscles, coude et genou du corps, raccorder la main au même maillage. Une cible musculaire MakeHuman à 0,9 ne se voit
  pas ; il faut 1,3 et plus pour un corps sec.
- Un rendu Cycles surexposé ne dit rien de la peau en jeu : le jeu a son propre éclairage. Juger la matière sur la capture
  en jeu, la forme sur l'argile et la planche.

### Retour point par point sur Demain-9 et Sévère (2026-11-23, soir)
- Refusé : jambes « ultra fines », chevilles pas attachées aux chaussures, chaussures différentes, bras de la manche
  « énorme », gant qui suit la manche et pas le bras, cheveux ; pour Sévère, pieds, couleurs de la cape sur les jambes,
  cornes « enlevées », cape « bizarre sur les côtés ».
- Une comparaison d'ensemble ne suffit pas : après la silhouette, comparer chaque partie en gros plan (pieds, mains,
  tête, accessoires) à la planche, et chercher s'il existe une planche dédiée (`wpn_demain_9_sneakers_v1.png` existait).
- L'outil de contrôle ne dessinait pas les pièces attachées à un os : les cornes de Sévère étaient dans le jeu mais
  absentes de l'image envoyée. Une image de preuve qui omet une pièce passe pour une régression.
- Causes : gabarit des jambes relevé trop étroit sous les lames ; épaisseur du bras mise au facteur de sa hauteur (un
  avant-bras montre son petit côté de face) ; manche mesurée bras en croix, quand elle pend ; cape en cône au lieu de la
  silhouette de la planche ; jambes cachées par la robe texturées avec le tissu ; pieds à plat alors qu'elle flotte.
- Les planches ne sont pas cohérentes entre elles (avant-bras droit de Demain-9 : jaune bras en croix, ganté de noir bras
  baissés). Quand deux vues divergent, suivre celle que Juan David cite.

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
