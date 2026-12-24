# Comparaison B — Sévère, Demain-9, Brèche (kits complets)

**Verdict.** Kits fidèles : aucune règle de dégâts, portée, durée, recharge, invulnérabilité ou remise à zéro fausse trouvée dans les trois kits.
Deux écarts autour des kits : **0 P0, 0 P1, 2 P2, 0 P3** (tous deux `certain`, chemin lu des deux côtés).
Tests lancés : severe 36/36, demain9 32/32, breche 38/38, heros_commun 16/16. Aucun ne couvre H62 ni C50. Rien n'a été vu en jeu.

## Écarts

- [P2][certain] **H62 — Brèche : quatre coups comptent en trop pour les objets « tous les N ennemis touchés »** — avec Lame-tempête (6 touches), Danse des lames (10), Sève de combat (15, soin), Catalyseur (charges), Élan du bourreau ou le Gant de Surcharge (5), la Poussée, la Chute du rempart, sa faille en ligne et l'Ancre de rempart font avancer le compteur ou dépensent la charge. Ces objets se déclenchent donc plus souvent, ou sur le mauvais coup, que dans Godot. Le Bélier doit continuer de compter (D-21).
  Godot : seul `_breche_hit` hors compétence appelle `ranged_attack_connected` (`src/gameplay/player/roster_kit.gd:1369-1370`), qui appelle `on_hits` et charge le Gant (`hero_attack.gd:232-239`). Les quatre coups passent par `Combat.hit` sans cet appel : `hero_moves.gd:326-327` (Poussée), `hero_plunge.gd:121-122` (Chute), `hero_moves.gd:604-622` (faille), `hero_plunge.gd:131` (Ancre).
  Unreal : `Private/Items/BSItemFeed.cpp:27-30` (tout compte sauf quatre étiquettes) et `:89-91` ; étiquettes posées en `Private/Hero/Breche/BSBrecheKit.cpp:1427, 1524, 1549, 1561`.
  Correction attendue : ajouter `poussee`, `plunge`, `faille_ligne`, `ancre_rempart` à `Excluded`.
  Critère de réussite : avec Lame-tempête, une Poussée puis une Chute sur 6 ennemis ne lancent aucune onde et laissent le compteur à 0 ; 6 touches du combo ou du Bélier en lancent une. À couvrir par un test du module `items`.

- [P2][certain] **C50 — Manette : la vibration ne suit pas la force du coup** — dans Godot, chaque secousse d'écran du héros fait vibrer la manette de la même force. Dans Unreal, la vibration dépend seulement de l'étiquette du coup : `finisher`, critique, ou coup simple.
  Ce que sent le joueur :
  - percée et Élan de Demain-9 : 0,25 au lieu de 0,55 hors critique, 0,40 sur critique ; sans critique, le moteur lourd (à partir de 0,35) reste muet ;
  - Brèche : Poussée (0,35 à 0,70), onde du Bélier (0,62) et Chute (0,60) ne vibrent pas si elles ne touchent personne, et vibrent comme un petit coup sinon ; garde parfaite (0,35) sans vibration ;
  - Sévère : croissant simple 0,25 au lieu de 0,15 ;
  - coup reçu sans interrompre l'attaque : 0,70 au lieu de 0,35.
  Godot : `hero_camera.gd:434-437`, `core/feedback_service.gd:103-108` ; forces en `hero_rush.gd:242`, `hero_moves.gd:335`, `hero_plunge.gd:144`, `roster_kit.gd:138, 209, 390-394, 1223`, `hero_hurt.gd:349`.
  Unreal : `Private/Match/BSMatchHeroRig.cpp:469-494, 530, 678`. Les kits calculent pourtant la bonne secousse (`BSBrecheKit.cpp:1171, 1318, 1448, 1591` ; `BSDemain9Kit.cpp:1066`), mais elle ne va qu'à la caméra (`BSDemain9KitComponent.cpp` `PlayFeedback`, `BSBrecheComponent.cpp` `ApplyFeedback`).
  Correction attendue : pour ces trois héros, envoyer à `RumbleBy` la secousse demandée par le kit au lieu de `RumbleHit` et du `hurt` fixe, sans la compter deux fois. V-20 (rien pour les effets des autres héros) reste valable.
  Critère de réussite : à la manette, une percée de Demain-9 active le moteur lourd ; une Poussée pleine de Brèche dans le vide vibre ; un coup encaissé en plein combo vibre deux fois moins qu'un coup qui interrompt.
  Le Fantassin passe par le même `RumbleHit` : à voir avec le bloc A.

## Couverture

Chemins Godot sous `src/gameplay/player/`, Unreal sous `Source/BestSlayer/Private/`.

