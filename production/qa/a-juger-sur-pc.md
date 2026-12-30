# À juger sur le PC, dans l'ordre

Liste tenue par le fil « Contrôler la qualité AAA de la version Unreal ». Elle ne contient que ce qui ne se juge pas au cloud :
compilation MSVC, images, sons, cadence. Les défauts eux-mêmes sont dans `ecarts-aaa-unreal.md`.

**Règle.** Un rang ne commence que si le précédent est vert, sauf mention. Pour chaque ligne : garder une capture (ou un extrait du journal)
dans `production/qa/evidence/unreal-retour/`, nommée par son numéro, et noter **oui**, **non** ou **pas vu**. Rien n'est « fini » sans preuve.

Commande de départ, tous programmes Unreal fermés : `unreal\tools\matin.ps1 -Retour`.

## Rang 1 : est-ce que ça tourne ?

| N° | À vérifier | Réussi si |
|---|---|---|
| P01 | Compilation MSVC | aucune erreur ; aucun dossier mis de côté par le script |
| P02 | Import des modèles, sons et matériaux | aucun rapport rouge ; aucun « absent » ou « introuvable » dans le journal ; les 41 nœuds de shader des effets compilent (jamais compilés au cloud) |
| P03 | Tests dans Unreal, dont ceux qui ne tournent que là | tout vert, dont `BestSlayer.Menus.World`, `BestSlayer.HeroSequence.World`, `BestSlayer.Enemies.World` |
| P04 | Accueil, puis une partie de chaque héros jusqu'au boss | pas de plantage ; héros et boss texturés, ni gris ni en formes simples |
| P05 | Fermer le jeu puis le relancer | profil, réglages et touches gardés, sur le vrai disque Windows |

## Rang 2 : est-ce qu'on y joue bien ?

| N° | À vérifier | Réussi si | Écarts |
|---|---|---|---|
| P06 | Personnages en vue de jeu, Fonderie puis Radôme | héros et ennemis se détachent du décor sans liseré épais | R22, R31, R01 à R08 |
| P07 | Caméra : épaule, murs, foule, secousses | ne traverse rien, ne tremble pas, ne reste jamais figée | C03, C11, C14, C46 |
| P08 | Boss qui arrive pendant la mort ou le retour du héros | vue rendue au héros, boss cadré | C38, C46 |
| P09 | Attaquer, viser et lancer la compétence en courant, clavier et manette | le corps suit le viseur, aucune touche perdue ou collée | C09, C21, C29, C37 |
| P10 | Cartes, pause et perte de fenêtre pendant une charge ou un ultime | aucun coup ne part seul au retour | H23, H24, H39, T04 |
| P11 | Annonces des boss et des ennemis au sol | la zone se lit avant le coup, sans cercle plat, et correspond à ce qui blesse | E03, E26, E37 |
| P12 | Sens et couleur des décalques de zone, zone rouge du tutoriel | décalque à l'endroit, rouge lisible sur sol clair et sombre | FX, tutoriel |
| P13 | 60 ennemis, dont 8 Tanks près d'un socle | image à 16,6 ms ou moins | E30 |
| P14 | Mort de l'Astrarique | les 21 pièces `SM_…` importées, à leur place et texturées ; aucune image au-delà de 16,6 ms, de l'agonie à l'éclatement | B27 |

## Rang 3 : est-ce que c'est beau et clair ?

| N° | À vérifier | Réussi si | Écarts |
|---|---|---|---|
| P15 | Effets en mêlée : lueurs, réfraction, coup de lentille d'ultime | pas de blanc qui mange l'écran, héros toujours visible | V01 à V35, C42 |
| P16 | Silhouette du héros derrière un obstacle | visible sans gêner ; aucun damier ni matériau manquant | FX |
| P17 | Arrivée des quatre boss | porte, saut, Faille et sortie de terre lisibles, sans repère en double | B18, B22, B28 |
| P18 | Mort des quatre boss | chaîne du Contremaître dans la main puis couchée au sol ; pièces, dissolution, flaque qui s'étale | B19, B21, B25, V25 |
| P19 | Arrivées, morts, retours et victoire des quatre héros | poses justes sur les vrais squelettes, remparts de Brèche posés | C35, C36, H16, H07 |
| P20 | Charge de Sévère, lance de Demain-9, onde de Brèche, lames du Fantassin | l'effet part du membre qui frappe et touche la cible | H02 à H45 |
| P21 | Dalles du Fissureur, nom de l'Élite Volant | faces et matière justes, nom jamais caché par les ailes | E25, E28 |
| P22 | Radôme : piste, poussière, ciel, flaques | clair comme la capture Godot, aucune traînée violette | R14 à R16, R34 |
| P23 | HUD, cartes, pause, options en 16:9, 21:9 et 4:3 | rien de coupé ni de superposé, barres d'ennemis bien placées | U01 à U27 |
| P24 | Touches : changer l'esquive en AZERTY et à la manette, relancer | la nouvelle touche agit et s'affiche partout | C13, C43, U12, T03 |

