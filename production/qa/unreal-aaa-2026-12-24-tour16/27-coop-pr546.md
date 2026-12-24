# Relecture de la PR 546 : coop à la tête c88091d4

Tête c88091d4, base e021979f, première relecture à 5a40b65c. Lecture du code des deux côtés (hôte et invité) et tests hors moteur. Rien n'a été vu dans Unreal : 7/10 au plus.

## Verdict : fusion possible

Aucun défaut P0, P1 ou P2 neuf trouvé. Les dix écarts à revérifier (E90 à E94, V89, V90, R72, E69 et le repère de l'allié à terre) sont tenus dans le code. Un seul défaut neuf : E103 (P3).
Restent ouverts et hors de cette tête : E96, E98, U99, U101. Ils existaient avant : ils ne bloquent pas la fusion, mais la coop n'est pas « à parité » tant qu'ils restent.

Tests relancés, tous verts : net 63/63, net_allies 2/2, net_carriere 4/4, net_garde 1/1, items 26/26, match 37/37, match_deroule 10/10, vfx 34/34, pvp 57/57, vagues_elites 25/25, breche 39/39, progression 32/32, core 73/73, corps 6/6.

## Notes par sous-bloc

| Sous-bloc | Note | Pourquoi |
|---|---|---|
| Effets et coups des alliés | 7/10 | Gestes, coups et morts dans le bon ordre, ultime unique. Retenue : E103. Plafonné faute d'image. |
| Profil et récompenses de l'invité | 7/10 | Partie comptée une fois, défaite sur coupure, abandon sur départ, comme Godot. Plafonné faute de partie réelle. |
| Règles de partie (offre du boss, relève, partage, Nuit Néon) | 7/10 | Conformes à Godot des deux côtés. |
| Repères, stèle, affichage réseau | 7/10 | Pas de régression trouvée. Lisibilité à juger à l'écran. |
| Solidité et données reçues | 7/10 | Mesures bornées, doublons écartés, protocole 105. Retenue : E96. |
| Fin de vague, étal, cartes en attente | 6/10 | E98, U99 et U101 toujours ouverts. |

## Écarts revérifiés

Chemins relatifs à `unreal/BestSlayer/Source/BestSlayer/`. « ~ » : ligne à quelques lignes près.

| Écart | État | Preuve hôte | Preuve invité |
|---|---|---|---|
| E90 ultime de l'allié joué une fois | **Tenu** | `Private/Net/BSNetHostWorld.cpp` ~1100-1120 : `NoteHostFrame` envoie les vraies commandes | `Private/Net/BSNetReplica.cpp` ~145-162 et ~505-560 ; `Public/Net/BSNetPuppetGauge.h`. Test `NetAlly.UltimateOnce` : quatre héros, 30, 80 et 150 ms, pertes comprises |
| V89 coup avec son geste | **Tenu** | `BSNetHostWorld.cpp` ~1056-1074 | `BSNetReplica.cpp` ~254-267, ~357-375, ~469-503 : coups avant morts. Test `NetAlly.ImpactWithGesture`. La barre de vie de l'ennemi baisse un peu avant (déclaré en N-53) |
| V90 effets d'objets des alliés | **Tenu** | `BSNetHostWorld.cpp` ~887, ~1315, ~1459 | `Private/Net/BSNetGuestWorld.cpp` ~1400 et ~1508-1550. Pas de double : `BSNetReplicaActors.cpp:97-103, 193` |
| E91 offre du boss à tous | **Tenu** | `Private/Match/BSMatchRun.cpp:355-361` pour les présents, `BSNetHostWorld.cpp:236-244` pour les seuls absents | Reçoit l'offre de l'hôte. Pas de test propre avec un joueur coupé |
| E92 une brûlure ne retarde pas la relève | **Tenu** | Hôte : `Private/Match/BSMatchDirector.cpp:385`, `BSMatchHeroRig.cpp:419, 699-712`. Invités : `BSNetHostWorld.cpp:387, 1069-1075`, puis `BSMatchState.cpp:334-345`. Les quatre héros sont branchés | Décidé par l'hôte seul. Godot : `match_server.gd`, `_on_damage_taken` ignore `soft` |
| E93 profil de l'invité | **Tenu** | `BSNetHostWorld.cpp` ~1815-1840 : mesures toujours lisibles après la fin (`BSMatchRun.h:148`) | `BSNetGuestWorld.cpp:587, 616, 1011-1034`, ~1050 ; `BSNetSubsystem.cpp` ~340, ~879 ; doublon écarté dans `Private/Core/BSProfileStore.cpp:1346-1386`. « Boss en moins de X s » n'est pas offert sans boss (`BSMetaModel.cpp:199`) |
| E94 partage entre joueurs de la vague | **Tenu** | `BSMatchDirector.cpp:639`, `BSRunProgression.cpp:487`, `BSProgressionSubsystem.cpp:406`, `BSWaveFlow.cpp:264` | Décidé par l'hôte seul |
| R72 Nuit Néon | **Tenu dans le code**, non observé | `BSMatchDirectorBuild.cpp:75, 114-118` | `BSNetGuestWorld.cpp:584`, ~1036. Aucune seconde nuit au retour d'une coupure |
| E69 effets des alliés visibles | **Tenu dans le code**, non observé | `BSNetHostWorld.cpp:368` | `BSNetGuestWorld.cpp:276` ; reste E103 |
| U75, U76 allié à terre, nom | **Pas de régression** | `BSNetTomb.cpp`, `BSNetOverlayWidget.cpp` | Même code |
| E71, E72 zones fixes, jeu loyal | **Pas de régression** | `BSNetFixedZone`, `BSNetFairPlay.cpp`, `BSBrecheKit.cpp:1163` | net_garde 1/1, breche 39/39 |
| E96 rejeu du déplacement | **Pas corrigé** | Sans objet | `BSNetHeroDriver.cpp` ~625-641 : le balayage n'ignore que le corps du joueur et le canal des pions |
| E97 boss jumeaux | **Corrigé** | `BSNetHostWorld.cpp:683` envoie l'étiquette | `BSNetGuestWorld.cpp:1130` la pose avant la naissance ; lue par `BSBossStage.cpp:245, 291-297` |
| E98 fin de vague | **Pas corrigé** | `BSMatchDirector.cpp` ~478-490 : le héros de l'hôte seul a le coup de caméra | Aucun gel ni coup de caméra de fin de vague dans `Private/Net` |
| E99 numéro de protocole | **Corrigé** | `Public/Net/BSNetHandshake.h:12` = 105 | Même fichier |
| U99 carte montrée | **Pas corrigé** | Sans objet | `BSNetGuestWorld.cpp:722` ajoute la nouvelle offre en fin de liste ; `ChooseCard` prend toujours `Offers[0]` |
| U101 remise et objet maudit à l'étal | **Pas corrigé** | Rien dans `Private/Net` | Rien dans `Public/Net` |
| R75 clones chez l'invité | **Partiel** (rectifié après contrôle) : trois variantes chez l'invité, mais `LookId` (`BSEnemyBase.h:90`) n'est écrit nulle part, donc pas les mêmes que chez l'hôte | `BSModelPresenter.cpp:856-857` | `BSNetReplicaActors.cpp:116` |

## Nouveaux défauts

- [P3][certain] **E103 — Recul des ennemis trop faible sous les coups de Sévère et de Brèche alliés** — chez l'invité, un coup final, un plongeon ou un ultime sans critique de ces deux alliés (et les coups de l'invité lui-même qui n'ont pas été devinés) font reculer l'ennemi comme un coup léger ; leurs coups de zone le font reculer en entier au lieu de moins. L'hôte montre le bon recul. Godot : `feedback_service.gd`, `_hit_react` et `_hit_recoil`, avec `assets/data/feedback.json:342` `heavy_tags`. Unreal : `Private/Net/BSNetMateFx.cpp:81` appelle `NotifyStruck(Hit.Direction, Hit.bCrit)` sans la zone ni l'étiquette, attendues par `Private/Presentation/BSModelPresenter.cpp:1098-1110` et bien passées en local par `BSRosterPresenter.cpp:305`. Fantassin et Demain-9 ne sont pas touchés. Correction attendue : passer aussi `Hit.bArea` et `Hit.Tag.ToString()` ; le réseau regroupe certaines étiquettes (citadelle, bélier), donc prévoir leur correspondance avec la liste des coups lourds. Critère de réussite : pour un coup final de Sévère sans critique et un coup de zone de Brèche, même force de recul chez l'hôte et chez l'invité, vérifiée par un test.

Documentation seulement, sans effet en jeu : `unreal/DECISIONS.md` N-02 annonce encore le protocole 104 ; le code et HANDOFF disent 105.

## Contrôles sans défaut trouvé

- Solo : relève, dégâts comptés, Cape, sons et effets gardent leur chemin. Le PvP garde son étoile unique et son volume.
- Profil : une fin reçue deux fois ne crédite qu'une fois. Départ volontaire = abandon, liaison perdue = défaite avec gains, comme Godot.
- Partie perdue par coupure : durée notée 0 (`BSNetHostWorld.cpp` ~1791), sans effet sur les points, car aucun objectif actuel ne lit la durée.
- Décisions N-49 à N-58 : conformes à Godot ou motivées, et le code relu les suit. N-53 et N-58 s'écartent volontairement de l'affichage immédiat.

## Non vérifié

- Aucune partie réelle à deux, aucune compilation MSVC ni ouverture dans l'éditeur.
- Rendu chez l'invité de la Nuit Néon, des quatre ultimes alliés et de l'entrée des boss jumeaux.
- Lisibilité du faisceau, des noms et des flèches ; dosage sonore des alliés.
- Retour réel après fermeture du jeu, et sauvegarde sur disque Windows.
- Comptage du profil pour un duel PvP en ligne : code non suivi jusqu'au bout.
- Lignes marquées « ~ » : à retrouver par le nom de fonction.


## À corriger dans la documentation

`unreal/DECISIONS.md`, N-02 annonce encore le protocole 104 ; le code est en 105.
