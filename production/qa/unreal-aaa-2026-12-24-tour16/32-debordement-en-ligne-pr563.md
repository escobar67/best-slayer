# Débordement en ligne : PR 563 (af7d2549) contre Godot

**Verdict.** Fidèle à Godot sur les règles et l'autorité de l'hôte, d'après la lecture du code et les tests hors moteur.
Écarts : 0 P0, 0 P1, 2 P2, 2 P3. Ils touchent les retours donnés à l'invité et la couverture des tests, pas l'issue de la partie.
Rien n'a été vu dans le moteur. Les ajouts de la PR 564 ne sont pas comptés comme manques.

## Ce qui a été exécuté

- `run.sh pvp net net_debordement menus hud` depuis wt-563 : 198 / 198 tests verts.
- Petit essai personnel (`q/debnet/hostile.cpp`, hors dépôt), sur le vrai code de partie et de paquet :
  - 200 000 paquets d'état abîmés au hasard : 87 574 acceptés, aucun avec une valeur insensée parmi celles contrôlées (PV des Fanaux et du boss, Rancune, tailles de listes) ;
  - tous les paquets tronqués refusés ;
  - PV de Fanal négatifs ou à 1e30 refusés ; NaN et infini écrits 0 par l'émetteur ;
  - 198 octets pour l'état mesuré à 30 s, 956 pour l'état le plus chargé essayé (plafond 1024) ;
  - Rancune sur une minute jouée : 30 gains annoncés chez l'hôte, 0 chez l'invité, dont la Rancune monte pourtant de 230 (U113).

## Couverture

| Godot | Unreal | État |
|---|---|---|
| `debordement_mirror.gd` | `PvP/BSPvpMirror.cpp`, `Net/BSNetPvpGuestDirector.cpp` | fidèle, sauf U113 |
| `pvp_state_codec.gd` | `Net/BSNetPvpMirror.cpp` | fidèle, format propre à Unreal |
| `pvp_rewind.gd`, `pvp_hero_combat.gd` | `Net/BSNetPvp.cpp`, `Net/BSNetHostDuel.cpp`, `PvP/BSPvpHeroes.cpp` | même formule, même plafond ; voir E108 |
| `net_requests.gd` (envois, signaux) | `Net/BSNetHostSession.cpp:815-931`, `Net/BSNetHostDuel.cpp` | fidèle |
| `net_resume.gd`, `net_tick.gd` (relève) | `Net/BSNetHostDuel.cpp` | fidèle |
| `net_lobby.gd` (équipes, bots) | `Net/BSNetHostSession.cpp:249-251`, `UI/Menus/BSMenuOnline.cpp` | fidèle |
| `host_replicator.gd` | `Net/BSNetReplicator.cpp` | Brèches calculées à l'horloge (N-64) |
| `replica_world.gd` | `Net/BSNetReplica.cpp` | mêmes retards d'affichage |
| `pvp_overlay.gd` et écrans PvP | `PvP/BSPvpHud.cpp`, `PvP/BSPvpScreens.cpp`, `Net/BSNetPvpDesk.cpp` | fidèle, sauf U113 ; voir U114 |

### Ajouts de la PR Godot 456 chez l'invité

| Ajout | Unreal |
|---|---|
| Demande d'accord de l'allié | oui |
| Affixe du Champion | oui |
| « +N » de Rancune | **non (U113)** |
| Mini-boss annoncé | oui |
| Brouillard | oui |
| Chair lourde | oui |

## Écarts

- [P2][certain] **U113 — Le « +N » de Rancune manque chez l'invité** — l'invité voit son total monter sans « +N » ni battement de l'icône ; l'hôte les a. Godot : `src/ui/pvp/pvp_overlay.gd:43-49, 312-318` et, chez l'invité, `_watch_rancune` de `debordement_mirror.gd` (PR 456, encore ouverte). Unreal : l'affichage attend `RancuneGained` (`PvP/BSPvpHud.cpp:695-701`), émis seulement par `WatchRancune` (`PvP/BSPvpMatch.cpp:462-476`) dans `Step`, que l'invité ne joue pas ; `IsTold` l'exclut (`PvP/BSPvpMirror.cpp:251`) et `FollowMirror` (`:130`) ne l'émet pas. Correction attendue : dans `FollowMirror`, annoncer la hausse entre deux états, sauf au premier état reçu. Critère de réussite : un test où l'invité reçoit chaque hausse une fois, rien au premier état ni après une dépense.
- [P2][certain] **U114 — Coup léger reçu : ni direction ni son chez l'invité** — un coup sans recul ne montre à l'invité que l'éclat du corps ; l'hôte a l'arc de direction et le son. Avec recul, l'arc paraît, mais sa direction est déduite de la poussée. Godot n'a pas cet arc : l'écart est entre l'hôte et l'invité d'Unreal. Le son manque aussi en coop, par le même chemin. Unreal : l'arc dépend de `OnHurt` (`PvP/BSPvpScreens.cpp:893-910`) ; la perte de vie de l'invité passe par un coup « doux » qui ne l'émet pas (`Net/BSNetHeroDriver.cpp:456-473`, `Match/BSMatchHeroRig.cpp:688-721`). L'origine exacte arrive pourtant (`Net/BSNetGuestWorld.cpp:1679-1705`), mais seul le HUD coop la lit (`Net/BSNetGuestHud.cpp:744-756`). Correction attendue : donner cette origine, et le son, au HUD PvP quand la victime est le joueur local. Critère de réussite : un coup léger venu de la gauche montre l'arc à gauche chez l'invité comme chez l'hôte.
- [P2][probable] **S47 — Coup léger reçu sans son en coop** — même chemin que U114 : l'invité voit la direction, n'entend rien. Unreal : `ShowHit` n'appelle `TellHurt` que dans le Débordement (`Net/BSNetGuestWorld.cpp:1694-1700`). Correction attendue : appeler aussi le son quand il n'y a pas de duel. Critère de réussite : un coup sans recul s'entend chez l'invité en coop, une seule fois.
- [P3][certain] **E107 — Parties sans test** — aucun effet visible. Les tests livrés ne couvrent pas le rejet des paquets d'état abîmés, `PlayPast`, `SendPvp`, la relève par un bot ni le directeur de l'invité. Correction attendue : verser au moins un essai de paquets abîmés. Critère de réussite : octets coupés ou hors bornes refusés dans la suite.
- [P3][probable] **E108 — Rembobinage un peu plus large que Godot** — un écho de compétence résolu dans la trame d'un invité peut être jugé dans le passé (150 ms au plus). Godot : `src/net/pvp_rewind.gd:13-16` garde échos et effets différés au présent. Unreal : `PlayPast` recule les adversaires pendant tout `Driver.Play` (`Net/BSNetHostDuel.cpp:125-175`). N-65 l'admet pour « tous les coups immédiats de sa trame » ; seuls les effets différés posent question. Correction attendue : vérifier qu'aucun effet différé ne se résout dans `Driver.Play`. Critère de réussite : un écho touche à la position présente.

