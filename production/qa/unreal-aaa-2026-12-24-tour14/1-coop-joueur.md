# T14 : coop en ligne Unreal, vue par le joueur (PR 520, tête fdb9202b)

**Verdict : fusion conseillée du point de vue du joueur, sans P0. Mais ne pas inviter de vrais joueurs avant d'avoir corrigé les 4 P1** : alliés sans nom ni couleur dans l'arène, événements sans repère chez l'invité, progression muette et moments de partie muets chez l'invité. Ce verdict ne couvre ni les règles ni la sécurité (autre relecteur), et suppose une compilation sur le vrai moteur.

Conditions : code relu, `run.sh menus` 25/25 vert, aperçus de menus regardés (planche `t14-net-joueur.jpg`). **Rien n'a tourné dans Unreal, aucune partie à deux n'a été vue ni entendue : le jeu est plafonné à 7.** Chemins relatifs à `unreal/BestSlayer/Source/BestSlayer/Private/`.

## Sensations de l'invité : 6,5/10 (lu dans le code)
Bon socle : héros prédit, coup senti au contact (N-34), 9 trames d'entrée répétées contre les pertes.
Faiblesses : la marge d'esquive fond avec le ping ; les ennemis se figent un instant sur liaison perturbée.

| Aller-retour | Annonce vue plus tard | Esquive prise en compte plus tard | Marge perdue | Reste sur une préparation de 0,55 s (Faucheur) |
|---|---|---|---|---|
| 30 ms | 15 ms | environ 48 ms | environ 63 ms | 0,49 s |
| 80 ms | 40 ms | environ 73 ms | environ 113 ms | 0,44 s |
| 150 ms | 75 ms | environ 108 ms | environ 183 ms | 0,37 s |

Calcul : aller-retour + 2 trames de tampon (`net.json > prediction_buffer_target`). Le corps ennemi est en plus affiché 100 ms en retard. À 30 et 80 ms : jouable selon ce calcul. À 150 ms : un tiers de la fenêtre a disparu.

- [P2][probable] **E63** Esquive « réussie » mais dégâts quand même à 150 ms — l'invité se voit en ruée, l'hôte le juge environ 108 ms plus tard, sans compensation. Preuve : `rewind_max_ms` (250) est lu dans `Net/BSNetConfig.cpp:43` puis jamais utilisé ; seul le PvP recule. Godot : pas mieux (`src/net/position_history.gd:7`), donc pas un écart de portage. Correction attendue : tolérer une ruée déclenchée avant l'impact du point de vue de l'invité, plafonnée. Critère de réussite : à 150 ms, une ruée lancée 100 ms avant l'impact vu ne prend aucun dégât.
- [P2][probable] **E64** Ennemis qui se figent puis sautent quand la liaison se dégrade — au-delà de 5 % de pertes, l'envoi passe à 15 par seconde (écart 67 ms), mais le retard d'affichage reste 100 ms au lieu des 2 périodes (133 ms) prévues : chaque paquet perdu donne environ 33 ms d'arrêt. Preuve : `Net/BSNetReplica.cpp:27` (délai fixe hors PvP), `Net/BSNetTime.cpp:210-216`, aucune extrapolation dans `FBSNetInterpolation::Sample`. Correction attendue : adapter le délai à la période, comme en PvP. Critère de réussite : 5 % de pertes à 15 Hz, aucun arrêt sur une perte isolée.
- [P2][certain] **V72** Volant : éclat d'atterrissage avant le point de chute — le corps est encore 0,9 à 1,7 m en arrière quand l'éclat et le son partent (17 m/s, 50 à 100 ms). Preuve : l'état s'applique à la réception (`Net/BSNetReplica.cpp:148-152`), la position 100 ms plus tard ; `Net/BSNetReplicaActors.cpp:451-456` prend `GetFeet()`. Correction attendue : retarder l'état de la même durée que la position, ou poser l'éclat à la fin prévue du piqué. Critère de réussite : écart sous 0,3 m entre éclat et corps posé.

## Ce que l'invité voit et entend : 5,5/10 (lu dans le code)
Bien couvert : ennemis, élites, tirs, zones et impacts de boss, cris, mort, musique, butin, marchand, forge.
Les manques sont surtout sonores, plus les repères d'événement.