## Rang 4 : à écouter, casque sur les oreilles

| N° | À vérifier | Réussi si | Écarts |
|---|---|---|---|
| P25 | Vague pleine avec boss | aucun coup ni alerte coupé ; 64 voix réelles dans `au.debug.sounds` | S13 |
| P26 | Impacts, parades, orbes renvoyés des quatre héros | matière et poids distincts, pas de bouillie | S01, S05, S07 |
| P27 | Les quatre boss, de l'arrivée à la mort | chaque attaque dangereuse s'entend venir | S22 à S25, S30, S31 |
| P28 | Défaite contre le Grand Recycleur | la scie se tait | S19 |
| P29 | Musique : accueil, vague, boss, victoire, défaite | passages sans trou ni saut, tempo suivi | S06, S09, S20 |
| P30 | Volumes à 50 %, en partie et au tutoriel | mêmes niveaux partout | U16, T08 |
| P33 | Soigneur et Volant en vague | on les reconnaît à l'oreille, sans les confondre avec un autre ennemi | E27, S34, S37 |
| P34 | Nuit Néon à la Fonderie, puis Fissureur au milieu de l'arène | ciel et brume du château s'éteignent puis reviennent ; les dalles levées ont la pierre du sol | R36, R37 |
| P35 | Tourner et foncer autour de l'autel, du Marchand et du coffre, avec des ennemis | le héros s'arrête net sans rester coincé, les ennemis passent | E45, E61 |
| P36 | Tests `BestSlayer.PvP` complets, puis Ressac et Citadelle inversée près du Fanal | Fanal et héros adverse immobiles, monstres attirés ; flèches vues avant le coup | H60, U60 |
| P37 | 60 ennemis, Tank au contact, coup final en foule, `stat unit` affiché | les deux côtés du cône du Tank se voient ; temps d'image noté ; aucune pierre ne change d'un coup | V63, V69, V71 |
| P38 | Coop à deux PC, liaison simulée à 30, 80 et 150 ms, une partie complète côté invité, puis coupure et retour | esquives justes à 80 ms ; repères et sons comme chez l'hôte ; alliés reconnus à 15 m ; aucun PV perdu au retour | U42, E62 à E68, S38 à S41, U66 à U70 |
| P39 | Cour de nuit, de jour (`-BSMap=cour`, `cour_jour`) et observatoire : une vague face à l'ouest, chaque couleur de zone, sortie du boss par la vraie porte, `stat unit` | faucheur et tireur repérés à 12 m ; zones lisibles à 15 m de jour ; 60 images par seconde avec 60 ennemis | R60 à R65, V79, E70 |

## Rang 5 : tutoriel et entraînement

| N° | À vérifier | Réussi si | Écarts |
|---|---|---|---|
| P31 | Tutoriel complet avec les quatre héros, clavier et manette | chaque étape se valide à l'endroit indiqué | T01 à T04 |
| P32 | Entraînement : dix relances de boss, changement de boss en pleine attaque | aucun reste d'effet, aucun corps qui s'enfonce, mémoire stable | B26 |
| P40 | Entraînement en Fonderie : appeler le Contremaître avec les épaves posées, puis le Grand Recycleur | il sort de sa porte sans être pris dans une épave ; les épaves reprennent leurs places | T11, T12 |

## Rang 6 : suites de la comparaison avec Godot

