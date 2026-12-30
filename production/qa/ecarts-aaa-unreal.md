# Écarts AAA de la version Unreal

Liste tenue par le fil « Contrôler la qualité AAA de la version Unreal ». Seuil : rien n'est fini sous 8/10.
Tour 1, 2026-12-22, sur `claude/project-thread-4xk2a2-cloud` à `c84fbae5`. Huit relecteurs neufs, sans contexte du projet, un par domaine ;
les rapports complets (preuves fichier:ligne, référence Godot, critère de réussite) sont dans `unreal-aaa-2026-12-22/`.

**Limites.** Rien n'a été compilé ni lancé pour ce tour. Les seules images en jeu datent de `657336bf` (matin du 22/12) et ne montrent que le
Fantassin et le Contremaître dans la Fonderie, plus une image de Sévère en silhouette de secours. Aucun son n'a été entendu.
Un bloc jamais vu dans le moteur ne peut pas dépasser 7/10 : **aucun bloc ne peut être déclaré fini avant le retour du PC.**

## Notes

**Tour 2, 2026-12-23** (`unreal-aaa-2026-12-23/`), relectures neuves sur la branche de chaque fil, avant fusion :

| Lot | Note | Résultat |
|---|---|---|
| Sévère, `656150b4` (PR 495) | **6** | H02 et H04 tenus, H03 rouvert |
| Matières des personnages, `76c2380d` (PR 499) | **5** | R17, R18, R19, R21 rouverts |
| Sons de combat, `c41ffce8` (PR 496) | **5** | S03, S04 tenus ; S01, S02, S05 rouverts |
| Musique et ambiances, `c41ffce8` | **6** | S06, S09, S10 tenus |
| Interface sonore et mixage, `c41ffce8` | **6** | S12 tenu ; S13, S15, S17 rouverts |

**Tour 3, 2026-12-23** (`unreal-aaa-2026-12-23-tour3/`) :

| Lot | Note | Résultat |
|---|---|---|
| Sévère, `f13e75e4` | **7** | 6 reprises sur 6 tenues ; maximum sans Unreal |
| Fantassin, combat, `f1ef76a1` | **7** | C01, C02, C04 tenus ; maximum sans Unreal |
| Animation, `f1ef76a1` | **6** | C16, C20 tenus ; C19 rouvert |
| Demain-9, `2315a0c2` | **6,5** | H08, H10, H11, H13 tenus |
| Brèche, `86bcd8ee` (PR 502) | **6,5** | H15, H17 tenus |
| Matières des personnages, `d8d5c918` (PR 501) | **6,5** | 5,5 tant que presentation.json n'est pas repris ; R18, R22 encore ouverts |
| Partie complète, `ca919721` (PR 500) | **6,5** | E15, E17, E18 tenus |
| Choix du héros, `ca919721` | **7** | U13 tenu ; maximum sans Unreal |
| Transitions, `ca919721` | **6,5** | U10 tenu |

**Tour 4, 2026-12-23** (`unreal-aaa-2026-12-23-tour4/`) :

| Lot | Note | Résultat |
|---|---|---|
| Sévère et charges des quatre héros, `02487bd7` (PR 504) | **7** | H23 à H27 tenus ; maximum sans Unreal |
| Demain-9, `300ccf4a` | **7** | H28 à H32 tenus ; maximum sans Unreal |
| Brèche, `64ae101c` (PR 505) | **7** | H33, H34, H36 tenus, relus par ce fil ; maximum sans Unreal |
| Matières, `0e09c2ef` et `061ccdac` | **7** | 9 reprises tenues, relues par ce fil ; maximum sans Unreal |

**Tour 5, 2026-12-23** (`unreal-aaa-2026-12-23-tour5/`) :

| Lot | Note | Résultat |
|---|---|---|
| Radôme, `8829cbf3` (PR 508) | **6,5** | R14, R15, R16 tenus, relus par ce fil ; R34 repris en `102db378` (PR 513) |
| Demain-9, `39f5b1b3` | **7** | H41 à H45 tenus, relus par ce fil ; maximum sans Unreal |
| Caméra et commandes, `bfc5dc1a` (PR 506) | **6** | 8 corrections prêtes à brancher ; C14, H39 rouverts, liste de branchement dangereuse (C26) |
| Caméra et commandes, reprise `a3a6774f` | **6,5** | C14, C26, C29 tenus, relus par ce fil ; rien n'est encore branché en jeu |
| Sévère, `dede0d77` (PR 511) | **7** | H37, H38, H40 tenus, relus par ce fil ; maximum sans Unreal |
| HUD de combat et de partie, `27d5b90f` (PR 507) | **6,5** | E01, E10, E12, H05, H09, H14 tenus |
| Écran des cartes, `27d5b90f` | **7** | U05, U06, U07, U19 tenus ; maximum sans Unreal |
| Pause et fiche, `27d5b90f` | **6** | U09, U20 tenus ; U21 rouvert |
| Interface, reprise `be1c2425` (PR 515) | **7** | HUD, pause et fiche : U21, U22, U24 à U27 tenus, relus par ce fil ; U23 ouvert ; maximum sans Unreal |
| Ennemis, règles et vagues, `c14a2fef` (PR 509) | **7** | E03, E04, E06, E13, E14, E20 tenus ; E05 partiel ; maximum sans Unreal |
| Ennemis, annonces et effets, `c14a2fef` | **6** | E24, E25, E26 nouveaux |
| Ennemis, modèles, `c14a2fef` | **7** | Soigneur et Volant ; maximum sans Unreal |
| Ennemis, sons, `c14a2fef` | **5** | sons empruntés, E27 |

**Tour 6, 2026-12-23** (`unreal-aaa-2026-12-23-tour6/`), sur la branche d'intégration à `0ea4a6a3` :

| Lot | Note | Résultat |
|---|---|---|
| Caméra et commandes, branchées en jeu | **7** | 26 points tenus, C21 et H16 partiels ; 583/583 tests ; maximum sans Unreal |
| Fantassin, combat et effets | **7** | C22 à C25 tenus ; C37, C42 nouveaux ; maximum sans Unreal |
| Sons de combat, `33417912` (PR 512) | **6** | S01, S05 tenus ; S02 partiel ; S23, S24 nouveaux |
| Musique et ambiances, `33417912` | **6** | S18, S20 tenus ; S19 partiel ; S08 ouvert |
| Interface sonore et mixage, `33417912` | **7** | S13, S15, S17, S21 tenus ; maximum sans Unreal |
| Réglages et commandes, `0daced1b` + patch (PR 516) | **6** | U08, U16, C12 tenus ; U12, C13 partiels ; ne pas appliquer le patch avant C43 et U28 |
| Sauvegarde, `0daced1b` + patch | **6,5** | aucune perte sur 12 000 pannes simulées ; E33 (reprise de partie) à brancher |

**Tour 7, 2026-12-23** (`unreal-aaa-2026-12-23-tour7/`) :

| Lot | Note | Résultat |
|---|---|---|
| Reprises de l'intégration, `240329bd` | **6** | C35 à C37, C39 à C41 tenus ; C46 (caméra figée) corrigé depuis en `32a9c4a0`, relu par ce fil |
| Arrivées de boss, `240329bd` | **6,5** | B18, B22 tenus ; B28 corrigé depuis |
| Morts et dépouilles de boss, `240329bd` | **5,5** | B19 tenu ; B25 et V25 corrigés depuis ; restent B26 et B27 |
| Tutoriel, `240329bd` | **5,5** | T01 et T02 graves |
| Entraînement, `240329bd` | **6,5** | T03, T04, T08 |
| Ennemis, règles, `402fba7a` (PR 517) | **7** | E05, E24, E28 tenus ; maximum sans Unreal |
| Ennemis, annonces et effets, `402fba7a` | **6,5** | E25, E26 tenus ; E30 et E37 à reprendre |
| Écran des touches, `ccb31dba` (PR 519) | **7** | C13 tenu, relu par ce fil ; C45 mineur ; maximum sans Unreal |
| Effets de combat et des héros, `32a9c4a0` (PR 493) | **5** | V02, V05, V06 tenus ; V26 grave ; C05, C07 ouverts |
| Zones de danger, `32a9c4a0` | **6** | B04, V11, V12, V13 tenus ; V30 à reprendre |
| Effets des boss, `32a9c4a0` | **6** | B07, B10 à B17 tenus ; V33 à reprendre |
| Effets d'ambiance et d'objets, `32a9c4a0` | **6** | V20, V21, V23, V24 tenus ; E19 ouvert ; V35 à reprendre |

**Tour 16, 2026-12-24** (`unreal-aaa-2026-12-24-tour16/`), comparaison finale avec Godot, code contre code :