## Points contrôlés sans écart (par lecture)

- **Autorité** : l'équipe vient de l'emplacement, jamais du message ; prix, recharge, place, affixe, cartes et forge jugés par l'hôte ; textes et débit bornés. L'invité ne décide ni dégâts, ni mort, ni fin.
- **Partie** : équipes J1/J3 contre J2/J4, bots, attente de chargement, coupure, relève par un bot, reprise sans fausses annonces, départ de l'hôte, remise à zéro entre deux parties.
- **Solo et coop** : `Match/` et `Hero/` non modifiés ; les autres changements sont réservés au PvP.
- **Tests retirés** : ils visaient l'ancien format d'octets et l'ancien avis de Brèche, disparus. L'avis est remplacé par `NetDuel.BreachOpensForThePredictedHero` ; les valeurs de référence du rembobinage restent. Pas de couverture perdue sur du code vivant.
- **Décisions N-64 à N-72** : aucun fait faux trouvé.

## Clés JSON lues par Godot et ignorées par Unreal

- `net.json > pvp_breach_notice_ticks` : sans effet, les Brèches sont calculées à l'horloge (N-64).

## Non vérifiable ici

- Compilation MSVC.
- Vraie partie à deux machines, à 0, 80 et 150 ms.
- Rendu, sons et lisibilité.
- Chevauchements de corps pendant le recul des adversaires.
- Coupure et reprise dans le moteur.

## Notes (plafond 7)

| Axe | Note |
|---|---|
| Règles en ligne | 7 / 10 |
| Écran de l'invité | 6,5 / 10 |
| Robustesse | 7 / 10 |

**Fusion conseillée** pour la tête af7d2549. U113 et U114 peuvent suivre. Une nouvelle tête demande de relire son diff.

## Suite : nouvelle tête `fbac48f6`, relue par le contrôle

Différence avec af7d2549 lue en entier ; tests relancés : pvp, net et net_debordement ensemble 151/151, menus 28/28, hud 20/20, match 39/39.

- **U114 tenu** : l'hôte donne l'origine exacte, l'invité entend et voit le coup sans étourdissement, une seule fois.
- **U108 tenu** : le titre suit l'offre montrée, même après un refus.
- Ajouts sains : bot avec le même héros après un départ au chargement (N-73, testé), refus restants à jour, son de l'or des cadeaux, ralenti de fin laissé au directeur.
- N-74 acceptée : un coup compte si la Brèche est ouverte à son arrivée ou l'était à l'écran.
- **U113, E107, E108 et S47 restent ouverts**, sans bloquer la fusion.
- Notes : règles 7, écran de l'invité 7 une fois U113 corrigé (6,5 aujourd'hui), robustesse 7.

## Suite : tête finale `2cd2518b2`

Deux commits lus en entier ; pvp, net et net_debordement ensemble 159/159, match et menus verts.

- **U113 tenu** : chaque hausse de Rancune est annoncée une fois, rien au premier état ni après une dépense (testé).
- **S47 tenu** : l'hôte et l'invité tiennent le même compte des coups ; un son par coup, en coop aussi (testé de 2 à 20 ticks de délai).
- **E107 partiel** : 5 000 états abîmés testés ; une Rancune négative acceptée a été trouvée et refusée. Le reste demande le moteur (P59).
- **E108 décidé** : écart avec Godot gardé (N-65), 150 ms au plus, car l'invité voit l'écho éclater à cette place.
- Brèche désormais jugée au présent, à deux ticks près (N-74) ; un monstre ramené ne glisse plus (N-78).

Notes : règles 7, écran de l'invité 7, robustesse 7 (plafond sans Unreal). Fusion conseillée.

## Suite : `d8315ef29`

Diff depuis 2cd2518b2 lu en entier, 159/159 verts. Chaque étourdissement porte un numéro répété par l'accusé : une réaction par coup malgré gigue et pertes (testé). Le saut du Contremaître glisse (2 m par tick). Fusion conseillée.
Reste connu, P3, accepté : un héros étourdi par un autre moins de 0,6 s après un coup de monstre entend le coup sans sursauter.