- [P1][certain] **E62** Événements sans repère — l'annonce passe 3 à 4 s, puis l'invité n'a ni flèche, ni nom, ni distance, ni temps restant pour l'autel, le marchand et le portail de Faille. S'il a raté l'annonce, il doit chercher. Preuve : `GetGuides`, `GetEventLine` (`Match/BSMatchDirector.cpp:1369, 1405`) dessinés par `Match/BSMatchHud.cpp:660, 941` ; aucun équivalent dans `Net/`. Godot : `src/net/event_mirror.gd` donne temps restant et point d'intérêt à l'invité. Correction attendue : envoyer nom, position, fin ; réutiliser le même dessin. Critère de réussite : même flèche et même compte à rebours (à 1 s près) chez les deux.
- [P1][certain] **S38** Progression muette — montée de niveau, ramassage d'or et d'éclats, prise de carte : aucun de ces sons chez l'invité. Preuve : joués seulement par `Progression/BSProgressionSubsystem.cpp:206, 215, 749` pour l'emplacement 1 de l'hôte ; `Net/BSNetGuestWorld.cpp:1219` retire le butin sans son ; `hero.level_up` et `pickup.gem` absents de `Net/`. Godot : `hero_progress.gd:83-84` joue son et voix au niveau. Correction attendue : rejouer ces sons quand niveau, bourse ou objet change. Critère de réussite : même son que l'hôte dans les 150 ms.
- [P1][certain] **S39** Moments de partie muets — ouverture de Faille, gong d'autel, marchand, tambour et ouverture des portes, arrivée des groupes, choc du dernier coup, chute et grondement du boss vaincu : hôte seulement. L'invité perd aussi l'indication « d'où vient la vague ». Preuve : `Match/BSMatchDirector.cpp:127, 144-161, 465, 509-515, 929-930` et son `match.group_spawn` ; annonces relayées sans son (`Net/BSNetHostWorld.cpp:1411-1413`). Godot : `src/net/replica_world.gd:519` joue `rift_open`. Correction attendue : joindre le son et sa position à l'annonce ou au repère. Critère de réussite : liste de ces sons entendue chez l'invité sur une partie.
- [P2][certain] **S40** Sons d'alerte de boss absents — sifflement avant le saut du Contremaître, crochet planté, départ de charge, mortier, visée et crachat du Crapaud, préparations nommées de l'Astrarique. Le son générique de préparation reste (`Audio/BSAudioSubsystem.cpp:533`). Preuve : `Bosses/BSContremaitre.cpp:331, 617, 747`, `Bosses/BSCrapaud.cpp:167, 457, 674`, `Bosses/Astrarique/BSAstrarique.cpp:192, 311` ; aucun de ces noms dans `Net/`. Correction attendue : les redire comme les impacts (N-35). Critère de réussite : sifflement entendu avant chaque saut.
- [P2][certain] **V73** Portes et portails de vague jamais « ouverts » — chez l'hôte ils s'embrasent au moment de la sortie ; chez l'invité ils restent en veille. Preuve : `SetOpen` appelé en `BSMatchDirector.cpp:926` seulement ; l'événement décrit le repère sans cet état (`Net/BSNetHostWorld.cpp:839-847`). Correction attendue : envoyer l'état. Critère de réussite : même éclat chez les deux.
- [P2][certain] **E65** Autel et marchand en formes simples — l'hôte charge le vrai modèle (`BSMatchDirector.cpp:230, 1336`), l'invité n'en passe aucun (`Net/BSNetGuestWorld.cpp:1081`). Correction attendue : même modèle. Critère de réussite : captures identiques.

## HUD et alliés : 5,5/10 (lu dans le code)
Vie, jauges, viseur, boss, menaces, cartes et liste d'équipe sont là. Reconnaître un allié dans l'arène et suivre sa relève est faible, chez l'hôte aussi.