| Fichier Godot | Où en Unreal | État |
|---|---|---|
| `roster_kit.gd` | `Hero/Severe/BSSevereKit.cpp`, `Hero/Demain9/BSDemain9Kit.cpp`, `Hero/Breche/BSBrecheKit.cpp` | règles fidèles ; C50 pour la vibration |
| `severe_crescents.gd` | `Hero/Severe/BSSevereCrescents.cpp` | fidèle (écart latéral voulu, D-03 ; plafond, D-28) |
| `kit_bolts.gd` | `Hero/Common` (`FBSKitBolts`) | fidèle |
| `hero_moves.gd` | les trois kits | règles fidèles ; H62, C50 |
| `hero_attack.gd` | les trois kits, `Items/BSItemFeed.cpp` | fidèle ; H62 pour Brèche |
| `hero_rush.gd`, `hero_dash.gd` | les trois kits, `Hero/Common/BSHeroBody.cpp` | règles fidèles ; C50 |
| `hero_plunge.gd` | les trois kits | règles fidèles ; H62, C50 |
| `hero_skill.gd`, `hero_ultimate.gd` (partie roster) | les trois kits | fidèle |
| `ultimate_gauge.gd` | `Hero/Common/BSUltimateGauge.cpp` | fidèle (D-20) |
| `hero_kit.gd`, `hero_tick.gd`, `hero_movement.gd` | `Hero/Common`, composants des trois héros | fidèle |
| `hero_hurt.gd`, `hero_life.gd` | `BSHeroBody.cpp`, composants, `Match/BSMatchHeroRig.cpp` | fidèle sauf C50 ; plafond de dégâts non porté, voulu (S-27) |
| `player.gd` (330-1330) | composants des trois héros | fidèle |
| `heroes/severe.json`, `demain_9.json`, `breche.json` | `BSSevereConfig.cpp`, `BSDemain9Config.cpp`, `BSBrecheConfig.cpp` | règles toutes lues (voir plus bas) |
| `item_behaviors.gd` (`on_hits`, bouclier) | `Items/BSItemEffects.cpp`, `BSItemFeed.cpp` | H62 ; le reste des objets n'est pas de ce bloc |
| `hero_hit_present.gd`, `roster_animator.gd` | `Presentation/BSRosterPresenter.cpp`, `Vfx/` | branchement lu, réglages fins non vérifiés |
| `hero_items`, `hero_progress`, `hero_setup`, `hero_sheet`, `hero_power`, `hero_roster`, `hero_animator`, `demain_kicks`, `cast_camera`, `hero_entrance`, `entrance_rules`, `player.gd` 1395-1547 | — | non vérifié (non lus en entier) |

Points contrôlés sans écart :
- **Murs** : les coups coupés par un mur suivent Godot.
- **Boss** : étourdissement, interruption et attraction ne les touchent pas, dans les deux jeux.
- **Bouclier** : la jauge de Demain-9 utilise la valeur arrondie au supérieur, sans effet, car l'Égide et les dégâts sont entiers.
- **Remise à zéro** : mort, relève et réapparition effacent les objets posés ; la jauge est gardée, comme Godot.
- **Clignotement** : suspendu pendant l'arrivée et la relève (`BSHeroEntranceComponent.cpp:99, 348`).
- **Sons** : les événements sonores des trois fiches et les sons communs des kits partent et existent dans `audio.json`.
- **Effets et gestes** : les événements principaux de chaque pièce sont écoutés par `Vfx/BSVfxWorld.cpp`, `Vfx/BSAaaWorldHits.cpp` et `BSRosterPresenter.cpp`.

## Clés JSON lues par Godot et ignorées par Unreal

Recherche par script, sur le chemin complet puis sur le dernier nom de clé. Un nom courant présent ailleurs peut donc masquer une clé ignorée.
- **Règles** (`stats`, `attack`, `dash`, `dash_attack`, `skill`, `ultimate`, `passive`, `plunge`, `combos`) : aucune clé ignorée. `ultimate.guard_time` de Brèche ressort au script, mais Godot ne la lit pas non plus : il lit `charged_guard_time`.
- **Présentation** : clés de `attack.trail_*`, `orbit.trail_*`, `crescent_shape.curve/jag`, `look.*` et `vfx.*` sans lecteur trouvé. Unreal a ses propres fichiers (`Data/vfx.json`, `vfx_aaa.json`). Effet : changer ces valeurs dans la fiche du héros ne change rien dans Unreal. Rendu non comparé clé par clé.
- `role_id` et `balance.*` : aucun lecteur trouvé dans Unreal ; ce ne sont pas des règles du kit.

## Ce qui n'a pas pu être vérifié

- Rien ne compile ni ne se lance dans Unreal ici : ressenti, rendu, volume des sons et vibration réelle restent à voir en jeu.
- Collisions réelles du moteur (passage à travers les ennemis, murs fins, cubes du Recycleur) : lues dans le code seulement.
- Remise à zéro entre deux parties : lue côté composants, pas suivie dans tout le chargement d'une nouvelle partie.
- Fichiers Godot marqués « non vérifié » dans le tableau.
