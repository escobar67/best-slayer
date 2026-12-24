# Coop en ligne Unreal, PR 541 (tête 4231c867) : relecture extérieure

## Verdict : fusion conseillée

- Aucun défaut P0 ou P1 introduit par cette PR. Les quatre P1 visés (E62, S38, S39, U66) sont tenus dans le code.
- Restent deux P1 **antérieurs** à la PR. Ils ne bloquent pas la fusion, mais sont à corriger avant d'inviter de vrais joueurs : **E69** (les coups des alliés n'ont aucun effet) et **U75** (un allié à terre loin ou hors écran est introuvable).
- Rien n'a été vu ni entendu dans le moteur : notes plafonnées à 7.

| Bloc | Avant | Maintenant |
|---|---|---|
| Sensations de l'invité | 6,5 | **7** |
| Ce que l'invité voit et entend | 5,5 | **6** |
| HUD et alliés | 5,5 | **6,5** |
| Règles et solidité | 7 | **7** |

Tests lancés ici : net 60/60, match 35/35, interface 12/12, progression 31/31 ; `check-engine.sh` : 470 fichiers, 0 erreur, 0 alerte. Ce contrôle ne remplace pas une compilation par Unreal.

Chemins ci-dessous relatifs à `unreal/BestSlayer/Source/BestSlayer/Private/`.

## Écarts annoncés corrigés

| Écart | Statut | Chemin suivi et preuve |
|---|---|---|
| **E62** repères d'événements (P1) | Tenu | Hôte : `Net/BSNetHostWorld.cpp:1519-1545` (ReadPlaces). Invité : flèche, nom, distance `Net/BSNetGuestHud.cpp:867-883` ; temps restant `:922-926`. Dessin commun `UI/BSHudGuides.cpp`. |
| **S38** sons d'événement, niveau, ramassage (P1) | Tenu, une réserve | Relais hôte `Net/BSNetHostWorld.cpp:225-236` ; lecture `Net/BSNetGuestWorld.cpp:918-938` ; niveau `:609-616` ; ramassage `:940-966`. Réserve : le propriétaire du butin commun est deviné (le plus proche, à moins de 8 m) ; une erreur donne un son en trop ou absent. |
| **S39** alertes de boss (P1) | Tenu | Relais `Net/BSNetHostWorld.cpp:237-257`, liste `Net/BSNetSounds.cpp:22-32`. |
| **U66** reconnaître les alliés (P1) | Tenu | Nom et couleur `Net/BSNetOverlayWidget.cpp:155-241` ; contour de soi à sa couleur `Vfx/BSAaaHeroLook.cpp:95-106, 241-245`. Pas de contour d'allié (N-45). Voir U75. |
| **E63** esquive tardive | Tenu jusqu'à environ 167 ms d'aller-retour | `Net/BSNetHostWorld.cpp:564-591`, `Net/BSNetFairPlay.cpp:5-15`. Au-delà, le plafond de 250 ms coupe la tolérance. Zones exclues : voir E71. |
| **E64** retard d'affichage | Tenu | `Net/BSNetReplica.cpp:112-129, 418-420` ; test `DelayFollowsRate`. |
| **E65** modèles des lieux | Tenu sous réserve des modèles importés | `Net/BSNetGuestWorld.cpp:1145-1179`. |
| **E66** IPv6 sous Windows | Tenu dans le code, **non démontré** | `Net/BSNetSocket.cpp:238-252, 296-360`. Il faut un essai sur Windows. |
| **E67** abri de retour | Tenu | `Net/BSNetFairPlay.cpp:33-41`, test. |
| **E68** test de la chaîne d'esquive | Tenu, une réserve | Le test couvre la règle et un vrai corps, pas `FBSNetHostWorld` entier. |
| **S40, S41** | Tenus | Volants et chute `Net/BSNetReplicaActors.cpp:456-478` ; signal `Net/BSNetSubsystem.cpp:1057`. |
| **U67 à U72** | Tenus | Série `Net/BSNetGuestHud.cpp:897` ; « Boss » ou « Vague suivante » `:908` ; phrase à terre commune `:1106-1113` ; lieux signalables `Net/BSNetHostWorld.cpp:544-562` ; noms `UI/Hud/BSRunHudWidget.cpp:204-238` ; fin `UI/Menus/BSMenuEnd.cpp:687`, `UI/Menus/BSMenuOnline.cpp:1561-1651`. |
| **U74, V72, V73** | Tenus | Étal `Net/BSNetGuestHud.cpp:355` ; portes ouvertes ou fermées `Net/BSNetHostWorld.cpp:974-979`, `Net/BSNetGuestWorld.cpp:1406-1415`. L'état revient aussi après reconnexion : `Net/BSNetReplicator.cpp:518-523`. |