| N° | À vérifier | Réussi si | Écarts |
|---|---|---|---|
| P41 | Traverser une foule et un boss au dash puis en marchant | le héros passe comme dans Godot, jamais coincé | E73 |
| P42 | Les trois réglages de daltonisme, en arène, face à chaque zone de danger | couleurs changées et lisibles à 15 m | U78 |
| P43 | Coop à deux : ultime d'un allié, repères d'un allié à 30 m | l'invité voit et entend l'ultime ; repères lisibles | E90, U75, U76 |
| P44 | Tutoriel : écouter le décor | aucune ambiance de la Fonderie | S42 |
| P45 | Vague pleine, après `setup_materials.py` : tuer et frapper des ennemis | quatre morts différentes, bascule et recul visibles, trois aspects par type, silhouettes intactes | R69, R70, R71 |
| P46 | Fonderie : départ de partie, dalles aux points de porte, caméra sous la poche de l'est | porte de forge en face ; dalles lisibles sans distraire ; la poche ne bouche pas la vue | R66, R67, R44, R47 |
| P47 | Sons : cartes, vie basse, Faille ouverte puis fermée (après `import_audio.py`) | trois gestes distincts ; battement discret ; la Faille se tait en se fermant | S11, S14, S16, S45 |
| P48 | Cour de jour, après `setup_play_materials.py` : une zone de chaque couleur à 6, 11 et 15 m | les cinq se lisent, surtout la bleue ; vague pleine sans blanc brûlé | V79, V92, V69, V63 |
| P49 | Mêlée serrée, puis objet ramassé dos à des portes | barres effacées sur le héros ; pastilles de porte au-dessus du fil, séparées | U97, U103 |
| P50 | Débordement, après `build_fonderie.py` : bords de la cour, contour adverse en mêlée, forge en combat, fin pendant un tourbillon | sol jusqu'aux murs et 60 images par seconde ; adversaire reconnu aussitôt ; menace de droite visible | R53, R51, U77, V80, U105 |
| P51 | Débordement : boss du centre avec monstres vivants dans une moitié, puis une Meute adverse à côté d'une vague, puis chaque Fanal de près | les monstres ne suivent pas un héros dans la fosse ; l'envoi adverse se reconnaît au sol ; ni vapeur ni flamme autour d'un Fanal sain | E102, V97, R76 |
| P52 | Coop à deux, avec le mutateur Nuit Néon et un allié Sévère : coups et objets d'un allié, fin de partie, profil de l'invité, une coupure puis un retour | un coup, un effet, un son ; même nuit chez les deux ; or et progrès de l'invité comptés une seule fois | V89, V90, R72, E93, E94 |
| P53 | Après `setup_play_materials.py` : zones de foudre et de Faille côte à côte dans la Cour de jour ; mêlée contre cinq ennemis serrés | bleu et violet distingués aussitôt ; chaque chiffre se rattache à sa cible | V92, V93, V98, V99 |
| P54 | Cour de jour, de haut et à hauteur de héros | ombre du héros nette ; le sol se lit comme un plein jour, sans paraître uni ni terne | R61, R73 |
| P55 | Coop à deux avec de la latence : invité contre la Mère-Crachat, dernier coup d'une vague, étal, deux niveaux d'affilée | aucun accroc sur les œufs ; pose figée brève sans glissement ; mêmes ennemis et même étal que l'hôte | E96, E98, R75, U99, U101 |
| P56 | Hub, dossier `hub/` des preuves (`matin.ps1 -Retour`, PR 565) : départ, atelier, éclair du mannequin, foyer et stèle à 2 m ; temps d'image | vrais modèles et matières ; ombres sans fuite ; étoile de la stèle allumée ; bois pas trop clair ; charbons du foyer pas trop bruns | U45 à U48, R78, R79 |
| P57 | Débordement : test `PvP.World.ExplosionEpargneEnvoyeur`, puis au moins quatre envois adverses pendant une vague, néons gris chaud | test vert ; signe et couleur de l'envoyeur lisibles en foule ; aucun néon ambre | E100, V97, R76 |
| P58 | Débordement : Entrée réglée sur une action du héros, puis un envoi ; un monstre poussé hors de la cour | la touche affichée envoie, et elle seule ; le monstre revient dans sa moitié | U112, E106 |
| P59 | Débordement à deux machines, à 0, 80 et 150 ms (`-BSNetLag=`), puis une coupure (`-BSNetCut=20:8`) : duel, envoi, forge, boss, fin | coups sentis comptés ; aucune saccade ; chaque coup reçu s'entend une fois, avec la bonne direction ; même bilan des deux côtés | U108, U113, U114, E108 |
| P60 | Première attaque du boss et premier ultime de Sévère, cache de shaders vidé | aucune grille grise, aucun à-coup, aucun point visible au centre de l'écran | R05, R81, R82 |
| P61 | Musique : cinq premières vagues, une pause, une vague pleine, un boss ; relancer `import_audio.py` avant | la batterie porte la vague ; le calme ne sonne pas étouffé ; pas d'entrées et sorties répétées ; reprise de boucle inaudible | S08, S48 à S51 |
| P100 | Sol de la Fonderie, caméra basse, en marchant et en tournant autour d'une fissure ; relancer `build_fonderie.py` avant | les fissures se creusent et montrent leur paroi ; le grain ne « nage » pas sous les pieds ; ni scintillement au loin, ni perte d'images par seconde | — |

## Ensuite

Nouveaux relecteurs sans contexte sur ces captures, puis les mêmes cadrages dans Godot, côte à côte. La note peut alors dépasser 7/10.
