---
status: reverse-documented
source: src/gameplay/player/player.gd (_hit_stop, add_shake, _squash, _flash, FOV du dash), src/core/fx.gd, src/gameplay/enemies/enemy_base.gd
date: 2026-11-08
verified-by: Juan David
---

# Feedback & juice

> **Reverse-documented from implementation**, puis étendu : généré par `/design-system` (rétro-documentation) à partir de
> `player.gd` (arrêt sur image, secousses, écrasement, flash, FOV), `fx.gd` (anneaux, rayons, chiffres de dégâts) et
> `enemy_base.gd` (clignotement, pop d'apparition et de mort), le 2026-11-08, complété en mode lean (décisions par défaut
> notées en Questions ouvertes). Quand ce document et le code ne sont pas d'accord, ne pas supposer que le document est l'exigence.

> **Status**: Approved
> **Author**: Juan David + Claude (mode lean)
> **Last Updated**: 2026-11-08
> **Last Verified**: 2026-11-08
> **Implements Pillar**: Pilier 1 — Facile à prendre en main (chaque action se sent) ; sensation « juicy » demandée par l'auteur

## Summary

Feedback & juice rend chaque action **lourde et lisible** : arrêt sur image à l'impact, secousses d'écran, écrasement et
étirement, flashs, chiffres de dégâts colorés par type, anneaux et traînées. Il obéit à deux règles : les **effets sont
purement visuels et locaux** (ils ne changent jamais la simulation, indispensable en multijoueur), et un **budget de
lisibilité** garantit que les télégraphes ennemis restent visibles au-dessus de tout le reste. Chaque effet a un curseur
d'intensité dans les options (accessibilité).

## Overview

Le système écoute les événements de Combat, du Contrôleur, de l'IA, des Vagues, des Boss et des Objets, et y répond par
des effets classés par **priorité** (télégraphes > coups reçus > coups portés > ambiance). Il fournit une bibliothèque
d'effets réutilisables (anneau, rayon, chiffre, flash, secousse, arrêt sur image, écrasement) paramétrée par
`assets/data/feedback.json`.

## Player Fantasy

« Chaque coup claque. » Le finisher fige l'image une fraction de seconde, l'écran tremble, l'ennemi blanchit et vole ; un
critique affiche un gros chiffre jaune avec un « ! ». Et pourtant, au milieu de tout ça, on voit toujours le Faucheur
rougir avant de bondir.

## Detailed Design

### Core Rules

1. **Visuel et local uniquement.** Aucun effet ne modifie la simulation. L'**arrêt sur image** ne ralentit plus le jeu entier
   (`Engine.time_scale` dans le code actuel) : il fige **l'affichage** du corps de l'attaquant (arme comprise) et de la
   cible pendant sa durée, la simulation continue. La **caméra n'est jamais figée** (elle suit la visée) et le corps
   rejoint sa place en 0,08 s au lieu de sauter (`feedback.json > hitstop_return`, audit 2026-12-04 point 33). En multijoueur, chaque client joue ses propres effets.
2. **Bibliothèque d'effets** (existants sauf mention) :
   - *Arrêt sur image* (`feedback.json > hitstop_ms`) : 30 ms (projectile), 50 ms (coup normal), 80 ms (coup lourd),
     90 ms (critique), 100 ms (finisher), 110 ms (ultime), 80 ms (coup reçu). *(2026-12-04 : aligné sur feedback.json, audit point 74.)*
   - *Secousse d'écran* (trauma, s'atténue au carré) : 0,25 coup, 0,5 finisher, 0,4 explosion, 0,7 coup reçu, 0,8 sauvetage ;
     décroissance 2,5 par seconde.
   - *Écrasement / étirement* du héros : saut, atterrissage, dash, lancer.
   - *Flash* : 0,15 s sur l'ennemi touché, dans sa couleur d'attaque éclaircie de 35 % (le blanc délavait le rouge des
     Faucheurs, 2026-11-23) ; rouge sur le héros touché ; or pour un sauvetage ; orange au rattrapage de la lame.
   - *FOV* : +12° pendant le dash.
   - *Chiffres de dégâts* : au-dessus de la cible, « 22 » ; critique « 44! » plus gros et jaune ; **couleur par type** (nouveau) :
     blanc physique, orange feu, bleu foudre, violet faille ; gris si fortement réduit (armure, bouclier).
   - *Anneaux* au sol (zones, explosions, montée de niveau), *rayons* (éclairs en chaîne), *pop* d'apparition et de mort.
3. **Priorités** (P1 la plus haute) : P1 télégraphes ennemis et de boss ; P2 coups reçus et danger au sol ; P3 coups
   portés et effets d'objets ; P4 ambiance (gemmes, particules décoratives).
4. **Budget de lisibilité** (F1) : au-delà d'un seuil d'effets à l'écran, les P4 puis les P3 sont réduits (moins de
   particules, chiffres regroupés) ; **les P1 ne sont jamais réduits** et sont dessinés au-dessus des autres effets.
5. **Regroupement des chiffres** : plusieurs coups sur la même cible en moins de 0,25 s s'additionnent dans un seul chiffre
   qui grossit, au lieu d'empiler 10 chiffres.
6. **Cumul des arrêts sur image** : un nouvel arrêt pendant un autre **prolonge** jusqu'au plus long, sans s'additionner
   (corrige le chevauchement du code actuel) ; plafond 160 ms par seconde (`hitstop_budget_ms_per_s`). *(2026-12-04 : aligné sur feedback.json, audit point 74.)*
7. **Cumul des secousses** : le trauma s'additionne et plafonne à 1,0.
8. **Accessibilité** (options, enregistrées dans `settings.cfg`) : secousse 0 – 100 %, arrêt sur image on/off, flashs
   atténués (mode photosensibilité : pas de flash plein écran, flashs limités à 3 par seconde), taille des chiffres.
9. **Coéquipiers et adversaires** : leurs coups portés ne secouent pas **mon** écran ; leurs effets sont affichés en
   version allégée (P3 réduit de moitié).
10. **Données** : toutes les durées, intensités et couleurs dans `assets/data/feedback.json`.

### Interactions with Other Systems

| Système | Ce qui déclenche un effet | Sens |
|---|---|---|
| Combat & dégâts (5) | `hit_landed`, `damage_taken`, `crit`, `killed`, `interrupted`, `projectile_reflected` | Combat → Feedback |
| Contrôleur (3) | Saut, atterrissage, dash | Contrôleur → Feedback |
| IA ennemie (10), Boss (12) | Début de préparation (télégraphe P1), étourdissement, changement de phase | → Feedback |
| Vagues (11) | Cercles d'apparition, bannières de vague | → Feedback |
| Héros (9), Objets (8) | Marques, arrachement, ultime, effets d'objets | → Feedback |
| XP (7) | Gemmes, montée de niveau | → Feedback |
| Profil (21) | Réglages d'accessibilité | Profil → Feedback |
| Sons (28) | Chaque effet important a un son jumelé, même déclencheur | Feedback ↔ Sons |

