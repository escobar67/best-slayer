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
| P62 | Si la compilation est rouge : `USpringArmComponent::BlendLocations` (`BSHeroArmComponent`), puis `UInputDeviceSubsystem` (`WatchPadFamily`) | les deux compilent ; repli pour le second : vider `WatchPadFamily`, le choix de manette à la main reste |
| P63 | `resume.json` du matin : lignes « matieres », « decor », « sons », « etoffes » | aucun ROUGE ni ORANGE ; « etoffes » est le test `BestSlayer.HeroCloth.World`, rejoué après l'import |
| P64 | `materiaux-modeles.json` | `errors` et `warnings` vides, `masters > cout` rempli ; jamais « refait sans elle » |
| P65 | `stat gpu` avec 60 ennemis au contact, en Épique puis en Moyenne ; ligne Lights pour les quatre lampes des personnages | 16,6 ms au plus en Moyenne ; coût des lampes noté |
| P66 | Options, Image : « Belle image », 30 s de vague, « 60 images/s », 30 s, trois fois | une saccade au plus, ni plantage ni ombre perdue (repli : retirer `r.RayTracing.Enable` d'`ApplyRendering`) |
| P67 | « Mesurer à nouveau » trois fois, puis `play_report.json` | palier stable, sinon recaler `profils_machine.json` ; `chargements_en_jeu` à 0 |
| P68 | `livraison/rapport.txt` (jeu empaqueté, fait par `matin.ps1 -Retour`) | « livrable » ; Foyer, course de Brèche et sons présents dans le jeu empaqueté |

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
| P69 | Combo du Fantassin sur un ennemi, puis dans une nuée ; frappe au rebond au son seul | le coup final pèse nettement plus, sans saccade ; le bon moment se trouve sans aide | Q-06, Q-10 |
| P70 | Verrou (A, R3) : prendre, changer, tuer la cible ; dash et ultime sous verrou | regard sans à-coup, pince lisible sur sol clair, suivante prise après un temps | Q-07 |
| P71 | Contremaître : dos au mur, bras levés, puis autour d'un pilier | arme et héros visibles, la caméra glisse sans sauter, le tir part où il vise | Q-09 |
| P72 | Pas imposé vers la cible : mur, bord, pente, flaque | le héros s'arrête au bord, jamais dedans | Q-05 |
| P73 | Rester collé devant puis derrière chaque boss, deux fois chacun | corps, zone et son de la riposte partent ensemble ; toujours une issue ; Rigoles et Écho compris | Q-21, Q-22 |
| P74 | Vagues 9 à 18 et une Élite : plaques, Rappel du Tank, Permutant près d'un mur | plaques comptées sans chercher ; Rappel évitable ; jamais d'échange dans le décor | Q-16, Q-17, Q-19 |
| P75 | Arpenteur, Bourdon et Glaneur dans une foule de 30 | reconnus à 15 m ; 0,75 s pour sortir de l'entaille ; le silence face au Bourdon se sent | Q-18 |
| P76 | Forge : muter, brûler, dette, relance, souris et manette ; suspendre puis reprendre | rien de perdu à la reprise ; maintien annulé si la fenêtre perd la main | Q-29 à Q-31 |
| P77 | Hub après une partie qui ouvre un palier, puis une partie avec chaque épreuve | une brique et une phrase, une seule fois ; chaque règle se comprend en jouant | Q-34, Q-35 |
| P78 | Trois défaites de suite, puis arrivée d'un boss connu | carte promise dans la première offre ; survivants qui fuient ; vue rendue au premier geste | Q-26, Q-36 |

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
| P79 | De dos puis de profil : cape du Fantassin, pans de Sévère, voile de Demain-9 ; pieds des quatre héros et des boss | l'étoffe traîne et ne traverse pas la cuisse ; les pieds ne glissent pas ; bras de Brèche entre les remparts | Q-12, Q-14 |
| P80 | Tour complet de caméra au milieu de 30 ennemis, dans les quatre arènes | contour sans saut ni blanc brûlé ; Élites reconnues à leur dos ; coins sombres lisibles | Q-20, Q-53 |
| P81 | Annonce d'un Faucheur et des boss | la lumière suit l'arme et finit à la pointe ; si elle flotte à côté, corriger `strike_glow` | Q-13 |
| P82 | Boss à 1 m, en Épique, Moyenne puis Basse ; un coup reçu | grain net, rivets bombés, rien ne glisse ; éclat près du point touché ; le détail baisse avec la qualité | Q-11, Q-55 |
| P83 | HUD : lame en mouvement, texte à 150 %, 21:9, 4K à trois mètres | la lame ne couvre jamais le héros ; rien de coupé ; les annonces ne clignotent pas | Q-44, Q-46 |
| P84 | Menus, cartes et fins de partie dans chaque arène ; fond du premier accueil | ni image en retard ni éclair noir ; matières nettes ; le lieu de fin ressemble à l'arène quittée | Q-48, Q-49 |
| P85 | Premier lancement selon la langue de Windows, puis changement de langue en pleine partie | bonne langue ; HUD, pause et étal changent aussitôt | Q-52 |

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
| P86 | Dix minutes de vague avec beaucoup de Faucheurs, puis 30 ennemis et un boss | le Faucheur s'entend sans fatiguer ; le reste s'écarte sans pomper | Q-60, Q-61 |
| P87 | Pas et voix des quatre héros, yeux fermés | le son colle au pied ; quatre personnes distinctes, aucune ridicule | Q-59 |
| P88 | Trois minutes sur un boss, puis sa dernière phase | couches ensemble, bascule sur la mesure, sans blanc ; vie basse : le cœur passe devant | Q-62, Q-63 |
| P89 | Mode nuit et mono, activés en pleine partie | changement immédiat, aucun danger perdu | Q-64 |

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
| P90 | Deux PC : code court en local puis par Internet, hôte français et invité anglais | l'invité entre sans taper d'adresse ; code Internet masqué ; chacun lit sa langue | Q-41, Q-52 |
| P91 | Deux PC, une partie avec épreuves : boss, départ puis retour de l'invité, K.O. | mêmes zones, même barre de boss et même bilan ; relève et ripostes justes des deux côtés | Q-27, Q-35, Q-39 |
| P92 | Une partie jusqu'au boss final (deux boss abattus), puis la même à deux ; dash et coups près des marteaux, combat de boss entre les pylônes | la sortie du sol se voit et s'entend sans couper le jeu ; chaque coup se lit avant de tomber ; la foudre touche là où on la voit ; on a envie de pousser les ennemis dedans ; personne ne reste coincé ; même arène chez l'invité ; le boss final reste lisible avec deux pièges | Q-65 |
| P93 | Fantassin : ultime à l'arrêt, en courant, puis coupé par un dash ; Sévère : trois coups, ultime, choc lourd | il tourne sur lui-même (s'il lève juste la main, `gestes.json` n'est pas lu) ; robe et cape ne traversent pas ; aucun saut d'image | Q-80, Q-81 |
| P94 | Zones au sol dans les quatre lieux, puis 25 annonces à la fois, puis « effets réduits » changé en pleine partie | des dalles se lèvent, aucun disque ; la bande reste tant que le coup blesse ; dalles calmes tout de suite ; `stat gpu` tenable | Q-82, Q-83 |
| P95 | Tests `BestSlayer.ArenaShift.World` et `Bosses.World.ContremaitreFightLoop`, puis pousser dix ennemis dans chaque piège | tests verts ; on a envie de pousser ; son et éclat de prise nets sans couvrir la mêlée | Q-85 |
| P96 | Soixante ennemis avec boss, caméra en mouvement ; quitter pendant qu'un corps est effacé, puis `obj list class=World` | l'œil va à celui qui arme son coup ; aucun scintillement ; Contremaître à ses teintes ; un seul monde en mémoire | Q-86 à Q-88 |
| P97 | Tank, Tireur et Pétard à 4 m et 15 m, marche, attaque, mort ; Cour de jour et de nuit vers le sud | même niveau que l'Arpenteur ; Tank ni pâle ni noir ; lampe du registre allumée la nuit seulement | Q-90, Q-91 |
| P98 | Soixante ennemis et un boss, caméra en mouvement, dans les quatre lieux ; surtout coin sud-est de la Cour et centre du Radôme. Relancer `setup_materials.py` avant | le boss reste lisible à travers les corps ; aucun Tank vitreux ; la fenêtre ne clignote pas | Q-95 à Q-98 |
| P99 | Deux zones croisées, à 10 m, de nuit, avec soixante ennemis ; ultime du Fantassin | on sait laquelle tombe d'abord ; la grande lame ne brûle pas l'écran | Q-92 à Q-94 |
| P60 | Première attaque du boss et premier ultime de Sévère, cache de shaders vidé | aucune grille grise, aucun à-coup, aucun point visible au centre de l'écran | R05, R81, R82 |
| P61 | Musique : cinq premières vagues, une pause, une vague pleine, un boss ; relancer `import_audio.py` avant | la batterie porte la vague ; le calme ne sonne pas étouffé ; pas d'entrées et sorties répétées ; reprise de boucle inaudible | S08, S48 à S51 |
| P100 | Sol de la Fonderie, caméra basse, en marchant et en tournant autour d'une fissure ; relancer `build_fonderie.py` avant | les fissures se creusent et montrent leur paroi ; le grain ne « nage » pas sous les pieds ; ni scintillement au loin, ni perte d'images par seconde | — |
| P120 | Fantassin sans cape. Avant : `prepare-models.ps1`, `import_models.py`, `setup_play_materials.py`, `setup_materials.py`, compiler. Puis hub, course, trois coups, dash, ultime, mort | import sans erreur, aucun reste de cape ; poing fermé sur l'épée ; traînée au fil de la lame ; lames contre le dos ; fissures qui luisent sans brûler ; bottes au sol | Q-120 |
| P101 | Play dans l'éditeur, Échap pendant un combat, puis Maj+Échap | le menu de pause s'ouvre et le Play continue ; Maj+Échap l'arrête. Sinon : Préférences de l'éditeur, Raccourcis, « Stop » | S-35 |
| P102 | Play, Options : luminosité à 70 puis 140 %, qualité Basse puis Haute, finesse 50 %, netteté 100 %, textures Basses, flou ; puis arrêter le Play | chaque réglage se voit derrière le menu ; la luminosité ne change pas la couleur du menu lui-même ; après l'arrêt, l'éditeur a son image d'avant ; noter la durée du premier changement de qualité (shaders) | S-34 |
| P103 | Options, Écran : témoins de luminosité sur l'écran réel ; compteur d'images pendant une vague et un boss | à 100 %, Faucheur deviné, Pétard invisible ; le compteur ne couvre rien du HUD et suit `stat fps` | S-36 |
| P104 | Souris à 50 puis 200 %, vitesse verticale, deux axes inversés, zone morte des sticks à 5 puis 40 % ; Alt+Tab avec et sans son | chaque ligne se sent aussitôt, cible verrouillée comprise ; valeurs gardées au lancement suivant | — |
| P121 | Vulcain : finir une partie, revenir au hub, attendre sa phrase ; en 1080p, puis en écran large | le buste touche le bas de l'écran, ne couvre pas le héros ; la lueur respire, des éclats montent du cristal ; aucun carré gris | Q-121 |
| P130 | Une partie rapide et le début d'une complète, avec chaque héros si possible | 15 ennemis au départ restent lisibles ; pas de creux vers 20-25 s ; une pause de 3,5 à 4 s suffit ; FPS tenables à 40-60 ennemis | Q-130 |
| P131 | Étourdir chacun des quatre boss, souris puis manette, une fois dos à un mur, une fois à deux joueurs | le signe se voit sans être expliqué ; le bond, l'arrêt et le ralenti se suivent sans saut ; la caméra ne traverse rien ; 2 à 3 étourdissements par combat rapide | Q-131 |
| P132 | Les quatre ultimes, puis une mêlée de vingt ennemis avec des dangers au sol, dans la Cour et au Radôme | on distingue coup léger, lourd et fin de combo ; les dangers restent lisibles ; ivoire de Brèche distinct de l'or ; cadran de l'Astrarique distinct du Fantassin | Q-132, Q-133 |
| P133 | Chaque éveil et l'Arcaniste, pour soi et chez un allié | la forme se reconnaît en une seconde ; la lame de l'Aube tient dans la main du nouveau Fantassin ; cornes de Sévère à leur place pendant les coups | Q-134 |
| P134 | Cartes après le niveau 9, puis bilan de fin | la phrase se lit sans s'arrêter ; les chiffres du bilan paraissent justes | Q-135 |
| P135 | Boss au contact, puis étourdi et exécuté | son corps reste plein, ouvert seulement autour du héros ; héros entier, peu de ciel ; l'image ne saute pas quand il se relève | Q-136, Q-137 |
| P137 | Contremaître étourdi, puis exécuté | on voit tout de suite qu'il est à terre ; le marteau ne cache ni le héros ni le coup ; le morceau de vie perdu se remarque | Q-138 |
| P138 | Combat du Contremaître : chaîne lancée, pilon, puis exécution | il ne disparaît jamais pendant ses attaques à la chaîne ; le héros se voit dans la poussière du pilon et pendant tout son bond, pieds compris | Q-139 |
| P139 | Exécution du Contremaître et pilon de près | le héros reste en couleurs, sans points ni gris sur lui ; sa lame se distingue de lui ; le crochet touche le sol quand le boss tombe | Q-140 |
| P140 | Contremaître étourdi jusqu'au bout, puis tué | il se relève avant de frapper ; mort, il tombe lourd, dans la poussière ; on lit son corps, pas une masse noire ; aucune lumière rouge sur le héros | Q-141 |
| P136 | Ciel de la Fonderie, caméra levée | aucune cassure droite dans les nuages ; la lune garde sa place | |

## Ensuite

Nouveaux relecteurs sans contexte sur ces captures, puis les mêmes cadrages dans Godot, côte à côte. La note peut alors dépasser 7/10.