- [P1][certain] **U66** Alliés anonymes dans l'arène — ni nom, ni couleur, ni contour au-dessus d'eux ; deux Sévère sont identiques. Le contour de soi est toujours celui de J1 : l'invité vert dans la liste est blanc à l'écran. Preuve : `Vfx/BSAaaHeroLook.cpp:95-102` (héros local seul, `LocalSlot` jamais posé par `Net/`) ; `hud.ally.tag` inutilisé dans la source Unreal. Godot : contour et étiquette sur chaque héros (`src/ui/hud_allies.gd:162-195`). Correction attendue : étiquette et contour à la couleur du joueur. Critère de réussite : à 4 dont deux héros identiques, chaque allié nommé en moins d'une seconde sur une capture à 15 m.
- [P2][certain] **U67** L'hôte ne sait pas quand un allié revient — il lit toujours « À terre · à relever », sans délai ni progression ; l'invité, lui, voit les deux. Preuve : `UI/Hud/BSRunHudWidget.cpp:225-228` ne remplit ni `Seconds` ni `Revive` ; `Net/BSNetGuestRunWidget.cpp:379-382` si. Correction attendue : mêmes champs. Critère de réussite : mêmes textes chez les deux.
- [P2][certain] **U68** Pseudos absents en jeu — liste et signaux disent « J3 · Demain-9 », puis un avis dit « Camille est de retour » : lien à deviner. Preuve : `UI/Hud/BSRunHudBoard.cpp:389`, `UI/Hud/BSRunHudSignals.cpp:185`. Correction attendue : pseudo s'il existe. Critère de réussite : même nom au salon, en liste et dans les avis.
- [P2][certain] **U69** Boss intermédiaires non annoncés — après les vagues 8 et 16, l'hôte lit « Boss dans N s », l'invité « Vague suivante ». Preuve : `Match/BSMatchHud.cpp:932` contre `Net/BSNetGuestHud.cpp:891` ; `arena_waves.json:279-282`. Correction attendue : envoyer « boss ensuite ». Critère de réussite : même ligne chez les deux.
- [P2][certain] **S41** Signal d'un allié silencieux — seul l'auteur l'entend ; hors regard, il passe inaperçu. Preuve : `Net/BSNetOverlayWidget.cpp:202`, `ShowTeamSignal` sans son (`Net/BSNetSubsystem.cpp:1037-1045`). Godot : tintement chez tous (`src/ui/hud_signals.gd:93-97`). Correction attendue : son à la réception. Critère de réussite : tintement chez les 4.
- [P2][certain] **U70** Autel, marchand et portail non signalables — viser l'autel et appuyer pose un simple point de ralliement, chez l'hôte comme chez l'invité. Preuve : `Net/BSNetHostWorld.cpp:487-499` et `Net/BSNetGuestWorld.cpp:353` ne gardent en pratique que butin et stèles. Godot : `event_poi` est le premier des objets signalables (`src/ui/hud_signals.gd:24`). Correction attendue : les ajouter. Critère de réussite : losange d'objet posé sur l'autel.
- [P3][certain] **U71 (a)** Série sans barre de temps restant chez l'invité (`Match/BSMatchHud.cpp:858` contre `Net/BSNetGuestHud.cpp:869-881`), et série laissée affichée avec l'étal.
- [P3][certain] **U71 (b)** Option « viseur » ignorée par l'invité, viseur gardé devant l'étal (`Match/BSMatchHud.cpp:305` contre `Net/BSNetGuestHud.cpp:350`).
- [P3][certain] **U72 (a)** K.O. : « un allié doit vous relever » alors que tout le reste tutoie ; l'invité ne lit pas qu'un allié peut le relever pendant le délai (`fr.po:895`, `Net/BSNetGuestHud.cpp:1092-1095`).

**Signaux : le point demandé est bon.** L'identifiant part de 1, il est unique et stable (`Net/BSNetSubsystem.cpp:1043`), relayé à la marque (`BSNetOverlayWidget.cpp`, `M.Id`), et le côté choisi est gardé d'une image à l'autre. Je n'ai trouvé aucun cas où deux marques s'échangent ou sautent.

## Accueil et salon : 7,5/10 (aperçu hors moteur)
Lisible en 16:9 et 4:3, erreurs qui disent quoi faire, attente chiffrée, adresse Internet masquée, noms longs tenus. « Rejouer ensemble » ramène bien au salon, avec la consigne.

