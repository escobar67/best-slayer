# Relecture de la PR 559 : l'écran de l'invité

Tête 423e821a, base 91889be4. Lecture du code chez l'hôte et chez l'invité, tests hors moteur. Rien n'a été vu dans Unreal : 7/10 au plus.

## Verdict : fusion possible

Aucun P0, P1 ou P2 neuf trouvé. Les quatorze points demandés sont tenus dans le code. Un seul écart, U108 (P3) : le défaut laissé par l'auteur, un peu plus large que ce qu'il dit.

Tests relancés, tous verts : net 68/68, net_allies 2/2, net_garde 1/1, net_carriere 4/4, match 39/39, hud 19/19, interface 15/15, pvp 72/72. L'arbre est resté propre.

## Notes par sous-bloc

| Sous-bloc | Note | Pourquoi |
|---|---|---|
| HUD de l'invité | 7/10 | Mêmes textes, règles et tailles que l'hôte. Plafonné faute d'image. |
| Offres de cartes | 6/10 | Ordre et doublons bien tenus. Retenue : U108. |
| Dernier coup de vague | 7/10 | Jugé sur chaque poste, pose toujours relâchée. Ressenti à voir en jeu. |
| Aspect et recul des ennemis | 7/10 | Même tirage des deux côtés. Aucun test ne suit l'identifiant d'aspect de bout en bout. |
| Messages et données reçues | 7/10 | Protocole 106, valeurs bornées. |

## Écarts revérifiés

Chemins relatifs à `unreal/BestSlayer/Source/BestSlayer/`.

| Écart | État | Hôte | Invité |
|---|---|---|---|
| U85 aide des touches | **Tenu** | `Private/UI/Hud/BSRunHudWidget.cpp:122-125` | `Private/Net/BSNetGuestRunWidget.cpp`, `LoadData` et `FillView` : mêmes réglages, touches relues à chaque image, rien au retour en cours de partie |
| U87 temps et nom de la vague | **Tenu** | `Private/Net/BSNetHostWorld.cpp:1547-1549` envoie `WaveLeft` et `Special` | `BSNetGuestWorld.cpp:1827-1828`, puis `BSNetGuestHud.cpp`, `PaintTop`, y compris sous la barre d'un boss |
| U88 portes hors écran | **Tenu** | `Private/Match/BSMatchDirector.cpp:1414-1425` ; une porte qui s'efface est retirée tout de suite (`BSNetHostWorld.cpp`, `ScanThings`) | `BSNetGuestHud.cpp:879-908` : même point visé, mêmes couleurs ; la lumière de Faille voyage aussi porte fermée (`BSNetProps.h`) |
| U92 barre au K.O. | **Tenu** | `BSMatchHud.cpp:554, 768, 793` | `BSNetGuestHud.cpp:533, 804-805` : mêmes durées, même courbe |
| U93, U101 étal | **Tenu** | `BSMatchHud.cpp:1061-1065` ; `ReadShop` envoie la remise (`BSNetHostWorld.cpp:1394`) | `BSNetGuestHud.cpp`, `PaintStall` : rareté, remise et « Maudit : ». Remise bornée à 100 (`BSNetMessages.cpp`) |
| U99 boss avant les niveaux | **Tenu**, sauf après un refus (U108) | Sans objet | `BSNetGuestScreens.h`, `PutOffer`, même ordre que `BSOfferModels.cpp`, `Enqueue`. Test `Net.BossOfferFirst` |
| U100 vague de Faille | **Tenu** | `BSWaveFlow.cpp:95-101` | Reçu dans `Special`, affiché toute la vague |
| E96 œufs | **Tenu dans le code** | Sans objet | `BSNetHeroDriver.cpp:635-639` reprend la liste d'acteurs ignorés par la capsule ; `Private/Bosses/BSCrapaudEgg.cpp:47` y inscrit chaque œuf, copies comprises. À vérifier avec de la latence |
| E98 dernier coup de vague | **Tenu dans le code** | `BSMatchDirector.cpp:470-491` nomme l'auteur ; `BSNetHostWorld.cpp:259-273` l'envoie | `BSNetGuestWorld.cpp:949-973` : auteur, secousse 0,75, coup de caméra et pose tenue ; les autres, 0,30 |
| E103 recul des coups alliés | **Tenu** | `BSNetHostWorld.cpp:770-775` juge « lourd » sur l'étiquette d'origine, donc citadelle et bélier comptent | `BSNetMateFx.cpp:87` : zone, critique, renforcé et lourd. Test `Net.HeavyHitTrip` pour le trajet |
| R75 même aspect | **Tenu cette fois** | `BSNetHostWorld.cpp:696` envoie `LookId`, ou l'identifiant de l'acteur s'il vaut 0 : la règle même de `BSModelPresenter.cpp:852` | `BSNetGuestWorld.cpp:1170` le pose avant `Finish`, donc avant le `BeginPlay` et le tirage (`BSModelPresenter.cpp:852, 1119`). Teinte, carrure et mort en dépendent. Les Élites et les boss n'ont pas de variante |
| V96 niveau d'un allié | **Tenu** | Envoie les niveaux de l'équipe | `BSNetGuestWorld.cpp:1757-1759` : rien au premier niveau connu, rien sur une image complète (`BSNetReplica.cpp:253`), rien pour le joueur local, qui garde son propre effet (`:626-629`). Atténué pour un allié (`BSAaaWorldHits.cpp:957-963`) |
| N-02 | **Tenu** | `DECISIONS.md` et `BSNetHandshake.h:12` disent 106 | Même fichier |