| Bloc | Fidélité | Résultat |
|---|---|---|
| Ennemis, Élites, mutateurs, `6183ff77` | **partielle** | cerveaux, durées, vagues, affixes et mutateurs conformes ; E73 à E85, dont quatre P1 (contact, cible, couvert, explosion du Pétard) |
| Sévère, Demain-9, Brèche, `6183ff77` | **fidèle** | aucune règle de kit fausse ; H62, C50 |
| Fantassin, combat, caméra, commandes, `6183ff77` | **fidèle, sauf C51 et C52** | U78 (daltonisme sans effet dans l'arène) d'abord ; C50 à C55, V81 à V83 |
| Boss et mise en scène, `6183ff77` | **fidèle en solo** | B29 (cible en coop) d'abord ; B30 à B36 ; B31 et B32 tranchés : comme Godot |
| Vagues, événements, déroulé, `6183ff77` | **fidèle** | E86, V84, E87, E88 |
| Objets, cartes, or, forge, `6183ff77` | **fidèle** | 90 objets branchés ; H63, V85, U79 |
| Arènes, hub, tutoriel, entraînement, `6183ff77` | **fidèle** | T11, R66, S42, puis R67, R68, T12, T13 |
| Interface, sauvegarde, réglages, `6183ff77` | **fidèle dans l’ensemble** | U80 (faux objectifs) d’abord ; U86, U87, U88, U89, U96 ; onze autres petits manques |
| Son, musique, présence des effets, `6183ff77` | **son fidèle ; effets presque complets** | R69, R70, R71 (morts, recul et variantes des ennemis) d’abord ; S43, S44, E89, V86 à V88, U97 |
| Coop, `5a40b65c` (PR 546) : invité, sensations ; effets des alliés ; repères ; règles | **7 ; 6,5 ; 7 ; 7** | U75, U76, E71, E72 tenus, fusion conseillée ; E69 partiel : E90 avant tout, puis V89 |
| Effets, `1a80db8c` (PR 547) | **7** | U78, B30, V81 à V84 tenus, fusion conseillée |
| Tutoriel et Entraînement, `9539df88` (PR 548) | **7** | T11, S42, T12, T13 tenus, fusion conseillée |
| Coop et réseau contre Godot, `5a40b65c` | **6,5** | presque tout fidèle ; E93 (profil de l’invité jamais crédité) et E91 (cartes épiques gratuites) avant tout, puis E92, R72, E94 |
| Records et commandes, `a554e357` (PR 549) | **7** | U80 à U83 tenus, fusion conseillée ; U98 mineur |
| Cour des Astres, `6446d110` (PR 545) : nuit ; jour ; observatoire | **7 ; 6,5 ; 6,5** | E70, R62, R63, R64 tenus, fusion conseillée avec la règle E95 ; R61 partiel : R73 |
| Ennemis et combat, `bbbc8a78` : ennemis ; caméra et collisions ; boss | **7 ; 5,5 ; 6,5** | E73 à E85, H62, C50 à C55 tenus sauf E73 et E75 partiels : C56 avant tout (la caméra bute sur les ennemis), puis B37, B38 |
| Boss, déroulé, objets, sons, `bbbc8a78` ; mort des boss (image) ; parité de l’invité | **7 ; 6 ; 6** | 13 écarts tenus ; B31, E89, U79 partiels, seulement chez l’invité : E97, E98, U99 |
| Interface, `fc763026` (PR 550) : accueil et pause ; étal et fiche ; HUD de vague | **7 ; 6,5 ; 6** | U84, U86, U89, U90, U91, U95, U96 tenus, fusion conseillée ; reste l’invité en ligne et U102 |
| Fonderie, mur sud et ciel, `50c31746` (PR 561) | **7** | R44 tenu, fusion conseillée ; coût du ciel à mesurer avec R45 |
| Hub et forge, `d5127905` (PR 565) | hub à 2 m **7** ; compte rendu du matin **7** | E104, E105, R77 à R79, U109, U110 tenus, fusion conseillée |
| Interface, `42e8011c` (PR 554) | **7** | U94, U97, U100, U102 à U104 tenus, fusion conseillée |
| Tête d’intégration, `8239523d` | **7** | C56, B37, B38, V91 tenus ; R75 partiel |
| Fonderie, `720433a8` (PR 553) | **7** | R66, R67, R47 tenus, fusion conseillée ; R44 partiel |
| Corps des ennemis, `45e1d7cd` (PR 552) | **7** | R69, R70, R71 tenus, fusion conseillée ; R75 : chez l’invité, tous pris pour des Élites |
| Sons manquants, `a4ce9772` | **7** | S14, S16, U11 tenus ; S11 partiel (S45 : la boucle de la Faille peut rester) |
| Effets, `6dd1d793` (PR 551) | **7**, zones 6,5 | V85 à V88 tenus, fusion conseillée ; V63, V69, V79, V30 partiels ; V92 à V96 |
| Débordement : forge, sol et contour, `578bbe3d` (PR 555) | **7** | U77, V80, R53, R51 tenus, fusion conseillée (kit de la Fonderie à reconstruire) ; U105 à U107 |
| Débordement hors ligne comparé à Godot, `578bbe3d` | **6** | portage fidèle dans l’ensemble ; E100 et E101 à corriger d’abord, puis H64, V97, R76, E102, S46 |
| Coop, corrections, `c88091d4` (PR 546) | **7** (fin de vague, étal et cartes de l’invité : **6**) | E90 à E94, E97, E99, V89, V90, R72, E69 tenus, fusion conseillée ; restent E96, E98, U99, U101, R75 ; E103 ouvert |
| Effets, corrections, `6c73acad` (PR 556) | **7** | V92 à V95 et V69 tenus, fusion conseillée ; V96 : appel chez l’invité à poser par le réseau ; V98, V99 tenus ensuite (`7be0d125`, PR 558) |
| Écran de l’invité en ligne, `423e821a` (PR 559) | **7** (offres de cartes : **6**) | U85, U87, U88, U92, U93, U99, U101, E96, E98, E103, R75, V96 tenus, fusion conseillée ; U108 ouvert |
| Hub et forge, `5c706152` (PR 560) | caisse, écran, icônes, vue de jeu **7** ; hub à 2 m et lumières **6** ; compte rendu du matin **5** | E49, E50, U45, U48 à U50, U52, U53 tenus, fusion conseillée ; E104, R77, R78 à corriger d’abord |
| Débordement, corrections, `6b9407b3` (PR 562) | **7** ; touches et arrivées d’envois **6,5** | les dix écarts tenus (E100 à E102, H64, V97, R76, S46, U105 à U107), fusion conseillée ; U111, H65, U112, E106 tenus ensuite (`bc61bd0b`, PR 564) |
| Débordement en ligne, `d8315ef2` (PR 563) | règles, écran de l’invité, robustesse **7** | fidèle à Godot, fusion conseillée ; U108, U113, U114, S47 tenus ; E107 partiel, E108 décidé |
| Tête finale, `3a4e0538` | **7** (musique 6,5) | S48, S49, S51, R81, R82 tenus ; S50 à écouter ; R80, T05, U23 restent ouverts |
| Tête assemblée, `45dfd5d3` | **6 à 7** | U98 tenu, R05 à prouver sur PC, S08 fait mais mal réglé : S48 à S51 ; R81, R82 mineurs |
| Armes portées, `afb8ca84` (PR 566) | **7** Sévère, **5** Brèche | Tête af7588ba, Sévère seul : fusion conseillée. Rempart retiré, à reprendre : R83, R84, R85 |
| Rempart de Brèche, `aa745cad` (PR 568) | **6,5** | R83, R84, R85 tenus ; allégé à 5 Mo sans perte visible et fusionné (7c465d78, R86 tenu) ; R87, R88 mineurs |
| Fonderie, `287945f9` (PR 544) | **7** | R48, R49, R50, R52, R53 tenus, fusion conseillée |

**Tour 15, 2026-12-24** (`unreal-aaa-2026-12-24-tour15/`) :

| Lot | Note | Résultat |
|---|---|---|
| Effets, `eea1b265` (PR 540) : foule ; héros ; zones ; boss ; objets | **7 ; 7 ; 7 ; 6,5 ; 7** | V74 à V78 tenus, fusion conseillée ; V63, V69 partiels |
| Cour des Astres Morts, `a8c27233` (PR 522) : jeu ; décor ; lumière ; lisibilité | **7 ; 7 ; 7 ; 7** | première relecture, fusion conseillée ; maximum sans Unreal |
| Coop, `4231c867` (PR 541) : invité, sensations ; ce qu'il voit et entend ; HUD et alliés ; règles | **7 ; 6 ; 6,5 ; 7** | E62 à E68, S38 à S41, U66 à U74, V72, V73 tenus, fusion conseillée ; E69, U75 avant d'inviter de vrais joueurs |
| Fonderie, `a8bcbaf6` (PR 539) : décor ; lumière ; lisibilité ; technique | **7 ; 6,5 ; 6,5 ; 6,5** | R39 à R43, R11, R20 tenus, fusion conseillée ; R53, R50, R49 à reprendre |
| Débordement, `d641e8c0` (PR 543) : règles ; héros ; HUD ; salon et fin ; bots | **7 ; 7 ; 7 ; 7 ; 6** | U62, U64, E60, H61, U65, V60 tenus, fusion conseillée |
| Cour de jour ; observatoire ; solidité technique | **6 ; 6 ; 6** | E70, R61, R62, R65 à reprendre |

**Tour 14, 2026-12-24** (`unreal-aaa-2026-12-24-tour14/`) :

| Lot | Note | Résultat |
|---|---|---|
| Coop, règles ; solidité ; reconnexion ; solo intact, `fdb9202b` (PR 520) | **7 ; 7 ; 7 ; 7** | U42, E42, E48 tenus, fusion conseillée ; E66 à reprendre |
| Coop, sensations de l'invité ; ce qu'il voit et entend | **6,5 ; 5,5** | E62, S38, S39 à reprendre |
| Effets, `cb6d3a06` (PR 537) : foule ; héros ; zones ; boss ; objets | **6,5 ; 6,5 ; 6,5 ; 6,5 ; 7** | V22, V68, V70, V71 tenus, fusion conseillée ; V69, V30 à finir |
| Coop, HUD et alliés ; accueil et salon | **5,5 ; 7** | U66 à reprendre ; salon plafonné à 7 sans Unreal |

**Tour 13, 2026-12-24** (`unreal-aaa-2026-12-24-tour13/`) :

| Lot | Note | Résultat |
|---|---|---|
| Accueil, entrée du Débordement, `3478fe53` (PR 535) | **7** | U63 tenu, fusion conseillée |
| Effets, `08724320` (PR 536) : foule ; héros ; zones ; boss ; objets | **6 ; 6,5 ; 6,5 ; 6,5 ; 6,5** | V19, V64 à V67 tenus, fusion conseillée ; V68, V69 à reprendre |

**Tour 12, 2026-12-23** (`unreal-aaa-2026-12-23-tour12/`) :

| Lot | Note | Résultat |
|---|---|---|
| Effets, `8379d02c` (PR 531) : héros ; zones ; boss ; objets ; foule | **6,5 ; 6,5 ; 6,5 ; 6 ; 5,5** | V61, V62 tenus, fusion conseillée |
| Fonderie, `c352c588` (PR 529) | inchangée | R36, R37 tenus, fusion conseillée |
| PvP, héros ; HUD, `9dc90acc` (PR 497) | **6,5 ; 7** | H60, U60, U61 tenus, fusion conseillée |
| Coffre, Marchand, `abed6dbd` | **6,5 / 6,5** | E45 à E47, E61 tenus ; dernier commit à fusionner |

**Tour 11, 2026-12-23** (`unreal-aaa-2026-12-23-tour11/`) :

| Lot | Note | Résultat |
|---|---|---|
| Autel, coffre, Marchand, `26bf5ec5` (PR 530) | **7 / 6,5 / 6** | E19 tenu ; E45, E46 à reprendre |
| Hub, `0e6366ef` (PR 492) | **6** | U15, U16, U17 tenus, U18 à confirmer ; U45 à U47, U53 à reprendre |
| Forge en partie, `0e6366ef` | **7** | E16, E38 tenus, règles égales à Godot ; maximum sans Unreal |
| Enchantement, `0e6366ef` | **6,5** | U50 à reprendre |
| Fonderie, décor et composition, `41dc7535` (PR 529) | **7** | R01, R07 à R10, R12 tenus ; R43, R44 à reprendre |
| Fonderie, lumière et ciel | **6** | R35 tenu ; R36, R42 à reprendre |
| Fonderie, lisibilité du combat | **6** | R41 à reprendre |
| Fonderie, solidité technique | **6** | R37 à R39 à reprendre |
| PvP, règles et équilibre, `0b261f3e` (PR 497) | **7** | E60 à reprendre |
| PvP, héros et effets | **6** | H60 avant fusion, U62 |
| PvP, HUD | **6** | U60, U61 à reprendre |
| PvP, salon et fin | **6** | U64 à reprendre |
| PvP, bots | **6** | à juger en jeu |
| Coop, porte et salon, `f06c3b22` (PR 532) | **7** | U34 à U39, U41, U43, U44 tenus |
| Coop, reconnexion et sorties | **6,5** | U42, E42 avec la PR 520 |
| Coop, signaux ; case de touche | **7 ; 7** | U35, C48, C49 tenus |

**Tour 10, 2026-12-23** (`unreal-aaa-2026-12-23-tour10/`), écrans de coop en ligne, `8ae5c776` (PR 528), cachés tant que le réseau n'est pas branché :

| Lot | Note | Résultat |
|---|---|---|
| Porte et connexion | **6** | U34 à reprendre |
| Salon | **6,5** | E44, U38, U39 à reprendre |
| Reconnexion | **6** | E43, U42 à reprendre |
| Signaux dans le HUD | **5,5** | U35 à reprendre |
| Case de touche à vider | **6,5** | C49 à reprendre |

**Tour 9, 2026-12-23** (`unreal-aaa-2026-12-23-tour9/`) :

| Lot | Note | Résultat |
|---|---|---|
| Reprise d'une partie, `7b118dec` (PR 525) | **7** | E33 tenu, ni doublon ni triche trouvés ; E40, E41, U32, U33 tenus à `48262e1e` (PR 527) ; maximum sans Unreal |
| Sauvegarde, `7b118dec` | **7** | E32, E34, E35 tenus ; maximum sans Unreal |
| Réglages et commandes, `7b118dec` | **7** | C43 à C45, U12, U28 à U31 tenus ; C47 tenu à `48262e1e` ; maximum sans Unreal |
| Effets de combat et des héros, `7e50dad6` (PR 526) | **6** | V29, V37, V38 tenus ; V04, C07 partiels |
| Zones de danger, `7e50dad6` | **6** | V36 tenu ; V30 partiel |
| Effets des boss, `366f2ed3` | **6,5** | V33, V39, V40 tenus (onde complète, plus grand trou 62 cm) ; V45 à reprendre |
| Effets d'objets, `7e50dad6` | **5,5** | V35 tenu ; V19, V22 partiels |
| Faille de partie, `366f2ed3` | **7** | vraie déchirure violette, V41 tenu ; maximum sans Unreal |

**Tour 8, 2026-12-23** (`unreal-aaa-2026-12-23-tour8/`) :

| Lot | Note | Résultat |
|---|---|---|
| Ennemis, annonces et effets, `1d25f7cd` | **7** | E29, E30, E36, E37 tenus, relus par ce fil ; maximum sans Unreal |
| Fantassin, Tempête, `1d25f7cd` | **7** | C42 tenu ; maximum sans Unreal |
| Sons des boss, `2678c834` (PR 518) | **7** | S19, S22 à S25, S30 à S32 tenus ; maximum sans écoute |
| Sons des ennemis, `8709ff2f` | **7** | S28, S34, S36, S37, E27 tenus ; maximum sans écoute |
| Interface sonore, `2678c834` | **7** | S26, S27, S29, S35 tenus ; maximum sans écoute |
| Effets de combat et des héros, `5a08bca6` (PR 523) | **6** | V26, V27, C05, H06 tenus ; V37 à reprendre |
| Zones de danger, `5a08bca6` | **6** | V31, V32 tenus ; V30 partiel ; V36 à reprendre |
| Effets des boss, `5a08bca6` | **6,5** | V14, V34 tenus ; V33 partiel |
| Effets d'ambiance et d'objets, `5a08bca6` | **6** | V35, V19, V22 partiels ; E19 ouvert |
| Tutoriel, `0b2bb173` (PR 521) | **6,5** | T01 à T04, T07, T09, T10 tenus ; T06 tenu depuis en `32cdb996` ; reste T05 (images) |
| Entraînement, `0b2bb173` | **7** | T03, T04, T08, B26 tenus ; maximum sans Unreal |
| Morts et dépouilles de boss, `d97cfdcc` | **7** | B21, B26, B27 tenus ; maximum sans Unreal |

Tour 1 :

| Bloc | Note | Base |
|---|---|---|
| Image d'ensemble et lumière en jeu | **5** | vu en jeu |
| Décor et surfaces de la Fonderie | **4,5** | vu en jeu |
| Arène du Radôme | **5,5** | aperçu hors moteur |
| Modèles et matières des personnages en scène | **6** | vu en jeu |
| Combat du Fantassin | **5,5** | images fixes vues en jeu ; sensations lues dans le code |
| Caméra et contrôles | **6** | cadrage vu en images fixes ; mouvement et manette lus dans le code |
| Animation | **5** | poses vues en images fixes ; transitions lues dans le code |
| Sévère | **5,5** | vu en jeu une seule fois, en silhouette de secours ; le reste lu dans le code |
| Demain-9 | **5,5** | lu dans le code |
| Brèche | **6** | lu dans le code |
| Contremaître | **5,5** | vu en jeu |
| Mère-Crachat | **3** | lu dans le code |
| Grand Recycleur | **4,5** | lu dans le code |
| Astrarique | **6,5** | lu dans le code |
| Arrivées, chute des boss et fin de partie | **6,5** | lu dans le code |
| Ennemis de base | **5,5** | vu en jeu, partie courte |
| Élites et affixes | **5,5** | lu dans le code |
| Vagues et apparitions | **5,5** | lu dans le code ; rythme vu en partie courte seulement |
| Partie complète, cartes, progression, butin, objets | **5,5** | lu dans le code |
| Impacts et attaques des héros | **5,5** | Fantassin vu en jeu ; Sévère, Brèche, Demain-9 : aperçu hors moteur |
| Ennemis, boss et zones de danger | **4,5** | Contremaître et orbes vus en jeu ; le reste aperçu hors moteur ou lu dans le code |
| Effets d'objets | **6** | aperçu hors moteur, jamais vus dans le moteur : plafond 7 |
| Sons de combat (héros, ennemis, boss, objets) | **5** | lu dans le code |
| Musique adaptative et ambiances | **5** | lu dans le code |
| Interface et mixage (priorités, voix, atténuation, ducking) | **6** | lu dans le code |
| HUD de combat et de partie | **6** | HUD de combat vu en jeu ; HUD de partie lu dans le code |
| Écran des cartes et offres | **6** | aperçu hors moteur et code |
| Accueil, choix du héros, pause, options, fin de partie | **6,5** | aperçu hors moteur et code |
| Hub | **5** | aperçu hors moteur et code |

## Suivi

États : `ouvert` → `corrigé (commit)`, posé par le fil propriétaire → `revérifié` ou `rouvert`, posé par ce fil après une relecture neuve.
« À revoir en jeu » = déjà traité dans le code, image nouvelle nécessaire. Les doublons entre relecteurs sont regroupés sur un seul numéro.
Colonne « Vérifié » : `oui` = chemin du code relu une seconde fois par ce fil ; vide = constat du seul relecteur.

### P0 : bloque une partie

| N° | Défaut | Fil propriétaire | Certitude | Vérifié | État |
|---|---|---|---|---|---|
| [E13](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Un ennemi passé sous le sol peut bloquer la dernière vague | Élites et vagues | probable | oui | revérifié dans le code, à voir en jeu (c14a2fef) |

### P1 : nettement sous AAA

| N° | Défaut | Fil propriétaire | Certitude | Vérifié | État |
|---|---|---|---|---|---|
| [B03](unreal-aaa-2026-12-22/4-boss.md) (= V09) | Les zones au sol restent des cercles plats | Effets | certain | oui | partiel : couronne encore très remplie juste avant le coup (V30) (8750e1af) |
| [R02](unreal-aaa-2026-12-22/1-rendu.md) | Air immobile | Fonderie | certain |  | partiel : cendres et vapeur presque invisibles (aa729757) |
| [R03](unreal-aaa-2026-12-22/1-rendu.md) | Aucun étalonnage en Fonderie | Fonderie | certain |  | partiel : étalonnage branché, valeurs neutres (aa729757) |
| [V03](unreal-aaa-2026-12-22/6-effets.md) | La lumière turquoise du coup noie le sol et les corps | Effets | certain |  | partiel : portée réduite, force inchangée (32a9c4a0) |
| [C17](unreal-aaa-2026-12-22/2-combat.md) | Cape rigide | Héros (caméra, entrées) | certain |  | partiel, cape rigide (bfc5dc1a) |
| [R04](unreal-aaa-2026-12-22/1-rendu.md) | Pas de lumière rebondie par le décor | Fonderie | probable |  | partiel : réglé, à juger sur PC (aa729757) |
| [R05](unreal-aaa-2026-12-22/1-rendu.md) | Matériau par défaut à la première attaque du boss | Fonderie | certain |  | partiel : matières préparées au lancement, effet à prouver sur le PC (P60) (45dfd5d3) |
| [R18](unreal-aaa-2026-12-22/1-rendu.md) | Lueurs de rôle absentes | Modèles | certain |  | modèle prêt, attend E20 (d8d5c918) |
| [S08](unreal-aaa-2026-12-22/7-sons.md) | La musique ne monte jamais en intensité | Son | certain |  | partiel : trois couches en place, montée continue réglée (3a4e0538), jamais écoutées (45dfd5d3) |
| [B09](unreal-aaa-2026-12-22/4-boss.md) (= V18) | Boss recouvert d'un aplat orange pendant ses préparations | Intégration | certain |  | à revoir en jeu |
| [B20](unreal-aaa-2026-12-22/4-boss.md) | Fin de victoire mal cadrée | Intégration | certain |  | à revoir en jeu |
| [C10](unreal-aaa-2026-12-22/2-combat.md) (= B08) | Tête du boss hors cadre ou cachée par sa barre de vie au corps à corps | Intégration | certain |  | à revoir en jeu |
| [H01](unreal-aaa-2026-12-22/3-heros.md) | Modèle absent sur la seule capture | Sévère | certain |  | à revoir en jeu |
| [B10](unreal-aaa-2026-12-22/4-boss.md) | Couloir du laser trois fois trop étroit | Effets | certain | oui | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [B15](unreal-aaa-2026-12-22/4-boss.md) | Broyeurs du bord invisibles | Effets | certain | oui | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [C02](unreal-aaa-2026-12-22/2-combat.md) | Ultime « Tempête dévorante » absent | Intégration | certain | oui | revérifié dans le code, à voir en jeu (f1ef76a1) |
| [C01](unreal-aaa-2026-12-22/2-combat.md) | Estoc chargé absent | Intégration | certain | oui | revérifié dans le code, à voir en jeu (f1ef76a1) |
| [C03](unreal-aaa-2026-12-22/2-combat.md) | Le héros vise à gauche du viseur | Héros (caméra, entrées) | certain | oui | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C16](unreal-aaa-2026-12-22/2-combat.md) | Animateurs portés coupés dans le jeu normal | Intégration | certain | oui | revérifié dans le code, à voir en jeu (f1ef76a1) |
| [E15](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Mutateurs tirés mais jamais annoncés, et appliqués à moitié | Déroulé de partie | certain | oui | revérifié dans le code, à voir en jeu (ca919721) |
| [E17](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Transformations et Éveils jamais déclenchés | Déroulé de partie | certain | oui | revérifié dans le code, à voir en jeu (ca919721) |
| [E14](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Trois types d'ennemis sur sept n'apparaissent jamais | Élites et vagues | certain | oui | revérifié dans le code, à voir en jeu (c14a2fef) |
| [V11](unreal-aaa-2026-12-22/6-effets.md) | L'annonce ne dit ni « maintenant » ni « c'est fini » | Effets | certain | oui | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [E01](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Aucune barre de vie au-dessus des ennemis | Interface | certain | oui | revérifié dans le code, à voir en jeu (27d5b90f) |
| [E02](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Aucun éclat ni écrasement sur l'ennemi touché | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [E03](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Le Tank frappe sans zone au sol | Élites et vagues | certain | oui | revérifié dans le code, à voir en jeu (c14a2fef) |
| [U01](unreal-aaa-2026-12-22/8-interface.md) | Chiffre de vie ivoire sur barre ivoire | Interface | certain | oui | revérifié dans le code, à voir en jeu (27d5b90f) |
| [U15](unreal-aaa-2026-12-22/8-interface.md) | La manette change de sens entre le hub et la partie | Hub et forge | certain | oui | revérifié dans le code, à voir en jeu (0e6366ef) |
| [U08](unreal-aaa-2026-12-22/8-interface.md) | Page Commandes fausse en partie complète | Sauvegarde et réglages | certain | oui | revérifié dans le code, à voir en jeu (240329bd) |
| [B01](unreal-aaa-2026-12-22/4-boss.md) (= S01) | Les sons propres à chaque attaque ne sont jamais joués (Contremaître, Crapaud, Recycleur) | Son | certain | oui | revérifié dans le code, à voir en jeu (33417912) |
| [B02](unreal-aaa-2026-12-22/4-boss.md) (= S02) | Les coups au sol sont muets (Contremaître, Crapaud, Recycleur) | Son | certain | oui | revérifié dans le code, à voir en jeu (2678c834) |
| [R17](unreal-aaa-2026-12-22/1-rendu.md) | Ennemis gris plâtre | Modèles | certain |  | revérifié dans le code, à voir en jeu (061ccdac + 0e09c2ef) |
| [R01](unreal-aaa-2026-12-22/1-rendu.md) | Ciel bleu saturé et vide | Fonderie | certain |  | revérifié dans le code, à voir en jeu (aa729757) |
| [R08](unreal-aaa-2026-12-22/1-rendu.md) | Vasques sans flamme | Fonderie | certain |  | revérifié dans le code, à voir en jeu (aa729757) |
| [R07](unreal-aaa-2026-12-22/1-rendu.md) | Modèles existants non utilisés | Fonderie | certain |  | revérifié dans le code, à voir en jeu (aa729757) |
| [B11](unreal-aaa-2026-12-22/4-boss.md) (= V10) | Aucun effet propre à ses attaques | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [B13](unreal-aaa-2026-12-22/4-boss.md) | L'aspiration (16 m) est invisible | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [B12](unreal-aaa-2026-12-22/4-boss.md) | Le joueur visé par le laser n'est pas prévenu | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [B07](unreal-aaa-2026-12-22/4-boss.md) (= V16) | Le crochet et sa chaîne ne se voient pas en vol | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [V01](unreal-aaa-2026-12-22/6-effets.md) | Impact de base pauvre et toujours identique | Effets | certain |  | revérifié dans le code, à voir en jeu (5a08bca6) |
| [B25](unreal-aaa-2026-12-23-tour7/1-boss-integration.md) | Chaîne du Contremaître mort accrochée en l'air | Intégration | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [B29](unreal-aaa-2026-12-24-tour16/4-boss.md) | En coop, le boss ne change jamais de cible | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [C09](unreal-aaa-2026-12-22/2-combat.md) | Aucune aide à la visée à la manette | Héros (caméra, entrées) | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C26](unreal-aaa-2026-12-23-tour5/2-camera.md) | Héros immobile si la liste de branchement est suivie à la lettre | Héros (caméra, entrées) | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C43](unreal-aaa-2026-12-23-tour6/3-reglages-sauvegarde.md) | L'étal du marchand affiche « & É " » au lieu de 1 2 3 | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (7b118dec) |
| [C46](unreal-aaa-2026-12-23-tour7/1-boss-integration.md) | Caméra figée quand un boss arrive pendant un plan du héros | Intégration | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [C56](unreal-aaa-2026-12-24-tour16/16-integration-combat.md) | La caméra bute sur les ennemis et s'écrase sur la tête du héros | Intégration | certain |  | revérifié dans le code, à voir en jeu (8239523d) |
| [E04](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Projection contre le décor absente | Vagues (règle), Effets (rendu) | certain |  | revérifié dans le code, à voir en jeu (c14a2fef) |
| [E10](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Une Élite n'a pas de barre de vie | Interface | certain |  | revérifié dans le code, à voir en jeu (27d5b90f) |
| [E100](unreal-aaa-2026-12-24-tour16/26-debordement-hors-ligne.md) | L'explosion d'un monstre envoyé blesse ceux qui l'ont payé | PvP | certain |  | revérifié dans le code, à voir en jeu (6b9407b3) |
| [E101](unreal-aaa-2026-12-24-tour16/26-debordement-hors-ligne.md) | En 2 contre 2, chaque gemme donne 20 % d'XP en moins | PvP | certain |  | revérifié dans le code, à voir en jeu (6b9407b3) |
| [E11](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Pas de liseré d'Élite | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [E16](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Pas de forge d'arme en partie | Hub et forge | certain | oui | revérifié dans le code, à voir en jeu (0e6366ef) |
| [E20](unreal-aaa-2026-12-23-tour3/4-matieres.md) | Le Fissureur n'apparaît jamais en partie | Élites et vagues | certain | oui | revérifié dans le code, à voir en jeu (c14a2fef) |
| [E33](unreal-aaa-2026-12-23-tour6/3-reglages-sauvegarde.md) | Pas de reprise d'une partie en cours | Sauvegarde et réglages | certain |  | revérifié dans le code et les tests, reprise complète à jouer sur PC (7b118dec) |
| [E38](unreal-aaa-2026-12-23-tour9/1-reprise.md) | Forge absente de la partie suspendue (dès que la PR 492 arrive) | Hub et forge | certain |  | revérifié dans le code, à voir en jeu (0e6366ef) |
| [E42](unreal-aaa-2026-12-23-tour10/1-coop.md) | Pause et fin de partie ignorent la partie en ligne (dès que la PR 520 l'ouvre) | Interface | certain |  | revérifié dans le code, à voir en jeu (fdb9202b) |
| [E62](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Coop, invité : autel, marchand et Faille sans flèche ni temps restant | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [E69](unreal-aaa-2026-12-24-tour15/1-effets.md) | Coop : les coups des alliés n'ont aucun effet visuel | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (c88091d4) |
| [E73](unreal-aaa-2026-12-24-tour16/1-ennemis.md) | Les ennemis bloquent le corps du héros | Intégration | certain |  | revérifié dans le code, à voir en jeu (423e821a) |
| [E74](unreal-aaa-2026-12-24-tour16/1-ennemis.md) | Les ennemis visent toujours le héros le plus proche | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [E75](unreal-aaa-2026-12-24-tour16/1-ennemis.md) | L'explosion du Pétard traverse les murs | Intégration | certain |  | revérifié dans le code, à voir en jeu (8239523d) |
| [E76](unreal-aaa-2026-12-24-tour16/1-ennemis.md) | L'explosion du Pétard sur les ennemis grandit avec les vagues | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [E90](unreal-aaa-2026-12-24-tour16/10-coop.md) | L'ultime d'un allié ne se joue jamais sur l'écran d'un invité | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (c88091d4) |
| [E91](unreal-aaa-2026-12-24-tour16/13-coop-godot.md) | Les cartes épiques de l'hôte sont offertes à chaque invité | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (c88091d4) |
| [E93](unreal-aaa-2026-12-24-tour16/13-coop-godot.md) | L'invité ne gagne rien dans son profil | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (c88091d4) |
| [H02](unreal-aaa-2026-12-22/3-heros.md) | Le Sceau est entouré de 9 cônes orange qui tournent | Sévère | certain |  | revérifié dans le code, à voir en jeu (656150b4) |
| [H03](unreal-aaa-2026-12-22/3-heros.md) | Charge de l'Éventail sans signal visuel | Sévère | certain |  | revérifié dans le code, à voir en jeu (f13e75e4) |
| [H08](unreal-aaa-2026-12-22/3-heros.md) | Dash sans aucun effet propre | Demain-9 | certain |  | revérifié dans le code, à voir en jeu (2315a0c2) |
| [H09](unreal-aaa-2026-12-22/3-heros.md) | « Retour » non signalé | Interface | certain |  | revérifié dans le code, à voir en jeu (27d5b90f) |
| [H10](unreal-aaa-2026-12-22/3-heros.md) | Ancre affichée en sablier de deux cônes | Demain-9 | certain |  | revérifié dans le code, à voir en jeu (2315a0c2) |
| [H14](unreal-aaa-2026-12-22/3-heros.md) | « Lancer les remparts » non signalé | Interface | certain |  | revérifié dans le code, à voir en jeu (27d5b90f) |
| [H18](unreal-aaa-2026-12-23/1-severe.md) | Les croissants en feu au repos noient le signal « prête » de la charge de Sévère | Sévère | certain | oui | revérifié dans le code, à voir en jeu (f13e75e4) |
| [H23](unreal-aaa-2026-12-23-tour3/1-severe.md) | Coup chargé lancé tout seul après les cartes et en fin de partie (Fantassin, Demain-9, Brèche) | Sévère | certain | oui | revérifié dans le code, à voir en jeu (02487bd7) |
| [H60](unreal-aaa-2026-12-23-tour11/4-pvp.md) | Citadelle inversée et Ressac font glisser le Fanal et les héros adverses | PvP | certain |  | revérifié dans le code, à voir en jeu (9dc90acc) |
| [R13](unreal-aaa-2026-12-22/1-rendu.md) | Aucune capture prévue | Intégration | certain |  | revérifié dans le code, à voir en jeu (a88403a0) |
| [R14](unreal-aaa-2026-12-22/1-rendu.md) | Piste trop sombre | Radôme | probable |  | revérifié dans le code, à voir en jeu (8829cbf3) |
| [R22](unreal-aaa-2026-12-23/2-matieres.md) | Le liseré repeint Tireur, Tank et Pétard en bleu-gris | Modèles | certain | oui | revérifié dans le code, à voir en jeu (061ccdac + 0e09c2ef) |
| [R23](unreal-aaa-2026-12-23/2-matieres.md) | Ennemis affichés en maillage réduit à distance de combat | Modèles | probable | oui | revérifié dans le code, à voir en jeu (d8d5c918) |
| [R25](unreal-aaa-2026-12-23/2-matieres.md) | Le passage court du PC laisse les lueurs et soudures non faites, sans alerte | Modèles | certain | oui | revérifié dans le code, à voir en jeu (d8d5c918) |
| [R28](unreal-aaa-2026-12-23-tour3/4-matieres.md) | Les héros restent en maillage réduit, toujours à l'écran | Modèles | probable |  | revérifié dans le code, à voir en jeu (0e09c2ef) |
| [R35](unreal-aaa-2026-12-23-tour11/3-fonderie.md) | Contre-lumière à 7 lux dans toutes les arènes | Fonderie | certain |  | revérifié dans le code, à voir en jeu (41dc7535) |
| [R53](unreal-aaa-2026-12-24-tour15/4-fonderie.md) | Débordement : sol du nouveau décor plus petit que la cour (64 m pour 80) | Fonderie | probable |  | revérifié dans le code, à voir en jeu (578bbe3d) |
| [S09](unreal-aaa-2026-12-22/7-sons.md) | Le thème de vague repart quand le boss final tombe | Son | certain |  | revérifié dans le code, à voir en jeu (c41ffce8) |
| [S12](unreal-aaa-2026-12-22/7-sons.md) | Aucun compresseur ni limiteur du projet sur la sortie | Son | certain | oui | revérifié dans le code, à voir en jeu (c41ffce8) |
| [S38](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Coop, invité : niveau, ramassage et cartes sans son | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [S39](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Coop, invité : Faille, portes et chute du boss sans son | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [T01](unreal-aaa-2026-12-23-tour7/2-tutoriel.md) | Sévère : l'étape du combo ne se valide pas de près | Tutoriel | certain |  | revérifié dans le code, à voir en jeu (0b2bb173) |
| [T02](unreal-aaa-2026-12-23-tour7/2-tutoriel.md) | La leçon des cartes annonce une pause qui n'existe pas | Tutoriel | certain |  | revérifié dans le code, à voir en jeu (0b2bb173) |
| [U04](unreal-aaa-2026-12-22/8-interface.md) | Losanges à la place des illustrations | Interface | certain |  | revérifié dans le code, à voir en jeu (27d5b90f) |
| [U05](unreal-aaa-2026-12-22/8-interface.md) | Pas de « avant → après » | Interface | certain |  | revérifié dans le code, à voir en jeu (27d5b90f) |
| [U09](unreal-aaa-2026-12-22/8-interface.md) | Tous les objets ont la même icône en pause et en fin de partie | Interface | certain | oui | revérifié dans le code, à voir en jeu (27d5b90f) |
| [U10](unreal-aaa-2026-12-22/8-interface.md) | Changements de lieu sans transition | Déroulé de partie | certain |  | revérifié dans le code, à voir en jeu (ca919721) |
| [U16](unreal-aaa-2026-12-22/8-interface.md) | Les volumes choisis ne sont pas appliqués au hub | Sauvegarde et réglages | certain | oui | revérifié dans le code, à voir en jeu (0e6366ef) |
| [U19](unreal-aaa-2026-12-23-tour3/5-partie.md) | La carte ne montre pas la progression vers une transformation | Interface | certain |  | revérifié dans le code, à voir en jeu (27d5b90f) |
| [U24](unreal-aaa-2026-12-23-tour5/3-interface.md) | « Rappeler la lame » du Fantassin jamais affiché : la case paraît en recharge | Interface | certain |  | revérifié dans le code, à voir en jeu (be1c2425) |
| [U34](unreal-aaa-2026-12-23-tour10/1-coop.md) | Adresse publique de l'hôte montrée pendant la connexion, après un échec et à la copie | Interface | certain |  | revérifié dans le code, à voir en jeu (f06c3b22) |
| [U35](unreal-aaa-2026-12-23-tour10/1-coop.md) | Signal posé sur un boss proche : la marque couvre sa barre de vie et les annonces | Interface | certain |  | revérifié dans le code, à voir en jeu (f06c3b22) |
| [U60](unreal-aaa-2026-12-23-tour11/4-pvp.md) | Aucune flèche de danger hors écran en PvP | PvP | certain |  | revérifié dans le code, à voir en jeu (9dc90acc) |
| [U66](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Coop : alliés sans nom ni couleur dans l'arène | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [U75](unreal-aaa-2026-12-24-tour15/3-coop.md) | Coop : allié à terre introuvable de loin | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (5a40b65c) |
| [U78](unreal-aaa-2026-12-24-tour16/3-fantassin.md) | Le mode daltonien ne change rien dans l'arène | Effets | certain |  | revérifié dans le code, à voir en jeu (1a80db8c) |
| [U80](unreal-aaa-2026-12-24-tour16/8-interface.md) | Records annonce de faux objectifs | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (a554e357) |
| [V02](unreal-aaa-2026-12-22/6-effets.md) | Traînée d'épée illisible | Effets | probable |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [V19](unreal-aaa-2026-12-22/6-effets.md) | Objets indiscernables | Effets | certain |  | revérifié dans le code, à voir en jeu (08724320) |
| [V20](unreal-aaa-2026-12-22/6-effets.md) | Couleurs de danger portées par le joueur | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [V26](unreal-aaa-2026-12-23-tour7/5-effets.md) | Le Fantassin n'a pas les nouveaux impacts en partie | Effets | certain |  | revérifié dans le code, à voir en jeu (5a08bca6) |
| [V40](unreal-aaa-2026-12-23-tour9/2-effets.md) | Onde de choc des boss trouée : le joueur voit des passages qui n'existent pas | Effets | certain |  | revérifié dans le code, à voir en jeu (366f2ed3) |
| [V77](unreal-aaa-2026-12-24-tour15/1-effets.md) | Zones de danger : quartiers éteints pris pour des allées sûres | Effets | certain |  | revérifié dans le code, à voir en jeu (eea1b265) |

### P2 : finition visible

| N° | Défaut | Fil propriétaire | Certitude | Vérifié | État |
|---|---|---|---|---|---|
| [E31](unreal-aaa-2026-12-23-tour6/3-reglages-sauvegarde.md) | Statistiques déjà acquises sous Unreal perdues | Sauvegarde et réglages | certain |  | clos par décision S-28 : anciennes statistiques de test non importées (7b118dec) |
| [E39](unreal-aaa-2026-12-23-tour9/1-reprise.md) | Plantage après une reprise : la partie est perdue | Sauvegarde et réglages | certain |  | accepté : même règle que Godot, une copie de vague permettrait de rejouer un échec en tuant le jeu (7b118dec) |
| [E66](unreal-aaa-2026-12-24-tour14/2-coop-regles.md) | Coop : de gros paquets peuvent bloquer l'hôte sous Windows | Réseau et coop | probable |  | partiel : fait dans le code, à démontrer sous Windows (4231c867) |
| [R06](unreal-aaa-2026-12-22/1-rendu.md) | Grain en blocs | Fonderie | certain |  | partiel : réglé, à juger sur PC (aa729757) |
| [R20](unreal-aaa-2026-12-22/1-rendu.md) | Jambes du héros perdues dans le sol | Fonderie | probable |  | partiel : bottes encore proches du sol en clarté (aa729757) |
| [R45](unreal-aaa-2026-12-23-tour11/3-fonderie.md) | Coût du matériau du sol jamais mesuré | Fonderie | probable |  | ouvert |
| [R60](unreal-aaa-2026-12-24-tour15/2-cour.md) | Cour de nuit : ennemis presque de la valeur du sol | Cour des Astres | probable |  | partiel : contre-lumière branchée, contraste à juger en jeu (6446d110) |
| [R65](unreal-aaa-2026-12-24-tour15/2-cour.md) | Cour : coût de rendu jamais mesuré, huit braseros avec ombres | Cour des Astres | probable |  | partiel : braseros sans ombre, coût à mesurer sur le PC (6446d110) |
| [S50](unreal-aaa-2026-12-24-tour16/33-tete-assemblee-45dfd5d3.md) | Le fond seul sonne comme la piste étouffée | Intégration | probable |  | partiel : part de brillance rendue au calme, à écouter (P61) (3a4e0538) |
| [T05](unreal-aaa-2026-12-23-tour7/2-tutoriel.md) | Images de cartes inégales | Interface | certain |  | ouvert |
| [U18](unreal-aaa-2026-12-22/8-interface.md) | Matières unies | Hub et forge | certain |  | matières branchées et distinctes, à confirmer par une capture Unreal (0e6366ef) |
| [U23](unreal-aaa-2026-12-23-tour5/3-interface.md) | Des objets différents partagent le même emblème, dont tous les Uniques | Interface | certain |  | ouvert, attend des images peintes (be1c2425) |
| [U46](unreal-aaa-2026-12-23-tour11/2-hub-forge.md) | Accessoires et flammes du hub trop simples de près | Hub et forge | certain |  | partiel : reste le foyer (R78) (5c706152) |
| [U47](unreal-aaa-2026-12-23-tour11/2-hub-forge.md) | 23 lampes sans ombre dans le hub, lumière plate | Hub et forge | probable |  | partiel : trois lampes à ombres, coût et fuites à voir sur le PC (5c706152) |
| [V30](unreal-aaa-2026-12-23-tour7/5-effets.md) | Zones de danger aux contours encore circulaires | Effets | certain |  | partiel : contours complets assumés (FX-112), à juger en jeu (6dd1d793) |
| [V63](unreal-aaa-2026-12-23-tour12/3-effets.md) | Beaucoup plus de triangles pour les pierres, coût jamais mesuré | Effets | certain |  | partiel : onde de boss 2486 triangles, coût en ms à mesurer sur le PC (6dd1d793) |
| [E09](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Corps en aplat uni et ennemis noyés dans l'ombre | Effets | certain |  | à revoir en jeu |
| [B04](unreal-aaa-2026-12-22/4-boss.md) | La zone dessinée est plus petite que la zone qui frappe | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [B05](unreal-aaa-2026-12-22/4-boss.md) (= S03) | Pas de présence sonore continue | Son | certain |  | revérifié dans le code, à voir en jeu (c41ffce8) |
| [B06](unreal-aaa-2026-12-22/4-boss.md) | Les boss ne s'adaptent pas au joueur | Intégration | certain |  | revérifié dans le code, à voir en jeu (a88403a0) |
| [B14](unreal-aaa-2026-12-22/4-boss.md) | Œufs, crachats et rayon en formes simples | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [B16](unreal-aaa-2026-12-22/4-boss.md) | Ferraille fantôme | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [B17](unreal-aaa-2026-12-22/4-boss.md) | Fonte, aimant et ouverture sans effet propre | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [B18](unreal-aaa-2026-12-22/4-boss.md) | Fissure lumineuse en zigzag au sol | Intégration | probable |  | revérifié dans le code, à voir en jeu (240329bd) |
| [B19](unreal-aaa-2026-12-22/4-boss.md) | Mort simplifiée | Intégration | certain |  | revérifié dans le code, à voir en jeu (240329bd) |
| [B21](unreal-aaa-2026-12-22/4-boss.md) | Dépouilles sans fin propre | Intégration | certain |  | revérifié dans le code, à voir en jeu (0b2bb173) |
| [B22](unreal-aaa-2026-12-22/4-boss.md) | Arrivée du Contremaître sans mise en scène hors de l'usine | Intégration | probable |  | revérifié dans le code, à voir en jeu (240329bd) |
| [B23](unreal-aaa-2026-12-23-tour3/5-partie.md) | Double Boss : l'éclat de mort peut sortir du boss vivant | Intégration | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [B24](unreal-aaa-2026-12-23-tour3/5-partie.md) | Double Boss : la caméra ne suit qu'un seul boss | Intégration | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [B26](unreal-aaa-2026-12-23-tour7/1-boss-integration.md) | Deux boss s'enfoncent encore dans le sol à l'entraînement | Intégration | certain |  | revérifié dans le code, à voir en jeu (0b2bb173) |
| [B27](unreal-aaa-2026-12-23-tour7/1-boss-integration.md) | Mort de l'Astrarique très lourde | Intégration | probable |  | revérifié dans le code, import et cadence à voir sur PC (d97cfdcc) |
| [B28](unreal-aaa-2026-12-23-tour7/1-boss-integration.md) | Cônes de repère sur la sortie de terre | Intégration | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [B30](unreal-aaa-2026-12-24-tour16/4-boss.md) | Astrarique : un disque plein recouvre le Cadran, et la secousse compte deux fois | Effets | certain |  | revérifié dans le code, à voir en jeu (1a80db8c) |
| [B31](unreal-aaa-2026-12-24-tour16/4-boss.md) | Double Boss : le second arrive plus tard et sans entrée | Intégration | certain |  | revérifié dans le code, à voir en jeu (c88091d4) |
| [B32](unreal-aaa-2026-12-24-tour16/4-boss.md) | Le Grappin s'arrête sur le décor | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [B33](unreal-aaa-2026-12-24-tour16/4-boss.md) | Chute du boss sans vague de poussière ni gerbe dorée | Intégration | probable |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [B37](unreal-aaa-2026-12-24-tour16/16-integration-combat.md) | Le saut et le dernier coup de pilon du Contremaître s'arrêtent derrière un pilier | Intégration | certain |  | revérifié dans le code, à voir en jeu (8239523d) |
| [B38](unreal-aaa-2026-12-24-tour16/16-integration-combat.md) | Le boss éjecte encore le héros en retombant | Intégration | certain |  | revérifié dans le code, à voir en jeu (8239523d) |
| [C04](unreal-aaa-2026-12-22/2-combat.md) | Lame montante absente | Intégration | certain |  | revérifié dans le code, à voir en jeu (f1ef76a1) |
| [C05](unreal-aaa-2026-12-22/2-combat.md) | Esquive au dernier moment sans image | Effets | certain |  | revérifié dans le code, à voir en jeu (5a08bca6) |
| [C06](unreal-aaa-2026-12-22/2-combat.md) | Les effets continuent pendant le gel d'image | Effets | certain |  | revérifié dans le code, à voir en jeu (5a08bca6) |
| [C07](unreal-aaa-2026-12-22/2-combat.md) | Corps rigide à la ruée, au saut et à l'atterrissage | Effets | certain |  | revérifié dans le code, à voir en jeu (275b6f46) |
| [C11](unreal-aaa-2026-12-22/2-combat.md) | Pas de recul quand le héros est encerclé | Héros (caméra, entrées) | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C12](unreal-aaa-2026-12-22/2-combat.md) | Réglages de confort absents | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (240329bd) |
| [C13](unreal-aaa-2026-12-22/2-combat.md) | Touches non modifiables | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (ccb31dba) |
| [C18](unreal-aaa-2026-12-22/2-combat.md) | Aucune inclinaison du corps | Héros (caméra, entrées) | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C19](unreal-aaa-2026-12-22/2-combat.md) | Saut de pose quand un fondu est interrompu | Intégration | probable |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C20](unreal-aaa-2026-12-22/2-combat.md) | Vitesse d'attaque non suivie dans la version simple | Intégration | certain |  | revérifié dans le code, à voir en jeu (f1ef76a1) |
| [C21](unreal-aaa-2026-12-23-tour3/2-fantassin.md) | Lancer la lame en courant ne tourne pas le corps vers le viseur | Intégration | certain |  | revérifié dans le code, à voir en jeu (240329bd) |
| [C22](unreal-aaa-2026-12-23-tour3/2-fantassin.md) | Fumée d'Emprise bleu foudre au lieu de bleu-vert | Intégration | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C24](unreal-aaa-2026-12-23-tour3/2-fantassin.md) | Geste de douleur coupé quand le héros est touché en chargeant | Intégration | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C27](unreal-aaa-2026-12-23-tour5/2-camera.md) | La touche tenue sur « Reprendre » agit en jeu | Intégration | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C28](unreal-aaa-2026-12-23-tour5/2-camera.md) | Ruée, compétence et ultime hors du verrou de touche | Intégration | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C29](unreal-aaa-2026-12-23-tour5/2-camera.md) | Attaque bloquée après une perte de focus | Héros (caméra, entrées) | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C30](unreal-aaa-2026-12-23-tour5/2-camera.md) | Aucun réglage d'aide à la visée | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C31](unreal-aaa-2026-12-23-tour5/2-camera.md) | Arrivées des héros sans effets | Effets | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C32](unreal-aaa-2026-12-23-tour5/2-camera.md) | Croissants de Sévère détachés du corps pendant sa descente | Intégration | probable |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C35](unreal-aaa-2026-12-23-tour6/1-integration.md) | Remparts de Brèche suspendus au-dessus du sol à l'arrivée et à la réapparition | Intégration | certain |  | revérifié dans le code, à voir en jeu (240329bd) |
| [C36](unreal-aaa-2026-12-23-tour6/1-integration.md) | Deux mises en scène superposées à la réapparition | Intégration | certain |  | revérifié dans le code, à voir en jeu (240329bd) |
| [C37](unreal-aaa-2026-12-23-tour6/1-integration.md) | Compétence lancée en courant : le corps part vers la course, pas le viseur | Intégration | certain |  | revérifié dans le code, à voir en jeu (240329bd) |
| [C39](unreal-aaa-2026-12-23-tour6/1-integration.md) | « Mouvements réduits » n'agit pas sur les plans du héros | Intégration | certain |  | revérifié dans le code, à voir en jeu (240329bd) |
| [C49](unreal-aaa-2026-12-23-tour10/1-coop.md) | Options : X vide « Attaque » sans prévenir | Interface | certain |  | revérifié dans le code, à voir en jeu (f06c3b22) |
| [C50](unreal-aaa-2026-12-24-tour16/2-roster.md) | Manette : la vibration ne suit pas la force du coup | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [C51](unreal-aaa-2026-12-24-tour16/3-fantassin.md) | Percée, Estoc, plongée et Lame montante renvoient les orbes | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [C52](unreal-aaa-2026-12-24-tour16/3-fantassin.md) | L'onde de l'Estoc plongeant traverse les murs | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [E05](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Résistances et faiblesses par type ignorées | Élites et vagues | certain |  | revérifié dans le code, à voir en jeu (402fba7a) |
| [E06](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Ennemis arrêtés par les obstacles bas | Élites et vagues | probable |  | revérifié dans le code, à voir en jeu (c14a2fef) |
| [E07](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Parade du Tank doublée | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [E102](unreal-aaa-2026-12-24-tour16/26-debordement-hors-ligne.md) | Les monstres d'une moitié visent les héros descendus dans la fosse | PvP | probable |  | revérifié dans le code, à voir en jeu (6b9407b3) |
| [E104](unreal-aaa-2026-12-24-tour16/30-hub-forge-pr560.md) | Alerte des effets effacée du résumé | Hub et forge | certain |  | revérifié dans le code, à voir en jeu (d5127905) |
| [E12](unreal-aaa-2026-12-22/5-ennemis-partie.md) | L'étiquette d'affixe passe derrière le décor et les autres ennemis | Interface | certain |  | revérifié dans le code, à voir en jeu (27d5b90f) |
| [E18](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Aucun objet Unique dans les offres | Déroulé de partie | certain |  | revérifié dans le code, à voir en jeu (ca919721) |
| [E19](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Autel, Marchand, convoi, Faille Instable et coffres faits de cubes, cônes et sphères | Effets | certain |  | revérifié dans le code, à voir en jeu (26bf5ec5) |
| [E21](unreal-aaa-2026-12-23-tour3/5-partie.md) | `run.sh match` seul ne se lie pas | Déroulé de partie | certain |  | revérifié, 31 tests verts (67419382) |
| [E24](unreal-aaa-2026-12-23-tour5/4-ennemis.md) | Fissureur tué en s'enfonçant : il meurt sous le sol | Élites et vagues | certain |  | revérifié dans le code, à voir en jeu (402fba7a) |
| [E25](unreal-aaa-2026-12-23-tour5/4-ennemis.md) | Fissure à rameaux lumineux, proche du motif « en racine » interdit | Élites et vagues | certain |  | revérifié dans le code, à voir en jeu (402fba7a) |
| [E26](unreal-aaa-2026-12-23-tour5/4-ennemis.md) | Cône du Tank et fissure en partie cachés sur sol inégal | Élites et vagues | probable |  | revérifié dans le code, à voir en jeu (402fba7a) |
| [E27](unreal-aaa-2026-12-23-tour5/4-ennemis.md) | Le soin du Soigneur sonne comme une récompense | Son | certain |  | revérifié dans les fichiers et les données, à écouter sur PC (8709ff2f) |
| [E30](unreal-aaa-2026-12-23-tour5/4-ennemis.md) | Coût des annonces de Tank près des marches | Élites et vagues | certain |  | revérifié hors moteur, cadence à mesurer sur PC (1d25f7cd) |
| [E32](unreal-aaa-2026-12-23-tour6/3-reglages-sauvegarde.md) | Maîtrise gagnée jamais montrée | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (7b118dec) |
| [E37](unreal-aaa-2026-12-23-tour7/3-ennemis.md) | Cônes de plusieurs Tanks confondus | Élites et vagues | probable |  | revérifié dans le code, à voir en jeu (1d25f7cd) |
| [E40](unreal-aaa-2026-12-23-tour9/1-reprise.md) | Suspendre fait perdre l'étal et la Faille sans prévenir | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (48262e1e) |
| [E43](unreal-aaa-2026-12-23-tour10/1-coop.md) | Délai de reconnexion passé ou hôte parti : l'écran ne se ferme pas | Interface | certain |  | revérifié dans le code, à voir en jeu (f06c3b22) |
| [E44](unreal-aaa-2026-12-23-tour10/1-coop.md) | Un invité absent bloque le salon, l'hôte ne peut pas le retirer | Interface | certain |  | revérifié dans le code, à voir en jeu (f06c3b22) |
| [E45](unreal-aaa-2026-12-23-tour11/1-modeles.md) | Autel, étal et coffre traversables : aucun volume pour le héros | Modèles | certain |  | revérifié dans le code, à voir en jeu (bff4818e) |
| [E46](unreal-aaa-2026-12-23-tour11/1-modeles.md) | Marchand encore en blocs, bras et balance peu lisibles | Modèles | certain |  | revérifié dans le code, à voir en jeu (abed6dbd) |
| [E48](unreal-aaa-2026-12-23-tour11/2-hub-forge.md) | Coop : la vague n'attend pas le joueur qui forge, pas de forge pour un invité | Hub et forge | certain |  | revérifié dans le code, à voir en jeu (fdb9202b) |
| [E63](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Coop, invité : ruée réussie à l'écran mais dégâts quand même à 150 ms | Réseau et coop | probable |  | revérifié dans le code, à voir en jeu (4231c867) |
| [E64](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Coop, invité : ennemis figés puis qui sautent sur liaison dégradée | Réseau et coop | probable |  | revérifié dans le code, à voir en jeu (4231c867) |
| [E65](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Coop, invité : autel et marchand en formes simples | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [E70](unreal-aaa-2026-12-24-tour15/2-cour.md) | Observatoire et combat contre l'Astrarique absents de l'accueil | Cour des Astres | certain |  | revérifié dans le code, à voir en jeu (6446d110) |
| [E71](unreal-aaa-2026-12-24-tour15/3-coop.md) | Coop, invité : dégât reçu après être sorti d'une zone | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (5a40b65c) |
| [E77](unreal-aaa-2026-12-24-tour16/1-ennemis.md) | Foule plus serrée : séparation dix fois trop faible | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [E78](unreal-aaa-2026-12-24-tour16/1-ennemis.md) | Ennemi intouchable pendant 0,3 s à l'apparition | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [E79](unreal-aaa-2026-12-24-tour16/1-ennemis.md) | Un Pétard à la mèche allumée ne peut plus être étourdi | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [E80](unreal-aaa-2026-12-24-tour16/1-ennemis.md) | Les Élites sont aspirées comme des ennemis normaux | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [E81](unreal-aaa-2026-12-24-tour16/1-ennemis.md) | Cône du Tank plus étroit que dans Godot | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [E86](unreal-aaa-2026-12-24-tour16/5-deroule.md) | XP du deuxième boss de mi-parcours non doublée | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [E92](unreal-aaa-2026-12-24-tour16/13-coop-godot.md) | Une brûlure bloque la relève d'un allié | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (c88091d4) |
| [E95](unreal-aaa-2026-12-24-tour16/15-cour-pr545.md) | Fusion de la PR 545 : l'Entraînement doit garder les deux mesures d'arène | Intégration | certain |  | revérifié dans le code, à voir en jeu (e021979f) |
| [E96](unreal-aaa-2026-12-24-tour16/16-integration-combat.md) | L'invité en ligne accroche sur les œufs | Réseau et coop | probable |  | revérifié dans le code, à voir en jeu (423e821a) |
| [E97](unreal-aaa-2026-12-24-tour16/17-integration-boss-partie.md) | Double Boss en coop : l'invité voit une autre entrée que l'hôte | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (c88091d4) |
| [H04](unreal-aaa-2026-12-22/3-heros.md) | Projectiles doublés par une sphère étirée | Sévère | certain |  | revérifié dans le code, à voir en jeu (656150b4) |
| [H05](unreal-aaa-2026-12-22/3-heros.md) | État des croissants absent du HUD | Interface | certain |  | revérifié dans le code, à voir en jeu (27d5b90f) |
| [H06](unreal-aaa-2026-12-22/3-heros.md) | Impact de croissant générique | Effets | certain |  | revérifié dans le code, à voir en jeu (5a08bca6) |
| [H07](unreal-aaa-2026-12-22/3-heros.md) | Arrivée, mort et relève non mises en scène | Héros (caméra, entrées) | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [H11](unreal-aaa-2026-12-22/3-heros.md) | Lance de la percée et de l'Élan affichée à l'arrivée | Demain-9 | certain |  | revérifié dans le code, à voir en jeu (2315a0c2) |
| [H12](unreal-aaa-2026-12-22/3-heros.md) | Arrivée, mort et relève non mises en scène | Héros (caméra, entrées) | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [H15](unreal-aaa-2026-12-22/3-heros.md) | Bond du bélier sans effet | Brèche | certain |  | revérifié dans le code, à voir en jeu (86bcd8ee) |
| [H16](unreal-aaa-2026-12-22/3-heros.md) | Arrivée, mort et relève non mises en scène | Héros (caméra, entrées) | certain |  | revérifié dans le code, à voir en jeu (240329bd) |
| [H19](unreal-aaa-2026-12-23/1-severe.md) | À pleine charge, l'éclat de droite couvre la tête de la cible à 6 m | Sévère | probable |  | revérifié dans le code, à voir en jeu (f13e75e4) |
| [H20](unreal-aaa-2026-12-23/1-severe.md) | La planche de preuve de la charge n'est pas prise depuis la caméra de jeu | Sévère | certain |  | revérifié dans le code, à voir en jeu (f13e75e4) |
| [H24](unreal-aaa-2026-12-23-tour3/1-severe.md) | Pause en pleine charge : le coup part à la reprise (tous les héros) | Sévère | probable |  | revérifié dans le code, à voir en jeu (02487bd7) |
| [H25](unreal-aaa-2026-12-23-tour3/1-severe.md) | L'éventail de Sévère flotte à gauche alors qu'elle lève le bras droit | Sévère | probable |  | revérifié dans le code, à voir en jeu (02487bd7) |
| [H28](unreal-aaa-2026-12-23-tour3/3-demain9.md) | Sans matériau lumineux, l'ancre de Demain-9 est invisible | Demain-9 | certain |  | revérifié dans le code, à voir en jeu (300ccf4a) |
| [H29](unreal-aaa-2026-12-23-tour3/3-demain9.md) | Percée ratée et percée réussie finissent par la même étoile | Demain-9 | certain |  | revérifié dans le code, à voir en jeu (300ccf4a) |
| [H30](unreal-aaa-2026-12-23-tour3/3-demain9.md) | Lance et étoile de la percée loin de l'axe du coup de pied | Demain-9 | certain | oui | revérifié dans le code, à voir en jeu (300ccf4a) |
| [H33](unreal-aaa-2026-12-23-tour3/6-breche.md) | L'onde du Bond, sans dégâts, se voit plus qu'un vrai coup | Brèche | certain | oui | revérifié dans le code, à voir en jeu (64ae101c) |
| [H37](unreal-aaa-2026-12-23-tour4/1-severe.md) | À la victoire, lames, Éventail et Sceau déjà partis touchent encore les ennemis figés | Sévère | certain |  | revérifié dans le code, à voir en jeu (dede0d77) |
| [H38](unreal-aaa-2026-12-23-tour4/1-severe.md) | À l'entraînement, l'Estoc part encore après la pause | Sévère | certain |  | revérifié dans le code, à voir en jeu (dede0d77) |
| [H39](unreal-aaa-2026-12-23-tour4/1-severe.md) | Manette : attaque gardée pendant la pause, un coup part à la reprise | Intégration | probable |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [H41](unreal-aaa-2026-12-23-tour4/2-demain9.md) | Sur les grands boss, l'étoile éclate loin au-dessus du pied qui frappe | Demain-9 | certain |  | revérifié dans le code, à voir en jeu (39f5b1b3) |
| [H42](unreal-aaa-2026-12-23-tour4/2-demain9.md) | L'impact commun s'ajoute à l'étoile de la percée : trop de blanc | Demain-9 | certain |  | revérifié dans le code, à voir en jeu (39f5b1b3) |
| [H43](unreal-aaa-2026-12-23-tour4/2-demain9.md) | Vue de dos, l'héroïne cache l'étoile qui dit « touché » | Demain-9 | probable |  | revérifié dans le code, à voir en jeu (39f5b1b3) |
| [H62](unreal-aaa-2026-12-24-tour16/2-roster.md) | Brèche : quatre coups comptent en trop pour les objets « tous les N ennemis touchés » | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [H63](unreal-aaa-2026-12-24-tour16/6-objets.md) | Brèche : relancer pendant la garde ne compte pas comme une compétence lancée | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [H64](unreal-aaa-2026-12-24-tour16/26-debordement-hors-ligne.md) | Brèche perd « Acier résonant » contre un héros | PvP | certain |  | revérifié dans le code, à voir en jeu (6b9407b3) |
| [R09](unreal-aaa-2026-12-22/1-rendu.md) | Cylindres creux et à facettes | Fonderie | certain |  | revérifié dans le code, à voir en jeu (aa729757) |
| [R10](unreal-aaa-2026-12-22/1-rendu.md) | Sol uniforme | Fonderie | certain |  | revérifié dans le code, à voir en jeu (aa729757) |
| [R11](unreal-aaa-2026-12-22/1-rendu.md) | Alcôves éclairées sans source visible | Fonderie | certain |  | revérifié dans le code, à voir en jeu (a8bcbaf6) |
| [R15](unreal-aaa-2026-12-22/1-rendu.md) | Poussière dorée absente | Radôme | certain |  | revérifié dans le code, à voir en jeu (8829cbf3) |
| [R16](unreal-aaa-2026-12-22/1-rendu.md) | Ciel et piste pauvres en détail | Radôme | probable |  | revérifié dans le code, à voir en jeu (8829cbf3) |
| [R19](unreal-aaa-2026-12-22/1-rendu.md) | Contremaître trop brillant | Modèles | certain |  | revérifié dans le code, à voir en jeu (d8d5c918) |
| [R24](unreal-aaa-2026-12-23/2-matieres.md) | Reflet recopié de Godot sans conversion : matières trop brillantes | Modèles | probable |  | revérifié dans le code, à voir en jeu (d8d5c918) |
| [R26](unreal-aaa-2026-12-23/2-matieres.md) | Un échec de préparation d'un modèle n'arrête pas `-Retour` et garde les anciens fichiers | Intégration | certain |  | revérifié dans le code, à voir en jeu (061ccdac + 0e09c2ef) |
| [R27](unreal-aaa-2026-12-23/2-matieres.md) | Luminosité multipliée en linéaire : Fantassin plus sombre que dans Godot | Modèles | probable |  | revérifié dans le code, à voir en jeu (d8d5c918) |
| [R29](unreal-aaa-2026-12-23-tour3/4-matieres.md) | Échecs d'import non nommés dans le résumé du PC | Modèles | certain |  | revérifié dans le code, à voir en jeu (061ccdac + 0e09c2ef) |
| [R30](unreal-aaa-2026-12-23-tour3/4-matieres.md) | « Fer mat » et « roche mate » rendus plus lisses que la carte | Modèles | certain |  | revérifié dans le code, à voir en jeu (0e09c2ef) |
| [R36](unreal-aaa-2026-12-23-tour11/3-fonderie.md) | Mutateur Nuit Néon : le ciel et la brume de la Fonderie ne s'éteignent plus | Fonderie | certain |  | revérifié dans le code, à voir en jeu (c352c588) |
| [R37](unreal-aaa-2026-12-23-tour11/3-fonderie.md) | Dalles soulevées par le Fissureur en gris uni dans la Fonderie | Fonderie | certain |  | revérifié dans le code, à voir en jeu (c352c588) |
| [R38](unreal-aaa-2026-12-23-tour11/3-fonderie.md) | Sans le kit, ancien décor avec les réglages du nouveau | Fonderie | certain |  | revérifié dans le code, à voir en jeu (578bbe3d) |
| [R39](unreal-aaa-2026-12-23-tour11/3-fonderie.md) | Matière manquante sans repli ni alerte | Fonderie | certain |  | revérifié dans le code, à voir en jeu (a8bcbaf6) |
| [R40](unreal-aaa-2026-12-23-tour11/3-fonderie.md) | Aperçu sans les reflets des lampes que le jeu garde | Fonderie | certain |  | revérifié dans le code, à voir en jeu (a8bcbaf6) |
| [R41](unreal-aaa-2026-12-23-tour11/3-fonderie.md) | Face à la lune, Tank et Faucheur se confondent avec le sol | Fonderie | certain |  | revérifié dans le code, à voir en jeu (a8bcbaf6) |
| [R42](unreal-aaa-2026-12-23-tour11/3-fonderie.md) | Tubes blancs, refusés par la charte | Fonderie | certain |  | revérifié dans le code, à voir en jeu (a8bcbaf6) |
| [R43](unreal-aaa-2026-12-23-tour11/3-fonderie.md) | Porte du boss nue | Fonderie | certain |  | revérifié dans le code, à voir en jeu (a8bcbaf6) |
| [R44](unreal-aaa-2026-12-23-tour11/3-fonderie.md) | Arcades répétées et nuages flous | Fonderie | certain |  | revérifié dans le code, à voir en jeu (50c31746) |
| [R49](unreal-aaa-2026-12-24-tour15/4-fonderie.md) | Fonderie : aperçus avec trois lampes que le jeu n'a pas | Fonderie | certain |  | revérifié dans le code, à voir en jeu (287945f9) |
| [R50](unreal-aaa-2026-12-24-tour15/4-fonderie.md) | Fonderie, vers l'ouest : Tank et Faucheur se confondent avec le fond | Fonderie | certain |  | revérifié dans le code, à voir en jeu (287945f9) |
| [R61](unreal-aaa-2026-12-24-tour15/2-cour.md) | Cour de jour : sol en grand aplat gris | Cour des Astres | certain |  | revérifié dans le code, à voir en jeu (1c2fd908) |
| [R62](unreal-aaa-2026-12-24-tour15/2-cour.md) | Cour : ouest et sud se ressemblent | Cour des Astres | certain |  | revérifié dans le code, à voir en jeu (6446d110) |
| [R66](unreal-aaa-2026-12-24-tour16/7-arenes.md) | Fonderie : le héros commence au centre de la cour | Fonderie | certain |  | revérifié dans le code, à voir en jeu (720433a8) |
| [R69](unreal-aaa-2026-12-24-tour16/9-son-effets.md) | Les ennemis meurent tous de la même façon | Modèles | certain |  | revérifié dans le code, à voir en jeu (45e1d7cd) |
| [R70](unreal-aaa-2026-12-24-tour16/9-son-effets.md) | Ennemis touchés sans bascule ni recul | Modèles | certain |  | revérifié dans le code, à voir en jeu (45e1d7cd) |
| [R71](unreal-aaa-2026-12-24-tour16/9-son-effets.md) | Foule de clones | Modèles | certain |  | revérifié dans le code, à voir en jeu (45e1d7cd) |
| [R72](unreal-aaa-2026-12-24-tour16/13-coop-godot.md) | Nuit Néon : l'invité joue en plein jour | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (c88091d4) |
| [R73](unreal-aaa-2026-12-24-tour16/15-cour-pr545.md) | Cour de jour : les plages usées se lisent comme des ombres | Cour des Astres | certain |  | revérifié dans le code, à voir en jeu (1c2fd908) |
| [R75](unreal-aaa-2026-12-24-tour16/19-corps-ennemis-pr552.md) | Chez l'invité en ligne, la foule reste un groupe de clones et recule moitié moins | Modèles | certain |  | revérifié dans le code, à voir en jeu (423e821a) |
| [R76](unreal-aaa-2026-12-24-tour16/26-debordement-hors-ligne.md) | Vapeur et flammes restent allumées autour des Fanaux | PvP | certain |  | revérifié dans le code, à voir en jeu (6b9407b3) |
| [R77](unreal-aaa-2026-12-24-tour16/30-hub-forge-pr560.md) | 52 fausses alertes « SANS TEXTURE » | Hub et forge | certain |  | revérifié dans le code, à voir en jeu (d5127905) |
| [R78](unreal-aaa-2026-12-24-tour16/30-hub-forge-pr560.md) | Foyer de la forge pauvre à 2 m | Hub et forge | certain |  | revérifié dans le code, à voir en jeu (d5127905) |
| [R83](unreal-aaa-2026-12-24-tour16/34-armes-portees-pr566.md) | Le nouveau Rempart perd le volume et la silhouette de la vitrine | Modèles | certain |  | revérifié dans le code, à voir en jeu (aa745cad) |
| [R84](unreal-aaa-2026-12-24-tour16/34-armes-portees-pr566.md) | La doublure ressemble à du carrelage bleu | Modèles | certain |  | revérifié dans le code, à voir en jeu (aa745cad) |
| [R86](unreal-aaa-2026-12-24-tour16/35-rempart-pr568.md) | Le fichier du Rempart pèse 21 Mo | Modèles | certain |  | revérifié dans le code, à voir en jeu (7c465d78) |
| [S04](unreal-aaa-2026-12-22/7-sons.md) | Pas de couche élémentaire | Son | certain |  | revérifié dans le code, à voir en jeu (c41ffce8) |
| [S05](unreal-aaa-2026-12-22/7-sons.md) | La Sévère renvoie une orbe en silence | Son | certain |  | revérifié dans le code, à voir en jeu (33417912) |
| [S06](unreal-aaa-2026-12-22/7-sons.md) | Scie du Recycleur importée sans boucle | Son | certain |  | revérifié dans le code, à voir en jeu (c41ffce8) |
| [S07](unreal-aaa-2026-12-22/7-sons.md) | Compétence, ultime et Emprise du Fantassin sans son | Intégration | certain |  | revérifié dans le code, à voir en jeu (a88403a0) |
| [S10](unreal-aaa-2026-12-22/7-sons.md) | Pas de réverbération d'arène | Son | certain |  | revérifié dans le code, à voir en jeu (c41ffce8) |
| [S13](unreal-aaa-2026-12-22/7-sons.md) | Le moteur peut couper des sons que le jeu croit protégés | Son | probable |  | revérifié, voix à mesurer sur PC (33417912) |
| [S14](unreal-aaa-2026-12-22/7-sons.md) | Survoler, choisir et ouvrir les cartes utilisent le même fichier | Son | certain |  | revérifié dans le code, à voir en jeu (a4ce9772) |
| [S15](unreal-aaa-2026-12-22/7-sons.md) | Refus et retour identiques et presque inaudibles dans les menus | Son | certain | oui | revérifié dans le code, à voir en jeu (33417912) |
| [S16](unreal-aaa-2026-12-22/7-sons.md) | Aucune alerte sonore de vie basse | Son | certain |  | revérifié dans le code, à voir en jeu (a4ce9772) |
| [S17](unreal-aaa-2026-12-22/7-sons.md) | Un import sonore oublié passe inaperçu | Son | certain | oui | revérifié dans le code, à voir en jeu (33417912) |
| [S22](unreal-aaa-2026-12-23-tour6/2-sons.md) | Animateur éteint (secours) : le boss ne joue plus son clip de mort | Son | certain |  | revérifié dans le code, à voir en jeu (886bfaeb) |
| [S23](unreal-aaa-2026-12-23-tour6/2-sons.md) | Mère-Crachat : mortier, verrou du laser et crachat muets | Son | certain |  | revérifié dans le code, à voir en jeu (886bfaeb) |
| [S24](unreal-aaa-2026-12-23-tour6/2-sons.md) | Seconde charge du Contremaître sans annonce sonore | Son | certain |  | revérifié dans le code, à voir en jeu (886bfaeb) |
| [S25](unreal-aaa-2026-12-23-tour6/2-sons.md) | Les secousses de boss s'additionnent | Son | certain |  | revérifié dans le code, à voir en jeu (886bfaeb) |
| [S30](unreal-aaa-2026-12-23-tour8/1-sons.md) | Verrou du laser de la Mère-Crachat couvert par la charge | Son | probable |  | revérifié dans le code, à voir en jeu (2678c834) |
| [S31](unreal-aaa-2026-12-23-tour8/1-sons.md) | Salve du mortier : un seul coup s'entend | Son | probable |  | revérifié dans le code, à voir en jeu (2678c834) |
| [S34](unreal-aaa-2026-12-23-tour8/1-sons.md) | Voix et mort du Soigneur trop graves pour de petits haut-parleurs | Son | probable |  | revérifié dans le code, à voir en jeu (2678c834) |
| [S40](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Coop, invité : sons d'alerte propres aux boss absents | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [S41](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Coop : le signal d'un allié ne s'entend pas | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [S42](unreal-aaa-2026-12-24-tour16/7-arenes.md) | Le tutoriel joue l'ambiance et l'écho de l'arène chargée dessous | Tutoriel et entraînement | certain |  | revérifié dans le code, à voir en jeu (9539df88) |
| [S43](unreal-aaa-2026-12-24-tour16/9-son-effets.md) | Relève d'un allié muette | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [S45](unreal-aaa-2026-12-24-tour16/21-sons-manquants.md) | Le bourdonnement peut continuer après la fermeture de la Faille | Intégration | probable |  | revérifié dans le code, à voir en jeu (e021979f) |
| [S47](unreal-aaa-2026-12-24-tour16/32-debordement-en-ligne-pr563.md) | Coup léger reçu sans son en coop | Réseau et coop | probable |  | revérifié dans le code, à voir en jeu (d8315ef2) |
| [S48](unreal-aaa-2026-12-24-tour16/33-tete-assemblee-45dfd5d3.md) | La batterie n'entre qu'au milieu de la partie | Intégration | certain |  | revérifié dans le code, à voir en jeu (3a4e0538) |
| [S49](unreal-aaa-2026-12-24-tour16/33-tete-assemblee-45dfd5d3.md) | La pause a plus de batterie que la vague qui suit | Intégration | certain |  | revérifié dans le code, à voir en jeu (3a4e0538) |
| [T03](unreal-aaa-2026-12-23-tour7/2-tutoriel.md) | Touches changées ignorées au tutoriel et à l'entraînement | Tutoriel | certain |  | revérifié dans le code, à voir en jeu (0b2bb173) |
| [T04](unreal-aaa-2026-12-23-tour7/2-tutoriel.md) | Bouton tenu à la fermeture d'un panneau : le héros agit | Tutoriel | probable |  | revérifié dans le code, à voir en jeu (0b2bb173) |
| [T08](unreal-aaa-2026-12-23-tour7/2-tutoriel.md) | L'ambiance baisse deux fois avec le volume général | Tutoriel | certain |  | revérifié dans le code, à voir en jeu (0b2bb173) |
| [T11](unreal-aaa-2026-12-24-tour16/7-arenes.md) | Entraînement : les boss croient l'arène large de 30 m sur toutes les cartes | Tutoriel et entraînement | certain |  | revérifié dans le code, à voir en jeu (9539df88) |
| [U02](unreal-aaa-2026-12-22/8-interface.md) | Bannières d'événement trop petites | Interface | certain |  | revérifié dans le code, à voir en jeu (27d5b90f) |
| [U06](unreal-aaa-2026-12-22/8-interface.md) | Détail redondant et écran déséquilibré | Interface | certain |  | revérifié dans le code, à voir en jeu (27d5b90f) |
| [U101](unreal-aaa-2026-12-24-tour16/18-interface-pr550.md) | Étal de l'invité en ligne : rareté, remise et mot « Maudit » absents | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (423e821a) |
| [U105](unreal-aaa-2026-12-24-tour16/25-debordement-forge-pr555.md) | Flèches de danger cachées par la forge | PvP | certain |  | revérifié dans le code, à voir en jeu (6b9407b3) |
| [U106](unreal-aaa-2026-12-24-tour16/25-debordement-forge-pr555.md) | Clic molette : achat immédiat, jamais annoncé | PvP | certain |  | revérifié dans le code, à voir en jeu (6b9407b3) |
| [U11](unreal-aaa-2026-12-22/8-interface.md) | Curseur « Voix » sans effet | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (a4ce9772) |
| [U111](unreal-aaa-2026-12-24-tour16/31-debordement-pr562.md) | Interagir réglé sur la molette : plus aucun achat au clavier | PvP | certain |  | revérifié dans le code, à voir en jeu (bc61bd0b) |
| [U113](unreal-aaa-2026-12-24-tour16/32-debordement-en-ligne-pr563.md) | Le « +N » de Rancune manque chez l'invité | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (d8315ef2) |
| [U114](unreal-aaa-2026-12-24-tour16/32-debordement-en-ligne-pr563.md) | Coup léger reçu : ni direction ni son chez l'invité | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (fbac48f6) |
| [U12](unreal-aaa-2026-12-22/8-interface.md) | Aides clavier quand on ouvre un menu à la manette | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (7b118dec) |
| [U13](unreal-aaa-2026-12-22/8-interface.md) | Choix du héros serré en 4:3 | Déroulé de partie | certain |  | revérifié dans le code, à voir en jeu (ca919721) |
| [U17](unreal-aaa-2026-12-22/8-interface.md) | Le héros choisi n'apparaît pas | Hub et forge | certain |  | revérifié dans le code, à voir en jeu (0e6366ef) |
| [U20](unreal-aaa-2026-12-23-tour3/5-partie.md) | Mutateurs impossibles à relire après la bannière | Interface | certain |  | revérifié dans le code, à voir en jeu (27d5b90f) |
| [U21](unreal-aaa-2026-12-23-tour3/5-partie.md) | Transformations gagnées absentes de la pause et du HUD | Interface | probable |  | revérifié dans le code, à voir en jeu (be1c2425) |
| [U22](unreal-aaa-2026-12-23-tour5/3-interface.md) | La même statistique s'écrit de deux façons, en pause et dans la fiche | Interface | certain |  | revérifié dans le code, à voir en jeu (be1c2425) |
| [U25](unreal-aaa-2026-12-23-tour5/3-interface.md) | Longue partie : effets des objets illisibles en pause et dans la fiche | Interface | certain |  | revérifié dans le code, à voir en jeu (be1c2425) |
| [U28](unreal-aaa-2026-12-23-tour6/3-reglages-sauvegarde.md) | Aide à la visée et réserve d'offres coupées par le joueur : réactivées une fois | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (7b118dec) |
| [U30](unreal-aaa-2026-12-23-tour6/3-reglages-sauvegarde.md) | Options de Godot absentes | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (7b118dec) |
| [U32](unreal-aaa-2026-12-23-tour9/1-reprise.md) | « Suspendre et quitter » ne dit pas que la partie est gardée | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (48262e1e) |
| [U36](unreal-aaa-2026-12-23-tour10/1-coop.md) | Le collage d'adresse accepte et affiche n'importe quel texte | Interface | certain |  | revérifié dans le code, à voir en jeu (f06c3b22) |
| [U37](unreal-aaa-2026-12-23-tour10/1-coop.md) | Pavé manette sans IPv6 ni nom de machine | Interface | certain |  | revérifié dans le code, à voir en jeu (f06c3b22) |
| [U38](unreal-aaa-2026-12-23-tour10/1-coop.md) | Carte ou difficulté changée sans prévenir les joueurs prêts | Interface | certain |  | revérifié dans le code, à voir en jeu (f06c3b22) |
| [U39](unreal-aaa-2026-12-23-tour10/1-coop.md) | Aucun nom de joueur, seulement J1 à J4 | Interface | certain |  | revérifié dans le code, à voir en jeu (f06c3b22) |
| [U40](unreal-aaa-2026-12-23-tour10/1-coop.md) | Textes de 18 px trop petits pour un téléviseur | Interface | certain |  | revérifié dans le code, à voir en jeu (ab1754c8) |
| [U42](unreal-aaa-2026-12-23-tour10/1-coop.md) | Retour brutal en combat après une reconnexion | Interface | certain |  | revérifié dans le code, à voir en jeu (fdb9202b) |
| [U43](unreal-aaa-2026-12-23-tour10/1-coop.md) | Les marques sautent quand deux cibles se croisent | Interface | certain |  | revérifié dans le code, à voir en jeu (f06c3b22) |
| [U45](unreal-aaa-2026-12-23-tour11/2-hub-forge.md) | Éclair du mannequin invisible : surcouche posée sur un maillage procédural | Hub et forge | certain |  | revérifié dans le code, à voir en jeu (5c706152) |
| [U48](unreal-aaa-2026-12-23-tour11/2-hub-forge.md) | Armes de la forge affichées en grand avec leurs polygones | Hub et forge | certain |  | revérifié dans le code, à voir en jeu (5c706152) |
| [U53](unreal-aaa-2026-12-23-tour11/2-hub-forge.md) | Étiquettes du hub entassées devant le mannequin | Hub et forge | probable |  | revérifié dans le code, à voir en jeu (5c706152) |
| [U61](unreal-aaa-2026-12-23-tour11/4-pvp.md) | Jauge de déséquilibre du boss absente en PvP | PvP | certain |  | revérifié dans le code, à voir en jeu (9dc90acc) |
| [U62](unreal-aaa-2026-12-23-tour11/4-pvp.md) | Pas de contour d'équipe sur les héros | PvP | certain |  | revérifié dans le code, à voir en jeu (d641e8c0) |
| [U64](unreal-aaa-2026-12-23-tour11/4-pvp.md) | Écran de fin PvP générique | PvP | certain |  | revérifié dans le code, à voir en jeu (d641e8c0) |
| [U67](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Coop, hôte : ni délai ni relève affichés pour un allié à terre | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [U68](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Coop : pseudos absents de la liste et des signaux en jeu | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [U69](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Coop, invité : boss intermédiaire annoncé comme une vague | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [U70](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Coop : autel, marchand et portail non signalables | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [U76](unreal-aaa-2026-12-24-tour15/3-coop.md) | Coop : allié hors écran sans repère | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (5a40b65c) |
| [U77](unreal-aaa-2026-12-24-tour15/5-pvp.md) | Débordement : contour adverse trop proche de l'orange du feu | PvP | probable |  | revérifié dans le code, à voir en jeu (578bbe3d) |
| [U81](unreal-aaa-2026-12-24-tour16/8-interface.md) | Signal d'équipe introuvable dans Commandes | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (a554e357) |
| [U82](unreal-aaa-2026-12-24-tour16/8-interface.md) | Titre de profil impossible à équiper | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (a554e357) |
| [U83](unreal-aaa-2026-12-24-tour16/8-interface.md) | Records sans la moitié des statistiques | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (a554e357) |
| [U84](unreal-aaa-2026-12-24-tour16/8-interface.md) | Pas de bouton « Signaler un bug » | Interface | certain |  | revérifié dans le code, à voir en jeu (fc763026) |
| [U85](unreal-aaa-2026-12-24-tour16/8-interface.md) | Aide des touches absente des premières parties | Interface | certain |  | revérifié dans le code, à voir en jeu (423e821a) |
| [U86](unreal-aaa-2026-12-24-tour16/8-interface.md) | Échap ne fait rien devant les cartes | Interface | certain |  | revérifié dans le code, à voir en jeu (fc763026) |
| [U87](unreal-aaa-2026-12-24-tour16/8-interface.md) | Temps restant de la vague et nom de la vague spéciale jamais affichés | Interface | certain |  | revérifié dans le code, à voir en jeu (423e821a) |
| [U88](unreal-aaa-2026-12-24-tour16/8-interface.md) | Portes de la vague suivante sans repère hors écran | Interface | certain |  | revérifié dans le code, à voir en jeu (423e821a) |
| [U89](unreal-aaa-2026-12-24-tour16/8-interface.md) | Lire l'étal du marchand n'arrête plus la partie | Interface | certain |  | revérifié dans le code, à voir en jeu (fc763026) |
| [U96](unreal-aaa-2026-12-24-tour16/8-interface.md) | Les crédits Unreal annoncent « Godot Engine » | Interface | certain |  | revérifié dans le code, à voir en jeu (fc763026) |
| [V04](unreal-aaa-2026-12-22/6-effets.md) | Brèche : grands croissants blancs lisses en anneaux concentriques | Effets | certain |  | revérifié dans le code, à voir en jeu (275b6f46) |
| [V05](unreal-aaa-2026-12-22/6-effets.md) | Le mode « atténuer les flashs » ne calme pas les coups | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [V06](unreal-aaa-2026-12-22/6-effets.md) | Budget de surcharge aveugle aux héros, au boss et aux objets | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [V07](unreal-aaa-2026-12-22/6-effets.md) | Les autres héros n'ont pas leur couleur à l'impact | Effets | certain |  | revérifié dans le code, à voir en jeu (5a08bca6) |
| [V12](unreal-aaa-2026-12-22/6-effets.md) | Annonces d'élite en ronde régulière | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [V13](unreal-aaa-2026-12-22/6-effets.md) | Coulée du fourneau : flammes séparées, aux couleurs de Sévère | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [V14](unreal-aaa-2026-12-22/6-effets.md) | Chocs de boss et de Tank trop faibles | Effets | probable |  | revérifié dans le code, à voir en jeu (5a08bca6) |
| [V15](unreal-aaa-2026-12-22/6-effets.md) (= E08) | Orbe : boule verte unie et lumière qui inonde le sol | Effets | certain |  | revérifié dans le code, à voir en jeu (366f2ed3) |
| [V17](unreal-aaa-2026-12-22/6-effets.md) | Plafond de particules sans priorité | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [V21](unreal-aaa-2026-12-22/6-effets.md) | Plafond incomplet | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [V22](unreal-aaa-2026-12-22/6-effets.md) | Mort de groupe : écran orange | Effets | certain |  | revérifié dans le code, à voir en jeu (cb6d3a06) |
| [V23](unreal-aaa-2026-12-22/6-effets.md) | Second souffle démesuré et doré | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [V27](unreal-aaa-2026-12-23-tour7/5-effets.md) | Étincelles et arcs avancent pendant le gel | Effets | certain |  | revérifié dans le code, à voir en jeu (5a08bca6) |
| [V28](unreal-aaa-2026-12-23-tour7/5-effets.md) | Un coup paré montre aussi une blessure | Effets | certain |  | revérifié dans le code, à voir en jeu (7e50dad6) |
| [V33](unreal-aaa-2026-12-23-tour7/5-effets.md) | Chaîne, crochet et aimant trop maigres | Effets | probable |  | revérifié dans le code, à voir en jeu (7e50dad6) |
| [V35](unreal-aaa-2026-12-23-tour7/5-effets.md) | Objets et Fantassin du même turquoise | Effets | certain |  | revérifié dans le code, à voir en jeu (7e50dad6) |
| [V36](unreal-aaa-2026-12-23-tour8/2-effets.md) | Flaque de la Mère-Crachat qui blesse là où le sol paraît propre | Effets | certain |  | revérifié dans le code, à voir en jeu (7e50dad6) |
| [V37](unreal-aaa-2026-12-23-tour8/2-effets.md) | Coup paré : flamme de Sévère, et un seul Tank retenu par image | Effets | certain |  | revérifié dans le code, à voir en jeu (7e50dad6) |
| [V41](unreal-aaa-2026-12-23-tour9/2-effets.md) | Faille du tutoriel : la déchirure rapetisse, pas ses pierres ni son rayon | Effets | certain |  | revérifié dans le code, à voir en jeu (366f2ed3) |
| [V42](unreal-aaa-2026-12-23-tour9/2-effets.md) | Orbe ennemie qui garde la même taille à l'écran de 13 à 7 m | Effets | certain |  | revérifié dans le code, à voir en jeu (366f2ed3) |
| [V61](unreal-aaa-2026-12-23-tour12/3-effets.md) | Ondes de feu de la Fonte du Recycleur devenues rouges | Effets | certain |  | revérifié dans le code, à voir en jeu (8379d02c) |
| [V62](unreal-aaa-2026-12-23-tour12/3-effets.md) | Les pierres du Tank s'effacent quand Brèche frappe | Effets | certain |  | revérifié dans le code, à voir en jeu (8379d02c) |
| [V68](unreal-aaa-2026-12-24-tour13/2-effets.md) | Effets d'objets devenus du bleu de la foudre | Effets | certain |  | revérifié dans le code, à voir en jeu (cb6d3a06) |
| [V69](unreal-aaa-2026-12-24-tour13/2-effets.md) | En foule, le coup du Tank disparaît sous les coups du héros | Effets | certain |  | revérifié dans le code, à voir en jeu (6c73acad) |
| [V72](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Coop, invité : éclat d'atterrissage du Volant avant son corps | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [V73](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Coop, invité : portes et portails de vague jamais ouverts | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [V74](unreal-aaa-2026-12-24-tour14/3-effets.md) | Coop : les effets des alliés ne cèdent pas la place au coup du Tank | Effets | certain |  | revérifié dans le code, à voir en jeu (8750e1af) |
| [V78](unreal-aaa-2026-12-24-tour15/1-effets.md) | Embrasement final des zones brûlé en blanc | Effets | certain |  | revérifié dans le code, à voir en jeu (eea1b265) |
| [V79](unreal-aaa-2026-12-24-tour15/2-cour.md) | Zones de danger : réglage de jour de Godot non porté | Effets | probable |  | revérifié dans le code, à voir en jeu (6c73acad) |
| [V81](unreal-aaa-2026-12-24-tour16/3-fantassin.md) | Fantassin : les dégâts de ses objets n'ont pas de chiffre | Effets | certain |  | revérifié dans le code, à voir en jeu (1a80db8c) |
| [V82](unreal-aaa-2026-12-24-tour16/3-fantassin.md) | Chiffres de dégâts sans couleur de type ni gris « réduit » | Effets | certain |  | revérifié dans le code, à voir en jeu (1a80db8c) |
| [V84](unreal-aaa-2026-12-24-tour16/5-deroule.md) | La marque d'arrivée ne dit plus quel ennemi vient | Effets | certain |  | revérifié dans le code, à voir en jeu (1a80db8c) |
| [V85](unreal-aaa-2026-12-24-tour16/6-objets.md) | Montée de niveau sans effet autour du héros | Effets | certain |  | revérifié dans le code, à voir en jeu (6dd1d793) |
| [V89](unreal-aaa-2026-12-24-tour16/10-coop.md) | L'impact d'un allié s'affiche avant son geste chez l'invité | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (c88091d4) |
| [V92](unreal-aaa-2026-12-24-tour16/23-effets-pr551.md) | De jour, une zone bleue se fond dans le sol bleuté | Effets | probable |  | revérifié dans le code, à voir en jeu (6c73acad) |
| [V97](unreal-aaa-2026-12-24-tour16/26-debordement-hors-ligne.md) | L'arrivée d'un envoi ne porte pas la couleur de l'envoyeur | PvP | certain |  | revérifié dans le code, à voir en jeu (6b9407b3) |

### P3 : détail

| N° | Défaut | Fil propriétaire | Certitude | Vérifié | État |
|---|---|---|---|---|---|
| [E107](unreal-aaa-2026-12-24-tour16/32-debordement-en-ligne-pr563.md) | Parties sans test | Réseau et coop | certain |  | partiel : paquets abîmés testés, le reste demande le moteur (d8315ef2) |
| [E108](unreal-aaa-2026-12-24-tour16/32-debordement-en-ligne-pr563.md) | Rembobinage un peu plus large que Godot | Réseau et coop | probable |  | décidé : écart gardé, 150 ms au plus (N-65) (d8315ef2) |
| [R31](unreal-aaa-2026-12-23-tour3/4-matieres.md) | Coût de 60 ennemis en maillage plein jamais mesuré | Modèles | probable |  | ouvert |
| [R46](unreal-aaa-2026-12-23-tour11/3-fonderie.md) | Kit hors LFS et fichiers générés non ignorés par git | Fonderie | certain |  | décidé : pas de LFS, le poids part avec la fusion finale en un seul commit (modèles du hub compris) (26aa987a) |
| [R87](unreal-aaa-2026-12-24-tour16/35-rempart-pr568.md) | Une des gemmes n'a pas de cadre visible | Modèles | certain |  | ouvert |
| [R88](unreal-aaa-2026-12-24-tour16/35-rempart-pr568.md) | Des bords d'arcade mordent l'arête extérieure | Modèles | certain |  | ouvert |
| [U51](unreal-aaa-2026-12-23-tour11/2-hub-forge.md) | Apostrophes droites et courbes mélangées | Hub et forge | certain |  | partiel : reste le Débordement (U110) (5c706152) |
| [B34](unreal-aaa-2026-12-24-tour16/4-boss.md) | Barre de l'Astrarique fermée trop discrète | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [B35](unreal-aaa-2026-12-24-tour16/4-boss.md) | Mort de l'Astrarique : le son de Faille qui se referme manque | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [B36](unreal-aaa-2026-12-24-tour16/4-boss.md) | Zones des boss sans limite de hauteur | Intégration | probable |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [C08](unreal-aaa-2026-12-22/2-combat.md) | Renvoi d'orbe plus exigeant | Intégration | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [C14](unreal-aaa-2026-12-22/2-combat.md) | L'image peut entrer dans un mur pendant une secousse | Héros (caméra, entrées) | probable |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C15](unreal-aaa-2026-12-22/2-combat.md) | Saut de caméra à la relève | Héros (caméra, entrées) | probable |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C23](unreal-aaa-2026-12-23-tour3/2-fantassin.md) | La charge de l'Estoc ne se voit pas pendant 0,3 s | Intégration | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C25](unreal-aaa-2026-12-23-tour3/2-fantassin.md) | Boss figé sur la fin de son cri d'entrée | Intégration | probable |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C33](unreal-aaa-2026-12-23-tour5/2-camera.md) | Victoire pendant une relève : poses superposées | Intégration | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C34](unreal-aaa-2026-12-23-tour5/2-camera.md) | Le boss lit mal le sens des esquives | Intégration | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [C38](unreal-aaa-2026-12-23-tour6/1-integration.md) | Entrée de boss couverte par le plan du héros | Intégration | probable |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [C40](unreal-aaa-2026-12-23-tour6/1-integration.md) | Pilote de contrôle : maintien perdu au départ | Intégration | certain |  | revérifié dans le code, à voir en jeu (240329bd) |
| [C41](unreal-aaa-2026-12-23-tour6/1-integration.md) | Partie courte sans verrou de touche ni réglage d'aide | Intégration | certain |  | revérifié dans le code, à voir en jeu (240329bd) |
| [C42](unreal-aaa-2026-12-23-tour6/1-integration.md) | Effets du Fantassin trop blancs, ruban à facettes | Intégration | probable |  | revérifié dans le code, à voir en jeu (1d25f7cd) |
| [C44](unreal-aaa-2026-12-23-tour6/3-reglages-sauvegarde.md) | Certaines touches ne changent pas l'affichage clavier ou manette | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (7b118dec) |
| [C45](unreal-aaa-2026-12-23-tour7/4-touches.md) | Un sens de stick sur un bouton retire l'analogique aux autres | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (7b118dec) |
| [C47](unreal-aaa-2026-12-23-tour9/1-reprise.md) | Dans les menus, un frôlement de souris remet les touches clavier | Sauvegarde et réglages | probable |  | revérifié dans le code, à voir en jeu (48262e1e) |
| [C48](unreal-aaa-2026-12-23-tour10/1-coop.md) | AltGr avalé sur AZERTY dans la saisie de l'adresse | Interface | probable |  | revérifié dans le code, à voir en jeu (f06c3b22) |
| [C53](unreal-aaa-2026-12-24-tour16/3-fantassin.md) | La caméra de combat de boss recule dès l'entrée du boss | Intégration | probable |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [C54](unreal-aaa-2026-12-24-tour16/3-fantassin.md) | Sortie de percée qui dépend des bonus de vitesse | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [C55](unreal-aaa-2026-12-24-tour16/3-fantassin.md) | Dash sans direction pendant un demi-tour | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [E103](unreal-aaa-2026-12-24-tour16/27-coop-pr546.md) | Recul des ennemis trop faible sous les coups de Sévère et de Brèche alliés | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (423e821a) |
| [E105](unreal-aaa-2026-12-24-tour16/30-hub-forge-pr560.md) | Candélabres et rondache traversables | Hub et forge | certain |  | revérifié dans le code, à voir en jeu (d5127905) |
| [E106](unreal-aaa-2026-12-24-tour16/31-debordement-pr562.md) | Un monstre sorti par le côté n'est jamais ramené | PvP | probable |  | revérifié dans le code, à voir en jeu (bc61bd0b) |
| [E22](unreal-aaa-2026-12-23-tour3/5-partie.md) | Son d'arrivée du héros perdu sous le voile | Déroulé de partie | probable |  | revérifié dans le code, à voir en jeu (67419382) |
| [E23](unreal-aaa-2026-12-23-tour3/5-partie.md) | Partie courte : Rejouer sans voile | Intégration | certain |  | revérifié dans le code, à voir en jeu (0ea4a6a3) |
| [E28](unreal-aaa-2026-12-23-tour5/4-ennemis.md) | Nom de l'Élite Volant caché par ses ailes | Élites et vagues | probable |  | revérifié dans le code, à voir en jeu (402fba7a) |
| [E29](unreal-aaa-2026-12-23-tour5/4-ennemis.md) | Les aperçus des annonces n'ont pas les valeurs du jeu | Élites et vagues | certain |  | revérifié dans le code, à voir en jeu (1d25f7cd) |
| [E34](unreal-aaa-2026-12-23-tour6/3-reglages-sauvegarde.md) | Profil en lecture seule : l'alerte n'est dite qu'une fois | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (7b118dec) |
| [E35](unreal-aaa-2026-12-23-tour6/3-reglages-sauvegarde.md) | Réglages perdus après deux pannes de suite | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (7b118dec) |
| [E36](unreal-aaa-2026-12-23-tour7/3-ennemis.md) | L'outil d'aperçu des ennemis ne se construit plus | Élites et vagues | certain |  | revérifié dans le code, à voir en jeu (1d25f7cd) |
| [E41](unreal-aaa-2026-12-23-tour9/1-reprise.md) | Partie d'une ancienne version : l'accueil l'annonce trop tard et compte un abandon | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (48262e1e) |
| [E47](unreal-aaa-2026-12-23-tour11/1-modeles.md) | Fissures du coffre identiques en miroir et trop fines | Modèles | certain |  | revérifié dans le code, à voir en jeu (bff4818e) |
| [E49](unreal-aaa-2026-12-23-tour11/2-hub-forge.md) | Rang de forge posé avant le paiement | Hub et forge | certain |  | revérifié dans le code, à voir en jeu (5c706152) |
| [E50](unreal-aaa-2026-12-23-tour11/2-hub-forge.md) | Commande bs.Forge riche présente dans la version finale | Hub et forge | probable |  | revérifié dans le code, à voir en jeu (5c706152) |
| [E60](unreal-aaa-2026-12-23-tour11/4-pvp.md) | Crédit de K.O. donné sur un coup fatal de monstre | PvP | probable |  | revérifié dans le code, à voir en jeu (d641e8c0) |
| [E61](unreal-aaa-2026-12-23-tour12/1-fonderie-modeles.md) | L'épave du convoi n'arrête pas le héros | Modèles | certain |  | revérifié dans le code, à voir en jeu (abed6dbd) |
| [E67](unreal-aaa-2026-12-24-tour14/2-coop-regles.md) | Coop : se couper exprès rend intouchable, sans limite | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [E68](unreal-aaa-2026-12-24-tour14/2-coop-regles.md) | Coop : aucun test de la protection au retour | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [E72](unreal-aaa-2026-12-24-tour15/3-coop.md) | Coop, invité Brèche : garde parfaite trop facile | Réseau et coop | probable |  | revérifié dans le code, à voir en jeu (5a40b65c) |
| [E82](unreal-aaa-2026-12-24-tour16/1-ennemis.md) | XP des Élites arrondie dans un autre ordre | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [E83](unreal-aaa-2026-12-24-tour16/1-ennemis.md) | Une lumière par orbe, sans plafond | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [E84](unreal-aaa-2026-12-24-tour16/1-ennemis.md) | Le bond du Faucheur frappe plusieurs héros | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [E85](unreal-aaa-2026-12-24-tour16/1-ennemis.md) | Les morts sans héros ne comptent plus | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [E87](unreal-aaa-2026-12-24-tour16/5-deroule.md) | Retour possible dans l'acide de Mère-Crachat | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [E88](unreal-aaa-2026-12-24-tour16/5-deroule.md) | Marchand : or perdu sur un objet déjà au maximum | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [E89](unreal-aaa-2026-12-24-tour16/9-son-effets.md) | Fin de vague par un allié ressentie comme la sienne | Intégration | certain |  | revérifié dans le code, à voir en jeu (423e821a) |
| [E94](unreal-aaa-2026-12-24-tour16/13-coop-godot.md) | Moins d'or pendant l'absence d'un joueur | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (c88091d4) |
| [E98](unreal-aaa-2026-12-24-tour16/17-integration-boss-partie.md) | Fin de vague en coop : l'invité ne sent pas son propre dernier coup | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (423e821a) |
| [E99](unreal-aaa-2026-12-24-tour16/17-integration-boss-partie.md) | Version du protocole non changée | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (c88091d4) |
| [H13](unreal-aaa-2026-12-22/3-heros.md) | Charge peu entretenue | Demain-9 | certain |  | revérifié dans le code, à voir en jeu (2315a0c2) |
| [H17](unreal-aaa-2026-12-22/3-heros.md) | Charge du Mur d'acier sans pulsation régulière | Brèche | certain |  | revérifié dans le code, à voir en jeu (86bcd8ee) |
| [H21](unreal-aaa-2026-12-23/1-severe.md) | Partie finie clic tenu : l'Éventail part tout seul | Sévère | certain |  | revérifié dans le code, à voir en jeu (f13e75e4) |
| [H22](unreal-aaa-2026-12-23/1-severe.md) | Sans matériau lumineux, Sceau et éclats deviennent invisibles | Sévère | probable |  | revérifié dans le code, à voir en jeu (f13e75e4) |
| [H26](unreal-aaa-2026-12-23-tour3/1-severe.md) | Le corps de Sévère cache le départ des éclats | Sévère | certain |  | revérifié dans le code, à voir en jeu (02487bd7) |
| [H27](unreal-aaa-2026-12-23-tour3/1-severe.md) | Un ultime en préparation part encore après la fin de partie | Sévère | probable |  | revérifié dans le code, à voir en jeu (02487bd7) |
| [H31](unreal-aaa-2026-12-23-tour3/3-demain9.md) | Même largeur affichée pour la percée et l'Élan | Demain-9 | certain |  | revérifié dans le code, à voir en jeu (300ccf4a) |
| [H32](unreal-aaa-2026-12-23-tour3/3-demain9.md) | L'écho de l'Élan ne suit pas la nouvelle lance | Demain-9 | certain |  | revérifié dans le code, à voir en jeu (300ccf4a) |
| [H34](unreal-aaa-2026-12-23-tour3/6-breche.md) | Rien ne montre que la charge de Brèche est prête | Brèche | certain |  | revérifié dans le code, à voir en jeu (64ae101c) |
| [H36](unreal-aaa-2026-12-23-tour3/6-breche.md) | Planches de Brèche non prises depuis la caméra de jeu | Brèche | certain |  | revérifié, planches regardées (64ae101c) |
| [H40](unreal-aaa-2026-12-23-tour4/1-severe.md) | Aucun geste de la main ne lance l'Éventail | Sévère | certain |  | revérifié dans le code, à voir en jeu (dede0d77) |
| [H44](unreal-aaa-2026-12-23-tour4/2-demain9.md) | Éclats de l'écho au bout du trajet, pas sur la cible | Demain-9 | certain |  | revérifié dans le code, à voir en jeu (39f5b1b3) |
| [H45](unreal-aaa-2026-12-23-tour4/2-demain9.md) | La lance de l'Élan couvre l'ennemi au contact | Demain-9 | probable |  | revérifié dans le code, à voir en jeu (39f5b1b3) |
| [H61](unreal-aaa-2026-12-23-tour11/4-pvp.md) | Coup sans effet sur un héros à plus de 14 m | PvP | probable |  | revérifié dans le code, à voir en jeu (d641e8c0) |
| [H65](unreal-aaa-2026-12-24-tour16/31-debordement-pr562.md) | Un bouclier d'objet remplit quand même l'ultime | PvP | certain |  | revérifié dans le code, à voir en jeu (bc61bd0b) |
| [R12](unreal-aaa-2026-12-22/1-rendu.md) | Lointain et piliers simplifiés | Fonderie | certain |  | revérifié dans le code, à voir en jeu (aa729757) |
| [R21](unreal-aaa-2026-12-22/1-rendu.md) | Facettes visibles de près sur Tireur et Tank | Modèles | certain |  | revérifié dans le code, à voir en jeu (d8d5c918) |
| [R32](unreal-aaa-2026-12-23-tour3/4-matieres.md) | Contrôle automatique du liseré trop optimiste | Modèles | certain |  | revérifié, contrôle relancé (0e09c2ef) |
| [R33](unreal-aaa-2026-12-23-tour3/2-fantassin.md) | Clip de course non contrôlé à l'import | Modèles | certain |  | revérifié dans le code, à voir en jeu (0e09c2ef) |
| [R34](unreal-aaa-2026-12-23-tour5/1-radome.md) | Traînée blanc-violet de la flaque du Radôme | Radôme | probable |  | revérifié sur l'aperçu, reste une lueur pâle à voir en jeu (102db378) |
| [R47](unreal-aaa-2026-12-23-tour11/3-fonderie.md) | Teintes saumon et rouge orangé près des feux | Fonderie | certain |  | revérifié dans le code, à voir en jeu (720433a8) |
| [R48](unreal-aaa-2026-12-23-tour11/3-fonderie.md) | Textes en retard sur les valeurs | Fonderie | certain |  | revérifié dans le code, à voir en jeu (287945f9) |
| [R51](unreal-aaa-2026-12-24-tour15/4-fonderie.md) | Débordement : réglages du nouveau décor même sans lui | Fonderie | certain |  | revérifié dans le code, à voir en jeu (578bbe3d) |
| [R52](unreal-aaa-2026-12-24-tour15/4-fonderie.md) | Fonderie : verrières comme du carrelage | Fonderie | certain |  | revérifié dans le code, à voir en jeu (287945f9) |
| [R63](unreal-aaa-2026-12-24-tour15/2-cour.md) | Cour de jour : croissant éteint | Cour des Astres | certain |  | revérifié dans le code, à voir en jeu (6446d110) |
| [R64](unreal-aaa-2026-12-24-tour15/2-cour.md) | Observatoire : horizon vide au sud | Cour des Astres | certain |  | revérifié dans le code, à voir en jeu (6446d110) |
| [R67](unreal-aaa-2026-12-24-tour16/7-arenes.md) | Fonderie : pas de dalle gravée aux points de porte | Fonderie | certain |  | revérifié dans le code, à voir en jeu (720433a8) |
| [R68](unreal-aaa-2026-12-24-tour16/7-arenes.md) | Radôme en solo : départ décalé de 2,5 m | Radôme | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [R74](unreal-aaa-2026-12-24-tour16/15-cour-pr545.md) | Observatoire : socles des tours en boîtes nues | Cour des Astres | certain |  | revérifié dans le code, à voir en jeu (1c2fd908) |
| [R79](unreal-aaa-2026-12-24-tour16/30-hub-forge-pr560.md) | Cœur de l'étoile de la stèle éteint | Hub et forge | certain |  | revérifié dans le code, à voir en jeu (d5127905) |
| [R80](unreal-aaa-2026-12-24-tour16/30-hub-forge-pr560.md) | L'arme achetée est plus belle que l'arme portée | Modèles | certain |  | revérifié dans le code, à voir en jeu (aa745cad) |
| [R81](unreal-aaa-2026-12-24-tour16/33-tete-assemblee-45dfd5d3.md) | L'effet d'écran de l'ultime de Sévère n'est pas préparé | Intégration | certain |  | revérifié dans le code, à voir en jeu (3a4e0538) |
| [R82](unreal-aaa-2026-12-24-tour16/33-tete-assemblee-45dfd5d3.md) | La préparation peut être cachée par un mur | Intégration | probable |  | revérifié dans le code, à voir en jeu (3a4e0538) |
| [R85](unreal-aaa-2026-12-24-tour16/34-armes-portees-pr566.md) | La gemme est un aplat violet | Modèles | certain |  | revérifié dans le code, à voir en jeu (aa745cad) |
| [S11](unreal-aaa-2026-12-22/7-sons.md) | Portail de Faille sans bourdonnement | Son | certain |  | revérifié dans le code, à voir en jeu (e021979f) |
| [S18](unreal-aaa-2026-12-23/3-sons.md) | La présence des boss monte trop peu quand ils marchent | Son | certain |  | revérifié dans le code, à voir en jeu (33417912) |
| [S19](unreal-aaa-2026-12-23/3-sons.md) | Le boss gronde et crie encore sur l'écran de défaite | Son | probable |  | revérifié dans le code, à voir en jeu (886bfaeb) |
| [S20](unreal-aaa-2026-12-23/3-sons.md) | Pas d'écho si la Fonderie est posée dans une carte sans arène | Son | certain |  | revérifié dans le code, à voir en jeu (33417912) |
| [S21](unreal-aaa-2026-12-23/3-sons.md) | Genou du limiteur de sortie laissé à sa valeur par défaut | Son | probable |  | revérifié dans le code, à voir en jeu (33417912) |
| [S26](unreal-aaa-2026-12-23-tour6/2-sons.md) | Refus en partie : même son que la validation, mauvais bus | Son | certain |  | revérifié dans le code, à voir en jeu (886bfaeb) |
| [S27](unreal-aaa-2026-12-23-tour6/2-sons.md) | Le hub garde l'ambiance et l'écho de la Fonderie | Son | probable |  | revérifié dans le code, à voir en jeu (886bfaeb) |
| [S28](unreal-aaa-2026-12-23-tour6/2-sons.md) | Orbes renvoyées par Fantassin ou Demain-9 : un seul son, aux pieds du héros | Son | certain |  | revérifié dans le code, à voir en jeu (2678c834) |
| [S29](unreal-aaa-2026-12-23-tour6/2-sons.md) | La notice du son contredit le code | Son | certain |  | revérifié dans le code, à voir en jeu (886bfaeb) |
| [S32](unreal-aaa-2026-12-23-tour8/1-sons.md) | Secousses des ennemis et des objets qui ne s'additionnent plus | Son | certain |  | revérifié dans le code, à voir en jeu (2678c834) |
| [S33](unreal-aaa-2026-12-23-tour8/1-sons.md) | Ambiance de la forge à l'accueil | Intégration | certain |  | revérifié dans le code, à voir en jeu (c30f8971) |
| [S35](unreal-aaa-2026-12-23-tour8/1-sons.md) | Relance demandée trop tôt : aucun son | Son | certain |  | revérifié dans le code, à voir en jeu (2678c834) |
| [S36](unreal-aaa-2026-12-23-tour8/1-sons.md) | Mort du Soigneur, prise 2 écrêtée | Son | certain |  | revérifié dans le code, à voir en jeu (2678c834) |
| [S37](unreal-aaa-2026-12-23-tour8/1-sons.md) | Le soin passe devant des annonces d'attaque | Son | probable |  | revérifié dans le code, à voir en jeu (2678c834) |
| [S44](unreal-aaa-2026-12-24-tour16/9-son-effets.md) | Impacts plafonnés à trois par image | Intégration | certain |  | revérifié dans le code, à voir en jeu (bbbc8a78) |
| [S46](unreal-aaa-2026-12-24-tour16/26-debordement-hors-ligne.md) | Le cadeau ouvert joue d'autres sons | PvP | certain |  | revérifié dans le code, à voir en jeu (6b9407b3) |
| [S51](unreal-aaa-2026-12-24-tour16/33-tete-assemblee-45dfd5d3.md) | Aucune marge autour des seuils | Intégration | certain |  | revérifié dans le code, à voir en jeu (3a4e0538) |
| [T06](unreal-aaa-2026-12-23-tour7/2-tutoriel.md) | Deux modes portent le même nom | Tutoriel | certain |  | revérifié dans le code, à voir en jeu (32cdb996) |
| [T07](unreal-aaa-2026-12-23-tour7/2-tutoriel.md) | Phrase maladroite sur la Faille | Tutoriel | certain |  | revérifié dans le code, à voir en jeu (0b2bb173) |
| [T09](unreal-aaa-2026-12-23-tour7/2-tutoriel.md) | Refuser sonne comme choisir un héros | Tutoriel | certain |  | revérifié dans le code, à voir en jeu (0b2bb173) |
| [T10](unreal-aaa-2026-12-23-tour7/2-tutoriel.md) | « DPS » non expliqué | Tutoriel | certain |  | revérifié dans le code, à voir en jeu (0b2bb173) |
| [T12](unreal-aaa-2026-12-24-tour16/7-arenes.md) | Entraînement : les épaves du Recycleur ne sont pas là dès le début | Tutoriel et entraînement | certain |  | revérifié dans le code, à voir en jeu (9539df88) |
| [T13](unreal-aaa-2026-12-24-tour16/7-arenes.md) | Tutoriel : le mannequin ne nomme pas les enchaînements | Tutoriel et entraînement | certain |  | revérifié dans le code, à voir en jeu (9539df88) |
| [U03](unreal-aaa-2026-12-22/8-interface.md) | Derniers crans de réglage du HUD sans effet | Interface | certain |  | revérifié dans le code, à voir en jeu (27d5b90f) |
| [U07](unreal-aaa-2026-12-22/8-interface.md) | Aide clavier au premier affichage à la manette | Interface | probable |  | revérifié dans le code, à voir en jeu (27d5b90f) |
| [U100](unreal-aaa-2026-12-24-tour16/18-interface-pr550.md) | Vague de Faille sans nom pendant la vague | Interface | certain |  | revérifié dans le code, à voir en jeu (42e8011c) |
| [U102](unreal-aaa-2026-12-24-tour16/18-interface-pr550.md) | Fiche : l'usage des ressources disparaît en bloc en fin de partie, en 16:9 aussi | Interface | certain |  | revérifié dans le code, à voir en jeu (42e8011c) |
| [U103](unreal-aaa-2026-12-24-tour16/18-interface-pr550.md) | Repère de porte posé sur le fil des objets ramassés | Interface | certain |  | revérifié dans le code, à voir en jeu (42e8011c) |
| [U104](unreal-aaa-2026-12-24-tour16/18-interface-pr550.md) | Carte visée de l'étal délavée | Interface | certain |  | revérifié dans le code, à voir en jeu (42e8011c) |
| [U107](unreal-aaa-2026-12-24-tour16/25-debordement-forge-pr555.md) | Touches du héros confisquées par la forge | PvP | certain |  | revérifié dans le code, à voir en jeu (6b9407b3) |
| [U108](unreal-aaa-2026-12-24-tour16/29-coop-invite-pr559.md) | Titre faux sur les cartes après un choix refusé | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (fbac48f6) |
| [U109](unreal-aaa-2026-12-24-tour16/30-hub-forge-pr560.md) | Le nom du guide disparaît quand on s'en approche | Hub et forge | certain |  | revérifié dans le code, à voir en jeu (d5127905) |
| [U110](unreal-aaa-2026-12-24-tour16/30-hub-forge-pr560.md) | Apostrophe droite dans la forge du Débordement | PvP | probable |  | revérifié dans le code, à voir en jeu (d5127905) |
| [U112](unreal-aaa-2026-12-24-tour16/31-debordement-pr562.md) | Entrée réglée sur le héros commande un envoi | PvP | certain |  | revérifié dans le code, à voir en jeu (bc61bd0b) |
| [U14](unreal-aaa-2026-12-22/8-interface.md) | Options peu engageantes | Interface | certain |  | revérifié dans le code, à voir en jeu (27d5b90f) |
| [U26](unreal-aaa-2026-12-23-tour5/3-interface.md) | 4:3 avec HUD à 125 % : les objets couvrent la case Dash | Interface | certain |  | revérifié dans le code, à voir en jeu (be1c2425) |
| [U27](unreal-aaa-2026-12-23-tour5/3-interface.md) | HUD à 75 % : textes trop petits | Interface | certain |  | revérifié dans le code, à voir en jeu (be1c2425) |
| [U29](unreal-aaa-2026-12-23-tour6/3-reglages-sauvegarde.md) | Boutons « View » et « Menu » en anglais | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (7b118dec) |
| [U31](unreal-aaa-2026-12-23-tour6/3-reglages-sauvegarde.md) | Page Commandes incomplète | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (7b118dec) |
| [U33](unreal-aaa-2026-12-23-tour9/1-reprise.md) | L'accueil en dit peu sur la partie à reprendre | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (48262e1e) |
| [U41](unreal-aaa-2026-12-23-tour10/1-coop.md) | L'avis du salon reste affiché trop longtemps | Interface | certain |  | revérifié dans le code, à voir en jeu (f06c3b22) |
| [U44](unreal-aaa-2026-12-23-tour10/1-coop.md) | Aucun aperçu ne montre une case de touche vidée | Interface | certain |  | revérifié dans le code, à voir en jeu (f06c3b22) |
| [U49](unreal-aaa-2026-12-23-tour11/2-hub-forge.md) | Texte moins lisible pendant le déblocage d'une mutation | Hub et forge | certain |  | revérifié dans le code, à voir en jeu (5c706152) |
| [U50](unreal-aaa-2026-12-23-tour11/2-hub-forge.md) | Icônes de renfort empruntées ou ambiguës | Hub et forge | certain |  | revérifié dans le code, à voir en jeu (5c706152) |
| [U52](unreal-aaa-2026-12-23-tour11/2-hub-forge.md) | matin.ps1 ne signale pas l'échec des matières du hub | Hub et forge | certain |  | revérifié dans le code, à voir en jeu (5c706152) |
| [U63](unreal-aaa-2026-12-23-tour11/4-pvp.md) | Lancement PvP impossible sans explication | PvP | certain |  | revérifié dans le code, à voir en jeu (3478fe53) |
| [U65](unreal-aaa-2026-12-23-tour11/4-pvp.md) | Annonces PvP : « notre » et « votre » mélangés | PvP | certain |  | revérifié dans le code, à voir en jeu (d641e8c0) |
| [U71](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Coop, invité : série sans barre de temps, option du viseur ignorée | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [U72](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Vouvoiement au milieu du tutoiement (K.O., écran de fin) | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [U73](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Deux cartes portent le même nom, Cour des Astres | Interface | certain |  | revérifié dans le code, à voir en jeu (287945f9) |
| [U74](unreal-aaa-2026-12-24-tour14/1-coop-joueur.md) | Départ de l'hôte titré Connexion perdue | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (4231c867) |
| [U79](unreal-aaa-2026-12-24-tour16/6-objets.md) | Réserve d'offres : la récompense de boss ne passe pas toujours en premier | Intégration | certain |  | revérifié dans le code, à voir en jeu (423e821a) |
| [U90](unreal-aaa-2026-12-24-tour16/8-interface.md) | Relances restantes invisibles hors des cartes | Interface | certain |  | revérifié dans le code, à voir en jeu (fc763026) |
| [U91](unreal-aaa-2026-12-24-tour16/8-interface.md) | Offre de boss confondue avec une offre de niveau | Interface | certain |  | revérifié dans le code, à voir en jeu (fc763026) |
| [U92](unreal-aaa-2026-12-24-tour16/8-interface.md) | Barre de compétences encore visible au K.O. | Interface | certain |  | revérifié dans le code, à voir en jeu (423e821a) |
| [U93](unreal-aaa-2026-12-24-tour16/8-interface.md) | Étal : remise et rareté non écrites | Interface | certain |  | revérifié dans le code, à voir en jeu (423e821a) |
| [U94](unreal-aaa-2026-12-24-tour16/8-interface.md) | Fiche du héros : plafond et usage des ressources absents | Interface | certain |  | revérifié dans le code, à voir en jeu (42e8011c) |
| [U95](unreal-aaa-2026-12-24-tour16/8-interface.md) | Données d'équilibrage abîmées : pas d'avis à l'accueil | Interface | probable |  | revérifié dans le code, à voir en jeu (fc763026) |
| [U97](unreal-aaa-2026-12-24-tour16/9-son-effets.md) | Barres de vie ennemies par-dessus le héros | Interface | certain |  | revérifié dans le code, à voir en jeu (42e8011c) |
| [U98](unreal-aaa-2026-12-24-tour16/14-records-pr549.md) | La barre de Maîtrise ne correspond pas à son chiffre | Sauvegarde et réglages | certain |  | revérifié dans le code, à voir en jeu (45dfd5d3) |
| [U99](unreal-aaa-2026-12-24-tour16/17-integration-boss-partie.md) | Réserve d'offres de l'invité : le niveau passe avant le boss, et le titre peut mentir | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (423e821a) |
| [V08](unreal-aaa-2026-12-22/6-effets.md) | Critique non adouci | Effets | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [V24](unreal-aaa-2026-12-22/6-effets.md) | États tenus qui battent | Effets | probable |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [V25](unreal-aaa-2026-12-23-tour7/1-boss-integration.md) | Flaque de la Mère-Crachat posée d'un coup | Intégration | certain |  | revérifié dans le code, à voir en jeu (32a9c4a0) |
| [V29](unreal-aaa-2026-12-23-tour7/5-effets.md) | Anciens et nouveaux effets en double sur un coup et une mort | Effets | probable |  | revérifié dans le code, à voir en jeu (7e50dad6) |
| [V31](unreal-aaa-2026-12-23-tour7/5-effets.md) | Dégâts continus : clignotement plus rapide que prévu | Effets | certain |  | revérifié dans le code, à voir en jeu (5a08bca6) |
| [V32](unreal-aaa-2026-12-23-tour7/5-effets.md) | Matériau de zone absent : rechargement à chaque image | Effets | certain |  | revérifié dans le code, à voir en jeu (5a08bca6) |
| [V34](unreal-aaa-2026-12-23-tour7/5-effets.md) | L'Astrarique sans effets neufs | Effets | probable |  | revérifié dans le code, à voir en jeu (5a08bca6) |
| [V38](unreal-aaa-2026-12-23-tour8/2-effets.md) | Remparts de Brèche qui gonflent à la ruée et à l'atterrissage | Effets | certain |  | revérifié dans le code, à voir en jeu (7e50dad6) |
| [V39](unreal-aaa-2026-12-23-tour8/2-effets.md) | Filets de l'aimant du Recycleur blancs | Effets | certain |  | revérifié dans le code, à voir en jeu (7e50dad6) |
| [V43](unreal-aaa-2026-12-23-tour9/2-effets.md) | Lumière d'un coup d'objet à la couleur du héros | Effets | certain |  | revérifié dans le code, à voir en jeu (275b6f46) |
| [V44](unreal-aaa-2026-12-23-tour9/2-effets.md) | L'arme pâlit trop près des longs couloirs, jamais près du cône du Tank | Effets | probable |  | revérifié dans le code, à voir en jeu (275b6f46) |
| [V45](unreal-aaa-2026-12-23-tour9/2-effets.md) | Chocs physiques des boss en orange, couleur du feu | Effets | probable |  | revérifié dans le code, à voir en jeu (275b6f46) |
| [V46](unreal-aaa-2026-12-23-tour9/2-effets.md) | Planche de la Faille sans les pierres, le rayon ni la lumière | Effets | certain |  | revérifié dans le code, à voir en jeu (275b6f46) |
| [V47](unreal-aaa-2026-12-23-tour9/2-effets.md) | Traînée de fonte du Recycleur : bord dessiné jusqu'à 28 % plus étroit que sa largeur | Effets | probable |  | revérifié dans le code, à voir en jeu (275b6f46) |
| [V60](unreal-aaa-2026-12-23-tour11/4-pvp.md) | Arrivée du mini-boss envoyé orange comme du feu | PvP | probable |  | revérifié dans le code, à voir en jeu (d641e8c0) |
| [V64](unreal-aaa-2026-12-23-tour12/3-effets.md) | Limaille de l'aimant rose pâle au lieu d'acier | Effets | probable |  | revérifié dans le code, à voir en jeu (08724320) |
| [V65](unreal-aaa-2026-12-23-tour12/3-effets.md) | Pierres et éclats hors de la zone qui touche | Effets | certain |  | revérifié dans le code, à voir en jeu (08724320) |
| [V66](unreal-aaa-2026-12-23-tour12/3-effets.md) | Souffle des zones sans l'option photosensible | Effets | probable |  | revérifié dans le code, à voir en jeu (08724320) |
| [V67](unreal-aaa-2026-12-23-tour12/3-effets.md) | Commentaires et réglages d'effets périmés | Effets | certain |  | revérifié dans le code, à voir en jeu (08724320) |
| [V70](unreal-aaa-2026-12-24-tour13/2-effets.md) | Baisse en foule trop forte, appliquée aussi aux ennemis | Effets | certain |  | revérifié dans le code, à voir en jeu (cb6d3a06) |
| [V71](unreal-aaa-2026-12-24-tour13/2-effets.md) | Pierres allégées qui changent d'un coup | Effets | probable |  | revérifié dans le code, à voir en jeu (cb6d3a06) |
| [V75](unreal-aaa-2026-12-24-tour14/3-effets.md) | Signaux de charge de Sévère et du Fantassin encore affaiblis | Effets | certain |  | revérifié dans le code, à voir en jeu (8750e1af) |
| [V76](unreal-aaa-2026-12-24-tour14/3-effets.md) | Jet du Fissureur, soin ennemi et Volant baissés comme un coup du héros | Effets | certain |  | revérifié dans le code, à voir en jeu (8750e1af) |
| [V80](unreal-aaa-2026-12-24-tour15/5-pvp.md) | Débordement : restes d'attaque du Contremaître à l'écran de fin | PvP | probable |  | revérifié dans le code, à voir en jeu (578bbe3d) |
| [V83](unreal-aaa-2026-12-24-tour16/3-fantassin.md) | Le corps du héros ne s'éclaire plus quand il est touché | Effets | certain |  | revérifié dans le code, à voir en jeu (1a80db8c) |
| [V86](unreal-aaa-2026-12-24-tour16/9-son-effets.md) | Chiffres de dégâts posés sur le héros et entre eux | Effets | certain |  | revérifié dans le code, à voir en jeu (6dd1d793) |
| [V87](unreal-aaa-2026-12-24-tour16/9-son-effets.md) | Effets secondaires réduits plus tôt | Effets | certain |  | revérifié dans le code, à voir en jeu (6dd1d793) |
| [V88](unreal-aaa-2026-12-24-tour16/9-son-effets.md) | Mort d'Élite sans ampleur propre | Effets | certain |  | revérifié dans le code, à voir en jeu (6dd1d793) |
| [V90](unreal-aaa-2026-12-24-tour16/10-coop.md) | Les effets d'objets d'un allié manquent chez l'invité | Réseau et coop | certain |  | revérifié dans le code, à voir en jeu (c88091d4) |
| [V91](unreal-aaa-2026-12-24-tour16/17-integration-boss-partie.md) | Mort de boss : vague en taches et or trop mince | Effets | probable |  | revérifié dans le code, à voir en jeu (8239523d) |
| [V93](unreal-aaa-2026-12-24-tour16/23-effets-pr551.md) | Un chiffre qui grossit recouvre son voisin | Effets | certain |  | revérifié dans le code, à voir en jeu (6c73acad) |
| [V94](unreal-aaa-2026-12-24-tour16/23-effets-pr551.md) | Le tri des effets en surcharge ne se déclenche presque plus | Effets | probable |  | revérifié dans le code, à voir en jeu (6c73acad) |
| [V95](unreal-aaa-2026-12-24-tour16/23-effets-pr551.md) | Plusieurs niveaux d'un coup : le même effet empilé brûle en blanc | Effets | certain |  | revérifié dans le code, à voir en jeu (6c73acad) |
| [V96](unreal-aaa-2026-12-24-tour16/23-effets-pr551.md) | En coop, l'invité ne voit pas ses alliés monter de niveau | Effets | certain |  | revérifié dans le code, à voir en jeu (423e821a) |
| [V98](unreal-aaa-2026-12-24-tour16/28-effets-pr556.md) | De jour, le violet glisse vers le bleu | Effets | certain |  | revérifié dans le code, à voir en jeu (7be0d125) |
| [V99](unreal-aaa-2026-12-24-tour16/28-effets-pr556.md) | En mêlée serrée, un chiffre peut se lire sur la mauvaise cible | Effets | probable |  | revérifié dans le code, à voir en jeu (7be0d125) |

## Notes de vérification

- **E13** : la recherche confirme que le filet de la partie complète ne teste que la position au sol et qu'aucune hauteur mortelle n'est réglée dans le
  dépôt. Qu'un ennemi traverse vraiment le sol n'est pas établi. La correction est petite, donc à faire sans attendre.
- **S08** : couches ajoutées le 2026-12-24, au-delà de Godot ; montée continue réglée (S48 à S51), écoute sur le PC (P61).
- **R22** : le critère de teinte du Pétard est abandonné, la lumière froide l'empêche à elle seule. Seule compte la part du liseré, moins de 25 %. Risque inverse à regarder au retour du PC : le liseré avait été ajouté parce que
  les ennemis étaient noirs sur des arcades noires ; à 0,08 leur silhouette dépend maintenant de la lumière de l'arène (R01 à R08).
- **C16** (tour 1) : les captures du matin montrent les animateurs allumés, le jeu normal les a éteints. Les images flattent donc le jeu réel.

## Au retour du PC

Ordre de passage détaillé : [a-juger-sur-pc.md](a-juger-sur-pc.md).

1. `matin.ps1 -Retour`, en y ajoutant un passage Radôme (R13).
2. Une partie complète par héros jusqu'au boss, animateurs allumés, avec images aux mêmes instants que le 22/12.
3. Écoute d'une vague pleine et des quatre boss.
4. Nouveau tour de relecteurs neufs sur ces images, puis comparaison avec Godot au même cadrage.