## E69 : confirmé, P1 (défaut antérieur à la PR)

- [P1][certain] **E69** Les coups des alliés n'ont pas d'effet : on voit leur animation et leur arme, mais ni traînée, ni impact, ni onde, ni ultime. Seul l'ennemi touché réagit. À quatre, trois joueurs sur quatre semblent frapper dans le vide.
  - Preuve : `Vfx/BSVfxWorld.cpp:318-353` (BindHero) et `Vfx/BSAaaWorldHits.cpp:423-431` ne suivent que le pion du premier contrôleur local. Le seul appel à `ABSVfxWorld::Accompany` est `PvP/BSPvpDirector.cpp:387`, aucun dans `Net/`. Même limite dans `Match/BSMatchFx.cpp:104-115` et `Presentation/BSCombatFx.cpp:163-172`.
  - **Chez l'hôte** : les corps des invités passent par ces kits, sans abonné. Reste la réaction de l'ennemi (`Enemies/BSEnemyBase.cpp:650`).
  - **Chez l'invité** : même chose pour l'hôte et les autres invités. Un coup d'allié reçu ne joue que `ABSAaaWorld::EnemyHit` (`Net/BSNetGuestWorld.cpp:1559-1562`).
  - **Cas le plus grave** : la Sévère alliée. `Match/BSMatchBody.cpp:217-262` masque ses formes de secours dès que le monde d'effets existe, sans vérifier qu'il suit ce héros. Son Sceau et ses traits sont donc **invisibles**. L'ancre de Demain-9 fait la vérification (`:267`, `Follows`).
  - Correction attendue : appeler `Accompany` pour chaque corps allié, chez l'hôte et chez l'invité, et ajouter `Follows(Body)` à la ligne 217. Alléger les effets d'alliés (densité, pas de secousse ni d'arrêt sur image).
  - Critère de réussite : capture à quatre, prise chez l'hôte et chez l'invité, montrant un coup, une compétence et un ultime d'allié pour chaque héros ; 60 images/s tenues avec quatre ultimes.

## Sensations de l'invité : 7/10 (lu dans le code)
La tolérance d'esquive est bien pensée et le coup prédit n'est pas rejoué à la confirmation. Les zones restent le point faible.

- [P2][certain] **E71** Dégât après être sorti d'une zone : l'invité quitte la zone à l'écran, elle explose, puis il perd de la vie 0,11 / 0,16 / 0,23 s plus tard (aller-retour de 30 / 80 / 150 ms). Pour être sauf, il doit sortir environ 63 / 113 / 183 ms avant l'explosion qu'il voit. Aucun indice ne nomme la cause : seulement un arc rouge vers l'origine du coup.
  - Preuve : le coup est décidé à la position vue par l'hôte puis retenu ; `Step` ne le libère que par un saut, une esquive ou une garde, jamais par la distance (`Public/Net/BSNetFairPlay.h:130-140`). Arc : `Net/BSNetGuestHud.cpp:731-760`.
  - Correction attendue : à l'échéance, annuler le coup d'une zone **fixe** si le héros en est sorti. La forme de la zone existe déjà chez l'hôte. Garder la règle actuelle pour le corps à corps.
  - Critère de réussite : test à 80 et 150 ms ; sortir 60 ms avant l'explosion vue ne coûte aucun point de vie.
- [P3][probable] **E72** Garde parfaite trop facile pour l'invité Brèche : un coup en attente se joue au premier tick de garde, donc toujours dans la fenêtre de 0,15 s. Garder dans les 113 à 233 ms suivant le coup côté hôte donne le stock plein et étourdit l'attaquant.
  - Preuve : `Public/Net/BSNetFairPlay.h:133`, `Hero/Breche/BSBrecheKit.cpp:1160-1171`, `assets/data/heroes/breche.json:55`.
  - Correction attendue : compter une garde normale quand le coup était déjà retenu depuis plus que l'aller-retour plus l'affichage moins 50 ms. À trancher : c'est généreux, pas cassé.

**Tolérance E63, jugement.** Ni trop généreuse ni vraiment exploitable : plafond de 250 ms, et les coups en attente tombent si le joueur se débranche (`TakeAll`). Un client qui gonflerait son aller-retour ne gagnerait que ce plafond. Pour l'hôte, le coup porté à un allié apparaît 0,1 à 0,25 s après le contact, sans autre effet. Projectiles : même attente, et l'éclat joue même si l'invité esquive (dit en N-42). Ultimes et ruées : leur invulnérabilité compte comme une esquive pour les quatre héros.

## Ce que l'invité voit et entend : 6/10 (lu dans le code)
Lieux, sons d'équipe, alertes de boss et portes arrivent enfin. E69 retient la note. Pas d'autre défaut trouvé dans ce bloc.