## Pose figée du dernier coup (`BSNetMateFx::HoldPose`)

Toujours relâchée, d'après le code :
- **Fin normale** : une minuterie du monde rend la vitesse à 1 après 0,15 s. Elle suit le corps : si le corps est détruit, rien ne reste à rendre.
- **Mort pendant la pose** : la chute commence jusqu'à 0,15 s plus tard, puis se joue.
- **Coupure, fin de partie, pause de l'hôte resté seul** : la minuterie finit avec le monde. S'il est en pause, le corps l'est aussi, et il repart avec lui.
- **Second coup pendant la pose** : la première minuterie rend la main. La seconde pose serait plus courte, jamais bloquée. Deux fins de vague en 0,15 s ne se produisent pas.
- **Arrêt sur coup du kit** : il utilise un autre réglage (`bPauseAnims`). Les deux ne s'annulent pas.
- **Option « arrêt sur image » coupée** : respectée.

À juger en jeu : le corps peut glisser pendant ces 0,15 s, le monde continuant. Chez l'invité, la pose arrive après l'aller-retour, donc un peu après son coup.

## File d'offres

- **Ordre** : boss devant les niveaux, jamais devant l'offre lue ni devant celle dont le choix est parti.
- **Doublons** : aucun trouvé. L'invité reconnaît une offre à son numéro, à la réception comme dans sa file d'écran.
- **Reconnexion** : l'hôte renvoie objets puis offres. Celle qu'on lisait reste devant. Si les offres arrivent une image plus tard, l'écran se ferme puis repropose tout dans l'ordre.
- **Refus** : pas de carte perdue, prise deux fois ou prise à la place d'une autre (`HandleChosen` compare numéro et carte). Seul le titre ment : U108.

## Nouveaux écarts

- [P3][certain] **U108 — Titre faux sur les cartes après un choix refusé** — avec au moins deux offres en attente, si l'hôte refuse une carte (devenue indisponible ou changée), l'écran suivant s'intitule « NIVEAU 6 ! » mais montre les cartes du niveau 5 ; le décalage dure jusqu'à la dernière offre. Si l'offre refusée venait d'un boss, ses cartes s'affichent sous « NIVEAU 6 ! » et des cartes de niveau sous « RÉCOMPENSE DU BOSS ! ». L'auteur ne parle que du numéro. Les cartes, les relances et le choix restent justes ; avec une seule offre, le titre est bon. Cas rare. Godot : `src/ui/levelup_model.gd:55-65`, titre et cartes dans la même file. Unreal : `Private/Net/BSNetGuestRunWidget.cpp`, `HandleChosen` retire l'offre de `Queued`, puis `WatchOffers` la remet en fin de file d'écran, alors qu'elle reste première dans `Board.Offers` (`BSNetGuestWorld.cpp`, `OnAnswer`) et que `ShowCards` lit toujours `Offers[0]`. Correction attendue : tirer titre et niveau de l'offre montrée au moment de `ShowCards`. Critère de réussite : niveaux 5, 6 et 7 en attente, choix du 5 refusé : chaque écran porte le titre de ses propres cartes ; même essai avec un boss refusé.

## Régressions cherchées, aucune trouvée

- **Solo** : `BSHeroCombatComponent` ajoute seulement une information au coup annoncé, sans toucher aux dégâts. `BSMatchDirector` garde gel, secousse, coup de caméra et son du dernier coup. `BSMatchHud` garde les vies en solo et les retire à plusieurs, comme déclaré en N-60.
- **Messages** : état de partie à onze valeurs plus un nom, écrit et lu à la même longueur partout ; version montée. Valeurs de l'état bornées à la lecture. « Renforcé » partage le bit des dégâts sur la durée : l'un ne vaut que sur un ennemi, l'autre que sur un héros, et chaque lecture respecte ce partage.
- **PvP** : tests verts. Le coup annoncé est commun, mais la pesée des duels ne lit pas la nouvelle information.
- **Aide des touches** : elle suit les parties comptées dans les statistiques, qui excluent le jeu en ligne. Qui ne joue qu'en ligne la reverra à chaque partie, comme dans Godot.

## Non vérifié

- Aucune partie réelle à deux, aucune compilation MSVC lancée ici.
- Rendu du HUD de l'invité en 1920, 4:3 et à la manette : aucune capture.
- Traversée d'un œuf avec 100 ms de latence.
- Ressenti de la pose tenue et décalage de l'effet avec le coup.
- Même Faucheur côte à côte chez l'hôte et l'invité : à comparer sur capture.
- PvP en ligne joué de bout en bout.