## Formulas

**F1 — Budget de lisibilité** : `charge = Σ (poids des effets actifs)` avec poids P2 = 2, P3 = 1, P4 = 0,5 (P1 hors budget).
Si `charge > 60` : P4 à 50 % (particules, durée) ; si `charge > 90` : P4 coupés, P3 à 50 %, chiffres regroupés par
0,5 s. Retour à la normale sous 50 (hystérésis).

**F2 — Secousse** : `décalage = trauma² × force_max × réglage_joueur`, `force_max` = 0,35 m ; bruit lisse sur 2 axes + petite
rotation (≤ 2°) ; `trauma -= 2,5 × dt`.

**F3 — Arrêt sur image** : `fin = max(fin_actuelle, maintenant + durée)` ; budget glissant : au plus 160 ms gelés par
fenêtre de 1 s (`feedback.json > hitstop_budget_ms_per_s`), au-delà les nouveaux arrêts sont ignorés. *(2026-12-04 : aligné sur feedback.json, audit point 74.)*

## Edge Cases

- **Centaine de coups par seconde** (ultime, objets en chaîne) : regroupement des chiffres (R5) et budget (F1) ; arrêts
  limités par F3.
- **Effet déclenché pendant la pause** (offre en solo) : mis en file et rejoué brièvement à la reprise, ou ignoré s'il est
  plus vieux que 0,3 s.
- **Joueur avec secousse à 0 %** : l'information passe par le flash et le son.
- **Télégraphe hors champ** : un indicateur au bord de l'écran signale une attaque de boss ou d'Élite qui vise le héros (P1).
- **Écarts avec le code actuel** : arrêt sur image par `Engine.time_scale` (global, incompatible multijoueur) et
  chevauchement non géré ; pas de couleurs par type ; pas de regroupement ; pas de budget de lisibilité ; pas de réglages
  d'accessibilité ; valeurs dans les scripts.

## Dependencies

**Amont (GDD écrits)** : Combat & dégâts (5), Contrôleur (3), IA ennemie (10), Boss (12), Vagues (11), Héros (9), Objets (8),
XP (7), Profil (21).
**Aval** : Sons (28), HUD (25), Tutoriel & accessibilité (VS).

**Interface proposée (provisoire, à figer par ADR)** : autoload `Feedback` (`hitstop(ms, nodes)`, `shake(trauma)`,
`number(pos, amount, type, crit)`, `ring(...)`, `flash(node, color)`), abonné aux signaux de Combat ; `feedback.json`.

## Tuning Knobs

| Réglage | Valeur | Plage sûre | Effet |
|---|---|---|---|
| Arrêts sur image (`hitstop_ms`, aligné sur feedback.json le 2026-12-04, audit point 74) | projectile 30, coup 50, lourd 80, critique 90, finisher 100, ultime 110, reçu 80 ms | 30 – 120 | Poids des coups |
| Secousses | 0,25 / 0,5 / 0,7 | 0 – 1 | Intensité |
| `force_max` secousse, décroissance | 0,35 m, 2,5/s | — | Confort |
| Flash ennemi | 0,15 s | 0,08 – 0,25 | Confirmation du coup |
| FOV du dash | +12° | 6 – 18 | Vitesse ressentie |
| Seuils du budget | 60 / 90 / 50 | — | Lisibilité |
| Fenêtre de regroupement des chiffres | 0,25 s | 0,1 – 0,5 | Clarté |
| Plafond d'arrêt sur image (`hitstop_budget_ms_per_s`, aligné sur feedback.json le 2026-12-04, audit point 74) | 160 ms/s | 60 – 200 | Fluidité |

## Visual/Audio Requirements

Style peint et stylisé : effets aux formes nettes (traits, éclats), couleurs saturées mais **codées** (rouge = danger corps à
corps, vert = tir, orange = feu/explosion, bleu = foudre, violet = faille, or = récompense). Chaque effet important a son son.

## Game Feel

C'est le cœur du « juicy ». Référence : impacts de *Super Smash Bros. Ultimate* (arrêt sur image, éjection), lisibilité de
*League of Legends* (télégraphes au sol clairs). Le jeu doit rester agréable 30 minutes sans fatiguer les yeux.

## UI Requirements

- Options : curseurs Secousse, Taille des chiffres ; cases Arrêt sur image, Mode photosensibilité.
- Indicateur de danger hors champ (flèche au bord de l'écran) pour les attaques de boss/Élites qui visent le héros.

## Cross-References

`design/gdd/combat-et-degats.md` (événements, types), `design/gdd/ia-ennemie.md` (télégraphes), `design/gdd/boss-scriptes.md`,
`design/gdd/profil-et-sauvegarde.md` (réglages), `design/gdd/sons-et-musique.md`.

## Acceptance Criteria

| # | Couvre | Critère (**Étant donné** / **Quand** / **Alors**) | Type de test |
|---|---|---|---|
| CA-01 | R1 | **Étant donné** deux simulations identiques, l'une avec effets et l'autre sans, **quand** on joue 3 vagues, **alors** l'état de la simulation est identique tick par tick ; `Engine.time_scale` reste à 1. | Intégration — `test_feedback_pure.gd` |
| CA-02 | R6, F3 | **Étant donné** un arrêt de 90 ms (critique) puis un de 50 ms (coup) 20 ms plus tard, **quand** on mesure, **alors** le gel dure 90 ms au total ; 10 finishers en 1 s ne gèlent pas plus de 160 ms (valeurs de `feedback.json`, alignées le 2026-12-04, audit point 74). | Logique — `test_hitstop_stack.gd` |
| CA-03 | R7, F2 | **Étant donné** 5 coups reçus d'affilée, **quand** on lit le trauma, **alors** il ne dépasse pas 1,0 et revient à 0 en ≤ 0,4 s sans nouveau coup ; avec le réglage à 0 %, le décalage de caméra est nul. | Logique — `test_shake.gd` |
| CA-04 | R2 | **Étant donné** un coup de feu, de foudre, de faille et un critique physique, **quand** les chiffres apparaissent, **alors** ils sont orange, bleu, violet, et jaune avec « ! ». | Visuel — capture d'écran |
| CA-05 | R5 | **Étant donné** 8 coups sur la même cible en 0,2 s, **quand** on compte les chiffres, **alors** un seul chiffre affiche la somme. | Logique — `test_number_merge.gd` |
| CA-06 | R4, F1 | **Étant donné** 40 ennemis, l'ultime et 3 explosions à l'écran, **quand** un Faucheur entre en préparation, **alors** son télégraphe est affiché à 100 % et au-dessus des autres effets, et la charge redescend sous 90 grâce aux réductions. | Visuel — capture + `test_readability_budget.gd` |
| CA-07 | R8 | **Étant donné** le mode photosensibilité, **quand** 10 flashs sont demandés en 1 s, **alors** au plus 3 sont affichés et aucun en plein écran. | Logique — `test_photosensitive.gd` |
| CA-08 | R9 | **Étant donné** un coéquipier qui frappe à côté de moi, **quand** son finisher touche, **alors** mon écran ne tremble pas. | Intégration — `test_feedback_local.gd` (Alpha) |
| CA-09 | Edge | **Étant donné** une attaque de boss qui me vise hors champ, **quand** elle se prépare, **alors** une flèche apparaît au bord de l'écran du côté de l'attaque. | Visuel — capture |

## Visuels du combat (2026-11-15, Claude — à valider par Juan David)

> Demande de Juan David : « améliore les visuels », priorité au combat. Réglages : `assets/data/feedback.json` >
> `rim`, `slash`, `death_burst`. Tout est local et visuel (ADR-0005) ; rien ne touche la simulation.

- **Liseré des ennemis** (`src/vfx/rim_flash.gd`, `assets/shaders/rim_flash.gdshader`) : la préparation d'une attaque
  n'allume plus tout le modèle en aplat (qui effaçait la silhouette peinte et donnait des couleurs fausses : le Tireur
  devenait jaune pâle) ; seuls les bords s'allument, à la couleur sémantique du télégraphe (rouge corps à corps, vert
  acide tirs, orange Pétard). Un coup reçu fait briller les bords dans la couleur d'attaque éclaircie (`rim.hit_tint`), brièvement
  (`hit_time_mult` 0,8, retombé avant le coup suivant du combo) ; pendant une préparation, la couleur du télégraphe
  reste affichée et le coup n'en monte que l'intensité (code couleur, 2026-11-23). La passe
  n'existe que pendant l'effet (aucun coût au repos) et disparaît à la mort.