- [P3][certain] **U73** Deux cartes au même nom — la Cour de nuit et la Cour de jour s'appellent toutes deux « Cour des Astres » ; seule la ligne grise les distingue, et elle manque dans le résumé du choix du héros. Preuve : `arena_maps.json:43-47` (`time_key` non utilisé par les menus Unreal), aperçu `coop_chargement`. Correction attendue : « Cour des Astres · jour ». Critère de réussite : deux noms différents.
- [P3][certain] **U74** Départ volontaire de l'hôte titré « Connexion perdue » — la ligne dessous est juste, le titre accuse la liaison. Preuve : `UI/Menus/BSMenuOnline.cpp:1650`, aperçu `reconnexion_finie`. Correction attendue : titre « Partie terminée ». Critère de réussite : titre conforme au motif.
- [P3][certain] **U72 (b)** « D'où viennent vos dégâts » sur la fin, à côté du tutoiement (`fr.po:1625`, aperçu `fin_en_ligne_4_3`).

## Tableau hôte / invité

| Élément | Hôte | Invité | Preuve |
|---|---|---|---|
| Réponse de ses coups | immédiate | immédiate, chiffre après l'aller-retour | `Net/BSNetGuestWorld.cpp:1469-1475` |
| Ennemis, élites, tirs | oui | oui, 100 ms de retard | `Net/BSNetReplica.cpp:403-452` |
| Zones et impacts de boss | oui | oui | `Vfx/BSVfxWorld.cpp:545-658` |
| Sons d'alerte propres aux boss | oui | **non** | `Bosses/BSContremaitre.cpp:747` |
| Arrivée, phase, mort de boss | oui | oui | `Net/BSNetGuestWorld.cpp:1010`, `BSNetGuestHud.cpp:426-445` |
| Chute et grondement du corps | oui | **non** | `Match/BSMatchDirector.cpp:509-515` |
| Annonces d'événement (texte) | oui | oui | `Net/BSNetHostWorld.cpp:1411` |
| Sons d'événement et de Faille | oui | **ouverture muette**, fin et acceptation oui | `BSMatchDirector.cpp:127-161, 996-1000` |
| Flèche, nom, temps d'événement | oui | **non** | `BSMatchDirector.cpp:1369, 1405` |
| Portes : veille puis ouverture | oui, avec son | **veille seule, muette** | `BSMatchDirector.cpp:926-930` |
| Modèle d'autel, de marchand | vrai modèle | **formes simples** | `Net/BSNetGuestWorld.cpp:1081` |
| Son de niveau, or, éclats, carte | oui | **non** | `Progression/BSProgressionSubsystem.cpp:206-215, 749` |
| Marchand, forge, cartes, relances | oui | oui | `Net/BSNetGuestHud.cpp` (PaintStall), `BSNetGuestRunWidget.cpp:215` |
| « Boss dans N s » avant un boss intermédiaire | oui | **« Vague suivante »** | `BSMatchHud.cpp:932`, `BSNetGuestHud.cpp:891` |
| Barre de temps de la série | oui | **non** | `BSMatchHud.cpp:858` |
| Délai et relève d'un allié | **non** | oui | `BSRunHudWidget.cpp:225-228` |
| Nom ou couleur sur l'allié dans l'arène | **non** | **non** | `Vfx/BSAaaHeroLook.cpp:95` |
| Contour de soi à sa couleur | oui | **toujours celle de J1** | `Vfx/BSAaaHeroLook.cpp:99` |
| Signal reçu avec son | **non** | **non** | `BSNetSubsystem.cpp:1037` |
| Pause, gel, ralenti | non | non | N-05, voulu |
| Convoi, Faille Instable, coffres | absents | absents | `events.json:56, 78` (solo seulement), voulu |

## Pas vérifié
- Aucune partie réelle à 2 ou 4, aucun son écouté, aucune image de combat : lisibilité à 4, fluidité et volumes restent à juger.
- 30, 80 et 150 ms avec pertes : calculés, pas joués. À tester avec les options de liaison simulée.
- HUD de l'invité : lu, jamais vu (aucun aperçu ne le dessine à côté de celui de l'hôte).
- Présence des modèles importés (autel, marchand) dans le projet Unreal.
- Vrai confort de reconnexion après coupure : seuls les écrans ont été vus.

## Ce qui est déjà bon
- Le coup de l'invité répond au contact, sans faux critique ni fausse jauge pleine.
- Salon, erreurs et retour au salon sont clairs et proches du niveau final.
- Zones et impacts de boss sont redits par l'hôte, donc fidèles.