## HUD et alliés : 6,5/10 (lu dans le code)
Mêmes textes et mêmes repères que l'hôte, noms choisis. Trouver un allié reste difficile quand il est à terre ou hors écran.

- [P1][certain] **U75** Allié à terre introuvable de loin (défaut antérieur, rendu plus visible par N-45) : son nom disparaît, aucune flèche ni distance ne mène à lui, et sa stèle est **grise pour tous les joueurs**, sans faisceau. La liste d'équipe dit « à terre », pas où. Vrai chez l'hôte comme chez l'invité.
  - Preuve : nom retiré `Net/BSNetOverlayWidget.cpp:168` ; couleur fixe (0,7 ; 0,8 ; 0,9) `Net/BSNetHostWorld.cpp:1229, 1237` ; stèle de 1,7 m avec une lampe de 6 candelas `Net/BSNetTomb.cpp:9-20` ; flèches réservées aux lieux `Net/BSNetGuestHud.cpp:873-881`.
  - Godot : stèle à la couleur du joueur et faisceau de 4 m (`src/gameplay/match/revive_marker.gd:17, 64-75` ; `arena_waves.json > revive.marker_colors`). Pas de flèche non plus.
  - Correction attendue : stèle et faisceau à la couleur de la place ; nom gardé au-dessus de la stèle ; flèche au bord de l'écran avec la distance, par `BSHudGuides`.
  - Critère de réussite : à 30 m, dos tourné, on sait qui est à terre et dans quelle direction, en moins d'une seconde.
- [P2][certain] **U76** Allié debout hors écran : ni nom ni flèche. Preuve : `Net/BSNetOverlayWidget.cpp:172` (`continue` si la projection échoue). Godot : pareil. Correction attendue : petit repère discret au bord de l'écran, à la couleur de la place, hors combat de boss. Critère de réussite : retrouver un allié sans tourner la caméra au hasard.

**N-45 (nom et couleur, pas de contour d'équipe) : bonne décision.**
- À quatre et en foule : les noms qui se touchent s'empilent, chacun garde sa couleur.
- À 15 m : nom à pleine opacité (il ne s'estompe qu'après 18 m, jusqu'à 0,6 à 45 m).
- Derrière un mur : le nom reste visible, ce qui aide ; rien ne dit que l'allié est caché.
- Manques : hors écran (U76) et surtout à terre (U75).
- À vérifier sur capture : confusion des couleurs avec les effets, en mode daltonien compris.

**N-42 (zone quittée à temps jugée chez l'hôte) : acceptable pour fusionner, pas au niveau AAA.** Le joueur lira ce dégât comme une injustice, car rien ne l'explique (E71).

## Règles et solidité : 7/10 (lu dans le code, tests hors moteur)
Messages bornés et vérifiés, protocole relevé, règles d'équité testées. L'essai réel sur Windows et sur une vraie liaison manque. Pas de nouveau défaut.

## Régressions cherchées, non trouvées
- **Solo et Débordement** : inchangés. Les sons d'équipe jouent comme avant, rien n'est retenu sans invité.
- **Sons doublés** : aucun trouvé. Un coup prédit puis confirmé ne rejoue ni son ni éclat (`Net/BSNetGuestWorld.cpp:1567+`). Mort de l'Astrarique : cri exclu du relais, éclatement (`impact_faille`) non relayé, donc un seul de chaque.
- **Reconnexion** : pas de rafale. L'image complète est appliquée en silence (`Net/BSNetReplica.cpp:232`). Une carte réellement gagnée pendant la coupure sonne encore : normal.
- **Messages** : noms, drapeaux, secousse et durées vérifiés dans `Net/BSNetEvents.cpp` et `Net/BSNetSounds.cpp`. Protocole 101 → 102 : deux versions différentes ne se joignent pas.
- **Langues** : les nouveaux textes sont en français dans le code, comme le reste du projet Unreal. À traduire avec le reste, pas une régression.

## Ce qui est déjà bon
- Un seul code dessine repères, série et ligne d'événement chez l'hôte et chez l'invité.
- L'équité est une règle isolée, réglable (`Data/coop.json`) et testée.
- Fin de partie juste : les sons de chute et de victoire partent avant la fermeture.

## Ce que je n'ai pas pu vérifier
- Tout rendu ou son réel : lisibilité des noms, couleurs, volume, spatialisation.
- La présence et l'allure des modèles importés (E65).
- IPv6 sous Windows (E66), et une vraie liaison avec pertes et gigue.
- Les sons des attaques d'alliés : je n'ai pas suivi leur chemin jusqu'au bout.
- Le coût en images par seconde si `Accompany` est activé pour trois alliés.

## Ordre conseillé après la fusion
1. E69, en commençant par la Sévère alliée. 2. U75. 3. E71. 4. U76, puis E72.