- **Entaille d'impact** (P3) : trait chauffé à blanc qui barre le point d'impact d'un coup direct du héros, à la
  couleur du type de dégât, plus long en critique.
- **Mort d'un ennemi** (P3, hors boss) : gerbe d'étincelles à la couleur du corps, éclat fissuré au sol et anneau
  blanc ; plus grand pour un Élite. Avant, le corps rétrécissait sans rien d'autre.
- Accessibilité : le flash de coup suit `flash_strength` (photosensibilité) ; les télégraphes (P1) ne sont jamais
  réduits ; entaille et mort passent par le budget de lisibilité.
- Captures : `production/qa/evidence/combat-etats-*` (gros plans avant / après) et `combat-fantassin-*` (combat réel) ;
  outils `tools/qa/capture_combat_etats.gd`, `tools/qa/capture_combat.gd`.

## Mort d'un ennemi : dissolution (2026-12-02, Claude — à valider par Juan David)

> Mission « Ennemis qui se dissolvent à la mort au lieu de disparaître d'un coup » (HANDOFF du 2026-11-22). Réglages :
> `assets/data/feedback.json` > `enemy_dissolve`. Code : `src/vfx/enemy_dissolve.gd`, `assets/shaders/enemy_dissolve.gdshader`,
> dépouille de `src/gameplay/enemies/enemy_animator.gd`. Local et visuel (ADR-0005) : l'ennemi lui-même est toujours
> libéré en 0,25 s (GDD IA ennemie), seule sa dépouille animée change. Hors boss.

- **Avant** : la dépouille jouait `death`, restait 0,35 s au sol puis s'enfonçait d'un bloc de 0,9 m.
- **Maintenant** : à `start_frac` (30 %) du clip `death`, pendant la chute, la matière part en gros morceaux irréguliers,
  **de la tête vers les pieds**. L'axe suit l'os le plus haut du squelette à chaque image : un corps couché part aussi
  de la tête. Un fil clair borde la découpe, teinté surtout de la couleur du corps (`body_mix` 0,85), donc jamais une
  couleur réservée. Derrière ce fil, une bande calcinée sombre étroite. Quelques braises pâles et un peu de suie
  montent. Le corps a disparu après `duration_s` (0,9 s) : 1,1 à 1,3 s après le coup mortel selon l'ennemi, contre
  1,7 à 2,1 s avant.
- **Règle de seuil** (shader et `EnemyDissolve.threshold`) : valeur d'un point
  `v = mix(bruit, 1 − hauteur relative, height_bias)`. Le point disparaît quand
  `v < mix(−(edge_width + char_width), 1, avancement)`. À 0, rien ne brûle ; à 1, tout est parti.
- **Lisibilité** : les braises et la suie sont en P4 (réduites puis coupées par le budget de lisibilité, absentes en
  qualité d'effets basse). Le fil clair reste fin et peu lumineux (`edge_energy` 0,8). La relecture DA indépendante a
  refusé deux passes : grain blanc saturé, puis croûte gris pâle et taches blanches en mêlée. Il ne doit jamais
  produire de taches blanches dans une meute.
- `enabled: false` rend l'ancien enfoncement (comparaison, repli).
- **Tests** : `tests/unit/vfx/enemy_dissolve_test.gd`.
- **Captures** : `production/qa/evidence/dissolution-2026-12-02/` (outil `tools/qa/capture_dissolution.gd`, avant /
  après, ligne et mêlée).

## Impacts riches et rendu peint (2026-11-22, Claude — à valider par Juan David)

> Priorité de Juan David : « Niveau rendu j'attends quelque chose du niveau de LoL. » Réglages :
> `assets/data/feedback.json` > `impact` et `assets/data/arena_layout.json` > `lighting_peint`. Local et visuel (ADR-0005).

- **Impact d'un coup du héros** (P3, `src/vfx/hit_impact.gd`, `assets/shaders/fx_hit_impact.gdshader`) : remplace le
  trait seul du 2026-11-15 par quatre couches — éclat en étoile (cœur blanc plafonné à `star_mix` pour que l'ennemi
  garde sa couleur de lecture), entaille en croissant tracée en travers du coup puis déchirée, onde brisée, lumière
  colorée de 0,14 s. Couleur : type de dégâts (feu orange, Faille violette, foudre bleue) ou énergie du héros pour un
  coup physique (`impact.hero_colors`). Coup lourd (critique, `heavy_tags`) : plus grand et plus lumineux ; coup de
  zone : sans entaille.
- **Plafonds** : `lights_max` lumières et `layers_max` panneaux vivants ; au-delà, seul l'éclat est dessiné. Le budget
  de lisibilité (R3) s'applique en plus.
- **Options vidéo** : « Rendu » (Classique = rendu d'avant le 22/11, Peint) et « Qualité des effets » (Basse : éclat +
  entaille ; Moyenne : + onde, lumière sur les coups lourds, contre-jour, lumière du héros ; Haute : + lumière sur tous
  les coups, SSIL, SSR, brouillard volumétrique, ombres douces).
- Critères d'acceptation ajoutés : `tests/unit/feedback/feedback_impact_test.gd`, `tests/integration/arena/arena_look_test.gd`.
  Captures : `production/qa/evidence/gfx-*-2026-11-22.png` (outil `tools/qa/capture_graphismes.gd`).

## Voir son héros dans la mêlée (2026-11-23, Claude — à valider par Juan David)

Priorité « jeu lisible et digne d'un AAA » (audit du 2026-11-21 : lisibilité 1,5/5). Présentation locale seulement
(ADR-0005), réglages `feedback.json > hero_readability` ; `enabled: false` rend l'ancien comportement.
- **R-M1 Contour** : le héros local est cerné de sa couleur de joueur en solo comme en coop (J1 blanc cassé), opacité
  `outline_alpha` (0,35) et épaisseur `arena_waves.json > player_outline.thickness` (0,6 cm). Jamais noir.
  Retours de Juan David du 2026-11-23 (« trop abusé », puis « réduis encore ») : 3 cm à 0,7 d'opacité, puis 1,2 cm
  à 0,5, puis 0,6 cm à 0,35. Ce n'est plus qu'un léger liseré qui détache le héros du décor.
- **R-M2 Silhouette** : là où un ennemi ou le décor cache un héros, sa forme reste visible (liseré de Fresnel de la
  couleur du joueur, remplissage presque nul). Coupée en qualité d'effets Bas.
- **R-M3 Caméra** : pression de la foule P = Σ (1 − d/rayon) sur les ennemis à moins de `radius` (4,5 m) ;
  w = clamp((P − start)/(full − start), 0, 1) avec start 1,5 et full 4,5 ; la caméra monte de 14° × w et recule de
  0,8 m × w, lissée (aller 2,5/s, retour 0,8/s), sans jamais sortir des bornes de tangage du joueur.
- **R-M4 Barres** : une barre de vie d'ennemi qui recouvre le héros à l'écran (marge 24 px) tombe à 10 % d'opacité.
- **R-M5 Chiffres** : chaque chiffre prend la première place libre près de sa cible (couloir de montée compris, 70 px
  au plus au-dessus, héros évité) ; montée 0,45 m au lieu de 1 m quand ce placement est actif.
- La répulsion entre ennemis (GDD IA ennemie R6, 1,2 m, serveur seulement) n'est pas modifiée.
Outil de contrôle : `tools/qa/capture_melee.gd` ; tests : `tests/unit/feedback/hero_readability_test.gd`,
`tests/integration/combat/hero_readability_melee_test.gd`.

## Attaques AAA (2026-11-23, Claude — à valider par Juan David)

Demande de Juan David : « des attaques de qualité digne d'un jeu AAA. Plus de 2,5D, des vrais effets travaillés »,
référence League of Legends, puis Diablo IV, Lost Ark et Path of Exile 2. Le Fantassin sert de héros modèle ; Sévère,
Brèche et Demain-9 suivront avec la même boîte à outils une fois le niveau validé en jeu.

- **R-A1. Volume, pas ruban.** Une entaille est un croissant plein (section en lentille), lisible de profil, de face
  et de dessus ; l'Estoc chargé et les lames de l'ultime sont des lances en volume. Rampe de couleur du héros : fond
  profond → couleur d'énergie → cœur blanc sur le tranchant.
- **R-A2. Couches d'un coup.** Lame d'énergie, traîne lumineuse en retard, distorsion de l'air (qualité moyenne et
  haute), étincelles étirées dans le sens de la vitesse, braises qui restent, lumière brève. Coups lourds : onde de
  choc qui déforme l'image (jamais d'anneau coloré, réservé aux télégraphes ennemis), fumée animée, débris éclairés.
- **R-A3. Impact sur l'ennemi.** Éclat en étoile et gerbe d'étincelles à la couleur du coup ; l'entaille plate du
  2026-11-22 est réduite et réservée aux coups lourds (en grand, elle cachait l'ennemi). Le corps touché bascule dans
  le sens du coup puis se redresse avec un rebond (`hit_react`), plus fort sur un coup lourd ; pas sur les boss.
- **R-A4. Son en couches.** Souffle de la lame au départ du coup, puis à l'impact : transitoire de métal, choc du
  corps, grave, queue d'énergie. Sons par héros (`heroes/<héros>.json > sfx`), variantes multiples, tintement de
  critique commun (`combat_events.crit`).
- **R-A5. Présentation seulement** (ADR-0005) : rien n'écrit dans la simulation ; les gerbes réutilisent un réservoir
  plafonné (10 émetteurs par type), le surplus est omis.

- **R-A6. Taille mesurée (2026-11-24).** Retour de Juan David : les premières entailles étaient « assez énormes ».
  Largeur et épaisseur réduites d'environ un tiers ; une entaille ne grossit qu'avec la portée gagnée par les augments
  (`slash_aaa > reach_growth` : 70 % du gain de portée reporté sur la taille, plafonné à ×1,8).
- **R-A7. Poses fabriquées.** Quand le modèle n'a pas le clip d'un coup, la pose est construite à partir de cibles
  (mains, pieds, sens de la lame) par `src/gameplay/player/pose_builder.gd` : estoc plongeant du Fantassin
  (`heroes/fantassin.json > poses > plunge` : lame armée vers le sol pendant la chute, puis plantée, un genou à terre).

- **R-A8. Lame boomerang et dash (2026-11-24).** La lame vole inclinée (à plat, elle n'était qu'un trait depuis la
  caméra de jeu), entourée de croissants d'énergie en volume qui tournent avec elle ; elle sème des braises, éclate
  au demi-tour et dans la main à la réception ; le lancer trace une courte entaille. Dash : lance d'énergie dans
  l'axe, fumée et étincelles en particules. Les images rémanentes (`hero_ghost.gdshader`, tous les héros) deviennent
  un liseré lumineux sur un corps presque transparent : les fissures qui couvraient tout le corps donnaient un rendu
  « fil de fer ».

- **R-A9. Une identité sonore par héros (2026-11-24, revue le 2026-11-25).** Le son d'un héros dit qui il est,
  pas seulement ce qu'il fait. Fantassin : acier, souffle de lame, énergie qui crépite. Sévère : **le feu d'abord** —
  boules de feu qui passent (lancers, éclats, glissade), flammes qui éclatent (impacts), déflagrations (séparation
  des croissants, Frappe céleste), souffle de lance-flammes et brasier (Couronne, ultime), torche qui prend (Sceau,
  coup chargé), braises qui crépitent ensuite. Le côté sombre n'est qu'un fond grave sous les gros sorts ; le velours
  de la robe ne s'entend que sur ses déplacements. **Aucun son fabriqué pour un héros** : pas d'oscillateur, pas de
  note accordée, pas de bruit généré. Retours de Juan David : 1er jet (feu de forge en synthèse) « ne correspond pas
  trop au personnage » ; 2e (cloches de verre en synthèse) « on dirait des sons pour des jeux en pixels » ; 3e (prises
  réelles, mais verre, gong et tonnerre autant que le feu) « ça ne fait pas assez feu, on est à côté de la plaque ».

Réglages : `heroes/fantassin.json > vfx` (`style`, `slash_aaa`, `thrust_aaa`, `plunge_aaa`, `moulinet`, `boomerang`,
`dash_aaa`, `finisher`, `ultimate`), `poses` et `sfx` ;
`feedback.json > impact > aaa` et `hit_react`. `vfx > style` = "peint" rend les effets du 2026-11-22 pour comparer.

### Sévère (2026-11-24, Claude — à valider par Juan David)

Langage : **le feu qui tient en volume**. Rampe rouge sombre → orange de feu → jaune pâle (couleur des dégâts de feu).
Aucun métal, aucun cyan : rien ne doit rappeler le Fantassin.

- **R-A6. Flammes en volume.** Toute flamme de Sévère est une langue tordue pleine (`fx_meshes.gd > flame_tongue`,
  shader `fx_fire_volume`) qui jaillit du pied, monte, puis s'érode de la pointe vers le pied ; plus aucun panneau plat
  tourné vers la caméra. Les grandes flammes (colonne de l'éruption, cœur du front de l'ultime) portent une brume de
  chaleur (`fx_heat_haze`, qualité moyenne et haute).
- **R-A7. Traînes en tube.** Croissants, éclats de l'Éventail, flammèches et tessons, dash et attaque en dash laissent
  une traîne de feu en tube (`fx_trail.gd`) qui suit l'objet et s'amincit quand il ralentit : au repos, les croissants
  n'en ont presque plus.
- **R-A8. Pièces du kit.** Lancer : flamme brève au poing. Touche : langue qui lèche dans le sens du coup. Finisher :
  chaque croissant s'ouvre en croissant de feu plein (volume + traîne + distorsion) avec une petite onde de choc.
  Attaque en dash : comète (lance de feu pleine sur la longueur de la ruée). Coup chargé : une flamme couchée dans
  l'axe de chaque éclat, éclats en comètes. Attaque aérienne, Envol de braise, détonation du sceau : éruption (colonne
  tordue, langues qui jaillissent vers l'extérieur, onde de choc, éclats de dalle, suie). Sceau : tache roussie au bord
  rongé et flammes éparses, jamais une couronne régulière. Ultime : une **vraie couronne** de pointes de feu au-dessus de
  sa tête pendant la préparation, puis un front de flammes couchées vers l'avant ; l'éventail orange au sol est retiré.
- **R-A9. Sons.** Prises de son réelles de feu (Freesound CC0 et CC BY 4.0, BigSoundBank CC0 ; liste dans
  `tools/audio/severe_sources.json`), montées par `tools/audio/build_severe_sfx.py` (découpe, transposition, filtres,
  grésillement calé sur l'enveloppe de la flamme, réverbération de cour — aucune synthèse) ; contrôle au spectre par
  `tools/audio/check_attack_sfx.py`.

Réglages : `heroes/severe.json > vfx > style` et `vfx > aaa`, `sfx`.

### Brèche (2026-11-24, Claude — direction donnée par Juan David en cours de session, à valider en jeu)

Juan David : « j'aimerais bien que Brèche ait un kit plus noble et réserve tout l'aspect vraiment très Faille à un
futur personnage », « il me fait vraiment penser à Galio dans LoL : une sorte de rempart pour un royaume, un vrai
protecteur », puis, devant une première version en pierre de taille (dalles, merlons, tours) : « j'aime pas les
remparts en vrai… voyons plutôt une vague d'énergie provoquée par ses remparts volants à lui ». Langage : **ses
remparts volants libèrent des vagues d'énergie**. Rampe : frange améthyste sombre → lumière ivoire (#EDE3CF) → blanc
chaud. Le violet ne reste qu'en frange et en reflets de gemme ; pas d'or (récompenses), pas de bleu clair (trop proche
du cyan du Fantassin). Les déchirures noires et les cristaux de la Faille sont réservés au futur héros de la Faille ;
la pierre qui sort du sol est écartée.

- **R-A10. Vague d'énergie en volume.** Un front en arc PLEIN (`fx_meshes.gd > crescent_volume`, shader
  `fx_energy_wave` : front lumineux, corps qui se défait en filets, bouts fondus), **dressé à mi-hauteur** (0,55 m),
  qui s'élargit depuis le point d'impact et se défait ; un second front plus fin le suit en écho. Jamais posé au sol
  (ce n'est pas un anneau de télégraphe). Plafond `wave > max_waves` (moitié en qualité d'effets basse).
- **R-A11. Jamais vers la caméra.** Une vague centrée sur le héros part dans un éventail de ±100° tourné à l'opposé de
  la caméra du joueur local : elle ne passe jamais entre la caméra et le héros. Les dégâts, eux, restent sur tout le
  disque (présentation seulement).
- **R-A12. Pièces du kit.** Lancer (combo) : croissant de lumière en volume qui balaie du flanc vers l'avant, à hauteur
  de buste, avec traîne et distorsion ; finisher : les deux bras. Rempart qui vole : traîne de lumière en tube + front
  de force en volume. Touche du combo : éclat, étincelles ivoire, éclats de pierre, reflets améthyste, et une petite
  vague qui part de la cible vers l'avant (rien entre elle et le héros). Convergence du finisher, attaque en dash,
  Bond du bélier : vague depuis le point d'impact. Chute du rempart : vague sur le cercle + vague étroite qui court en
  ligne devant lui. Poussée : front de force qui part jusqu'à la portée + vague dans l'éventail du coup. Garde :
  bouclier d'énergie en ogive (deux arcs pleins, la forme de ses remparts joints) devant un voile ivoire discret.
  Citadelle : pendant la préparation, deux arcs d'énergie tournent autour de lui en se resserrant (éclat ivoire, plus
  de teinte violette sur son corps) ; au déclenchement, la grande vague déferle à 8 m. Bélier (dash) : front de
  lumière devant le buste, traîne sur le corps ; les images rémanentes communes sont coupées (ses grands remparts
  couvraient le bas de l'écran).
- **R-A13. Sons (2026-11-25).** Prises de son réelles uniquement (BigSoundBank, CC0 ; règle R-A9), montées par
  `tools/audio/build_breche_sfx.py` : souffle lourd d'une masse lancée, acier lourd qui résonne, pierre qui se fend,
  grondement ; contrôle au spectre par `check_attack_sfx.py`. Branchés par `heroes/breche.json > sfx` (`swing`,
  `finisher`, `impact`, `thrust`, `plunge`, `quake`, `parry`, `guard`, `skill_throw`, `dash`, `ult_windup`,
  `ult_release`) ; la touche d'un rempart a un son. Le son ne dépend pas de `vfx > style`. Une version « pierre qui se
  soulève » (2026-11-25, tâche planifiée) a été écartée par Juan David au profit des vagues ; ses sons sont gardés.

Réglages : `heroes/breche.json > vfx > style` et `vfx > aaa`, `sfx`.

### Demain-9 — Piqué (2026-11-24)

À la première touche, le rebond soulève un bouquet d’éclats d’argent près du contact. Les éclats se figent un instant, puis se rétractent. Un Piqué qui se termine au sol ajoute une brève déformation de l’air au ras du sol. La qualité basse garde trois grands éclats au lieu de six et coupe cette déformation. Le rendu Classique garde son effet d’origine.

### Force de frappe et sons, revue des 4 héros (2026-11-25, demande de Juan David)

Demande : « fais une revue des attaques de tous les persos pour qu'elles soient dignes d'un jeu AAA […] la qualité,
la sensation de force de frappe, les bruits ». Audits indépendants (game feel, son) avant corrections.

- **R-F1. Hiérarchie d'arrêt sur image** (`feedback.json > hitstop_ms`) : projectile 30 ms < coup léger 45 < coup
  lourd 90 < ultime 110 (l'ultime valait 60, moins qu'un coup lourd). Toujours local (corps, caméra, cible), dans le
  budget de 120 ms par seconde ; aucun ralenti.
  *(2026-12-04, audit point 74 : valeurs historiques de cette revue ; `feedback.json` fait foi aujourd'hui : coup
  léger 50, lourd 80, critique 90, finisher 100, ultime 110, projectile 30 ms, budget 160 ms par seconde.)*
- **R-F2. Sévère et Brèche frappent aussi** : leurs coups passaient par le kit sans aucun arrêt sur image ni secousse.
  `roster_kit.gd > impact_feel` : croissant qui touche = projectile, finisher = lourd, Couronne = ultime ; rempart qui
  percute = léger, convergence / compétence / attaque en dash / chute = lourd, Citadelle = ultime (une fois par onde).
  Éclats de l'Éventail : arrêt de projectile et son de touche (ils étaient muets).
- **R-F3. Coups lourds partagés** : l'attaque en dash et le coup chargé de tous les héros sont des coups lourds (arrêt
  « heavy », secousse de finisher), comme le dit déjà `heavy_tags`. Secousse légère 0,25 → 0,35 (2 cm, invisible),
  finisher 0,55, ultime 0,85.
- **R-F4. Son de touche du héros partout** : l'attaque en dash et les coups en ruée jouaient le « hit » commun ; ils
  jouent `sfx > impact` du héros. Le coup chargé ne double plus son souffle d'un son de dash commun. Critique +3 dB.
- **R-F5. Demain-9 a ses sons** (`tools/audio/build_demain_sfx.py`, prises réelles BigSoundBank) : coup de pied qui
  part, touche sèche, finisher à échos, glissade, coup chargé, Piqué, pleine charge, échos, ultime (le plus fort du
  kit ; l'ancien était le plus faible de tous). Branchés par `heroes/demain_9.json > sfx`.
  **Refaits le 2026-11-25 au soir** (retour de Juan David : « des couinements de jouets » ; « l'idée était bien […] un
  jeu avec le temps, les dashs, le retour ») : plus aucune prise « jouet » ni « cartoon ». Les anciens montages (dash
  balayé et accroché, retour inversé ponctué d'un tic) servent de couche de fond, relus depuis l'historique git ; le
  temps est manipulé sur la prise elle-même (bégaiement, bande qui ralentit ou accélère, lecture à l'envers, frappe qui
  se répète). Départ de la compétence (`demain_saut`) et retour à l'ancre (`demain_retour`) ont leurs propres sons.
- **R-F6. Impacts au sol des héros sans anneau ni fissures** (2026-11-25, retour de Juan David : « cette espèce de
  cercle avec des fissures, c'est pas beau ») : `Fx.ground_hit` (onde d'air au ras du sol, bouffée de poussière, lueur
  douce désaturée ; réglages `feedback.json > ground_hit`) remplace tous les `Fx.ring` courts et `Fx.impact` du code
  des héros (arrivées sur l'arène comprises), et la marque au sol de la mort d'un ennemi. Le rebond du Piqué de Demain-9, en l'air, ne marque plus le
  sol : des éclats de temps partent du point de contact. Le liseré de l'onde d'air (shader `fx_shockwave`) passe de
  0,18 à 0,08. Restent des anneaux : les télégraphes et explosions ennemies, et trois anneaux longs côté héros
  (préparation d'ultime, zone d'atterrissage de Sévère en rendu « peint »). Verrou : `ground_hit_test.gd`.
- **R-F7. Arrivée, mort et relève jouées par le squelette** (2026-11-25 au soir, retours de Juan David sur #102 :
  « le personnage s'aplatit complètement en 2D sur le sol », « il s'écrase et rebondit, il n'y a pas de vraie
  animation ») : le corps du héros n'est plus jamais mis à l'échelle pour simuler un mouvement (ni aplati à la mort, ni
  écrasé à l'atterrissage, ni gonflé à l'émergence). Chaque phase (`arrival`, `death`, `respawn`, `revive`) est un clip
  de squelette cuit au chargement (`hero_sequence.gd`) à partir de poses clés des données (`heroes/<id>.json >
  entrance > poses, keys`) : images des clips du modèle, poses fabriquées par cinématique inverse, clips rejoués à
  l'envers. Le corps ne reçoit qu'un décalage pendant une chute, une émergence ou une glissade, quand les jambes jouent
  la réception. Fantassin : chute lame pointée, genou à terre et lame plantée, relevé ; Sévère : descente en lévitation
  bras ouverts, robe qui flotte, pose ; Brèche : émerge de la Faille dans la coquille de ses remparts qui s'ouvrent ;
  Demain-9 : glissade puis freinage accroupie. Mort : le clip de mort du modèle, corps couché en volume jusqu'à la
  réapparition (remparts de Brèche posés au sol). Relève : Fantassin se redresse sur sa lame, Brèche est relevée par ses
  remparts, Sévère et Demain-9 rejouent leur chute à l'envers (braises, rembobinage). Relève non interrompue par les
  coups ; bouger après `cancel_from` rend la main. Pas de ralenti (ADR-0005). Verrous : `entrance_rules_test.gd`,
  `hero_entrance_test.gd`.
- **R-F8. Caméra de séquence** (2026-11-25, demande de Juan David : « que la caméra les suive, qu'on les voie de face
  [...] puis qu'elle se mette directement en position » ; « pour la mort, la caméra s'élève pour montrer le personnage
  d'en haut [...] avec un zoom peut-être léger » ; ADR-0017) : pendant une séquence R-F7 du héros LOCAL, une seconde
  caméra (`src/gameplay/camera/sequence_camera.gd`, modèle pur `shot_rules.gd`) joue un plan décrit en données
  (`heroes/<id>.json > entrance > camera`, plans communs `feedback.json > sequence_camera > defaults`), puis rend
  l'image par un raccord exact sur la caméra de jeu, qui continue de vivre derrière (souris, épaule, murs).
  **Arrivée** : Fantassin — plan bas de face vers le ciel, la caméra suit la chute, poussée et secousse brève à
  l'impact, orbite de face vers le dos pendant qu'il se relève ; Sévère — grande grue qui descend avec elle dans la
  braise, orbite vers son dos pendant qu'elle se pose ; Brèche — ras du sol face à la Faille, poussée lente, secousse
  et recul quand les remparts s'ouvrent, passage par-dessus l'épaule ; Demain-9 — travelling latéral qui suit la
  glissade avec un léger retard, claquement au freinage, raccord derrière. Le raccord se termine **au tick même** où
  le verrou `lock_s` s'achève (jamais avant, jamais après) ; le verrou ne se décompte pas tant que l'arrivée attend
  derrière l'écran de chargement. **Passer l'arrivée** : attaque ou dash après `skip.min_s` s visibles ; le verrou
  tombe à `skip.blend_s` s, le héros file vers sa pose finale, la caméra raccorde dans ce temps. **Mort** : la caméra
  part de la caméra de jeu, s'élève en grue jusqu'à une plongée presque verticale (74°) avec une poussée et une dérive
  lente, sans contre-plongée ni ralenti ; étalonnage local (désaturation, vignette, ombres froides, fondu sans
  flash) ; tenue sur le corps jusqu'à la réapparition ou la relève. **Coop** : plan plus court et vue large qui garde
  le corps et l'allié vivant le plus proche dans le cadre ; si l'allié se trouve entre l'objectif et le corps, la
  caméra tourne (amortie) pour le laisser sur le côté ou derrière (`coop.ally_clear_deg`, 2026-11-26). Le corps est
  cadré dans le bas de l'image, sous le décompte « Réapparition dans… » du HUD (2026-11-26). **Réapparition / relève** : la caméra redescend de la
  plongée vers la caméra de jeu (coupe franche si le héros réapparaît loin du corps) ; le joueur a la main tout de
  suite : s'il bouge ou frappe, le raccord se termine en `input_return_s`. **Confort** : rayon de la cible vers la
  caméra sur les calques du décor (jamais à travers un mur), hauteur minimale, roulis ≤ 4°, lacet ≤ 260 °/s.
  **Accessibilité** (Options > Jeu > « Plans cinématiques ») : Complets (défaut), Réduits (mouvements courts vers la
  pose de jeu, ni orbite, ni roulis, ni secousse), Désactivés (la caméra de jeu reste en place, la séquence du héros
  se joue) ; secousse × « Secousse de l'écran ». **Coop** : seul le héros local a cette caméra ; un allié qui arrive
  ou meurt ne déplace jamais la caméra des autres. Verrous : `tests/unit/feedback/shot_rules_test.gd`,
  `tests/integration/controller/sequence_camera_test.gd` ; captures `tools/qa/capture_entrance.gd` (préfixe
  `camera`, ligne RACCORD).

### Plans de caméra d'ultime (2026-11-25, demande de Juan David)

« Lorsqu'elle charge son ultime, j'aimerais avoir un jeu de caméra [qui] pourrait zoomer vers elle le temps du cast
puis dézoomer d'un coup lorsqu'elle frappe. La caméra aurait alors une sorte de distorsion. »

- **R-C1. Plan d'ultime** (`src/gameplay/player/cast_camera.gd`, modèle pur testé) : pendant la préparation, la
  caméra se resserre (champ de vision et distance) ; à la frappe, éjection en 0,08 s plus large que la normale, puis
  retour en 0,5 s. Réglages par héros : `heroes/<héros>.json > vfx > aaa > ult_camera` (absent = pas de plan).
  Sévère en premier (Couronne ardente).
- **R-C2. Coup de lentille** (`src/vfx/screen_punch.gd`, shader `fx_screen_punch`) : pincement de l'image vers
  l'héroïne et bords assombris pendant la préparation ; à la frappe, poussée en tonneau, onde qui part d'elle et
  séparation des couleurs, qui retombent en 0,34 s. Calque sous l'interface (le HUD n'est pas déformé en Forward+ ; en
  rendu Compatibilité, le HUD garde un léger reflet coloré pendant 0,3 s).
- **R-C3. Confort et coop** : caméra du joueur qui lance seulement (jamais celle d'un coéquipier), mis à l'échelle par
  la secousse des options (0 % = aucun mouvement de caméra), coupé à la mort ; aucun ralenti.

## Impact commun et télégraphes (2026-11-26, demande de Juan David — à valider en jeu)

> Objectif : télégraphes ennemis lisibles depuis la caméra de jeu, avec plusieurs ennemis à l'écran ; impact commun
> sur chaque coup touché ; son d'impact en 2 couches par type d'ennemi. Hors périmètre : attaques et sons du
> Fantassin, kits de Sévère, Brèche et Demain-9 (aucun de leurs fichiers n'est modifié).

- **R-I1. Impact commun** (tout coup d'un héros qui fait des dégâts à un ennemi, hors boss et dégâts sur la durée) :
  flash (existant : `flash.enemy_s`, `rim`), bascule (existant : `hit_react`), **recul visuel** du corps dans le sens
  du coup avec un petit sursaut vertical, puis retour (`feedback.json > hit_common > recoil`,
  `src/core/feedback/hit_recoil_model.gd`), et **particule courte** (`sparks`) passée en P3 (`particle_priority`).
  Formule : `recul = dir_plat × a + HAUT × a × lift`, `a` = light 0,08 / heavy 0,15 / area 0,06 m (× `elite_mult`
  0,5 pour un Élite), plafonné à `max_m` 0,2 ; aller `in_s` 0,04 s, retour `back_s` 0,16 s avec rebond.
  Le sursaut existe parce que la caméra est derrière le héros : un recul seulement « vers l'arrière » est en
  profondeur et se voyait à 0,7 px (mesure du 2026-11-26) ; avec `lift` 0,6 : 4 à 6 px.
  Présentation seule (ADR-0005) : la position simulée, la collision et le `knockback` ne bougent pas ; rien n'est
  écrit pendant un arrêt sur image (corps en `top_level`).
- **R-I2. Son d'impact en 2 couches par type** (`audio.json > enemy_impacts`, `audio_service.gd > impact_layers`) :
  « claque » (matière) + « masse » (poids), fichiers existants seulement, transposés (`pitch`) et coupés court
  (`length_s`, `fade_s`). Faucheur : lame et os (`blade_catch`) + choc sourd ; Tireur : coquille qui tinte
  (`reflect`) + choc léger ; Tank : plaque d'armure (`shield_block`) + poids (`boss_slam` coupé à 0,35 s) ; Pétard :
  tôle creuse (`fuse_beep` grave) + souffle étouffé (`explosion` coupé à 0,16 s, −19 dB). Priorité 4 : ne passe
  jamais devant les sons des héros. Spectre des mélanges : Tank le plus grave (72 % sous 200 Hz), Tireur le plus clair
  (centroïde 6,2 kHz). Non écouté dans le cloud (pas de sortie son).
  **Remplacé le 2026-12-09 (audit AAA, constat 15)** : les deux couches sont désormais des prises CC0 propres aux
  ennemis, 3 variantes chacune (`enemy_<type>_hit_N`, `enemy_<type>_body_N`), plus une mort par type
  (`audio.json > enemy_deaths`) et une vocalisation jouée avec la préparation (`enemy_vocals`) ; plus aucun son du
  héros transposé (test `tests/unit/audio/enemy_sound_identity_test.gd`).
- **R-I3. Audit des télégraphes** (outil `tools/qa/capture_telegraphes.gd` + `mesure_telegraphes.py`) : télégraphe =
  couleur sur le corps seulement, un son commun aux 4 types ; rien au sol (portée, cône, rayon, visée) ; à un tiers de
  la préparation du Faucheur, 2 à 5 % de ses pixels dans la teinte du télégraphe ; en fin de préparation, aplat de
  couleur qui efface la silhouette ; pas de signal « esquive maintenant » ; ennemis cachés derrière le héros ; flèche
  hors champ (`telegraph.offscreen_arrow_px`) non utilisée. Deux options proposées (A : marques au sol qui se
  remplissent ; B : silhouette et rythme). **Décision de Juan David (2026-11-26) : pas de refonte des télégraphes.**
  Trop de travail pour peu d'utilité dans un jeu « facile à prendre en main, difficile à maîtriser » : le joueur
  apprend à lire les mouvements des ennemis. Les télégraphes actuels restent tels quels ; ne pas reproposer de
  marques au sol pour les ennemis communs sans sa demande.

## Attaques ennemies pesantes et caméra (2026-11-26, demande de Juan David — à valider en jeu)

- **R-W1. Anticipation** (préparation) : le modèle de l'ennemi recule le buste et se ramasse, le gros du geste en fin
  de préparation (`pose = −lean_back × t²`, `crouch × t²`) ; le Pétard tremble sur sa mèche. Faucheur 14° / 12 cm,
  Tank 16° / 15 cm, Tireur 6° / 5 cm.
- **R-W2. Frappe et arrêt de frame** : bascule vers l'avant en 1/40 s (Faucheur 22°, Tank 20°, Tireur −10° = recul du
  tir) ; quand le coup touche un héros, le geste de l'attaquant se fige `hit_hold_s` (70 ms, Tank 100 ms).
- **R-W3. Récupération** : l'ennemi reste penché (`recover_lean` × frappe) pendant `recover_hold` de sa récupération,
  puis se redresse en douceur ; le clip d'attaque est ralenti à `recover_rate` (0,75, Tank 0,6).
  Réglages : `feedback.json > enemy_weight` (`enabled: false` = ancien comportement). Présentation seule : seules la
  pose du nœud `Model` et la vitesse du clip changent, jamais les durées de l'IA ni la position simulée.
  Héros non touchés (décision de Juan David : ennemis seulement).
- **R-W4. Secousse des gros impacts ennemis proches** : `Feedback.shake_near` (claque du Tank 0,3 sous 8 m, explosion
  du Pétard 0,5 sous 12 m), `trauma × (1 − d / rayon)²`, héros local seulement ; remplace la secousse fixe 0,4 du
  Pétard. Les gros coups des héros secouaient déjà (`shake > finisher`, `ultimate`) ; le cadrage en combat de groupe
  est déjà assuré par R-M3 (la caméra monte et recule quand la foule se resserre).

## Zones de dégâts des boss AAA (2026-12-08, demande de Juan David — à valider en jeu)

Demande : « les zones de dégâts des boss sont encore très primitives ; on cherche du AAA ». Présentation seule
(ADR-0005) : la géométrie touchée reste `BossZones.in_*` / `HitQuery`, les durées de préparation ne changent pas.

- **R-Z1. Matière de l'élément** : la marque n'est plus un aplat. Son motif d'énergie suit le code couleur de l'art
  bible, choisi d'après la teinte (`TelegraphDecal.pattern_for`) : rouge du corps à corps et orange du feu et des
  explosions → le sol se fend (fissures incandescentes qui s'allument derrière le front) ; vert acide → bulles qui
  gonflent et crèvent ; violet de la Faille (et bleu de la foudre) → cercles gradués en tirets qui tournent.
- **R-Z2. Direction du coup** : des ondes fines convergent vers le centre d'un disque (là où le coup tombe), partent
  du boss sur une couronne ou un cône, et des chevrons avancent dans le sens d'un couloir.
- **R-Z3. Volume** : un rideau de lumière vertical sur tout le pourtour monte avec la préparation (30 % → 100 % de
  `curtain_h`, 0,9 m) : la zone se lit depuis la caméra de jeu même quand des ennemis la couvrent.
- **R-Z4. Bord vivant** : double bord (cœur blanchi + halo, ligne fantôme en tirets à 0,32 m), qui grésille ; front de
  la jauge irrégulier ; pulsation finale inchangée.
- **R-Z5. Le coup tombe** : une marque libérée avec une jauge ≥ `release_from` (0,9) flambe puis se consume par plaques
  en `release_s` (0,4 s), sur une copie locale jamais répliquée (la marque elle-même part tout de suite, chez l'hôte
  et chez l'invité, qui joue la même fin). Une attaque interrompue avant s'efface d'un coup : jamais de faux impact.
  Mode photosensible : éclat × `photosensitive_flash_mult` (0,3).
- Réglages : `feedback.json > telegraph > decal` (`pattern_*`, `flow_*`, `ghost_*`, `curtain_*`, `release_*`).
  Captures : `production/qa/evidence/zones-boss-2026-12-08/` (`tools/qa/capture_zones_boss.gd`).

### Lumière du Sceau de braise de Sévère (2026-12-08, demande de Juan David)

« La lumière doit être en rapport avec ce qui se passe à l'écran, pas juste un truc qui s'allume. » Avant : un éclair
bref à chaque pulsation et un plus fort à la détonation, rien entre deux, rien à la pose. Maintenant
(`src/vfx/seal_light.gd`, `heroes/severe.json > vfx > seal_light`) une lumière tenue vit avec la tache de braise :
elle jaillit avec la colonne de la pose, vacille avec les flammes basses, claque à chaque pulsation, **chauffe d'un
cran par pulsation tombée** (comme la détonation qui grandit avec elles), puis refroidit avec la tache ; la détonation
garde son éclair. Rien en qualité d'effets basse (retour à l'éclair par pulsation) ; en mode photosensible, ni
vacillement ni gros à-coups.

## Open Questions

1. Faut-il un léger **ralenti** (pas un arrêt) au kill d'un boss et à la victoire ? (visuel local uniquement)
2. Niveau de secousse par défaut : 100 % ou 70 % ?
3. Chiffres de dégâts désactivables entièrement (certains joueurs préfèrent sans) ?
