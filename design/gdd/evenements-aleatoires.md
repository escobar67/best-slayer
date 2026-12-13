---
status: draft
date: 2026-11-08
source: docs vision-du-jeu / gdd-best-slayer-v0 §10
verified-by: —
---

# Événements aléatoires (15)

> **Status**: Draft — conçu en session autonome le 2026-11-08, à valider par Juan David
> **Author**: Juan David + Claude (rôle : game-designer)
> **Palier**: Vertical Slice
> **Implements Pillar**: Pilier 2 — Le hasard au service du joueur ; Pilier 5 — Rejouabilité

## Summary
Entre les vagues (et parfois pendant), l'arène propose des **événements** : un lieu, un marchand, un pacte, une anomalie. Chaque événement offre un **choix risque/récompense** ; il ne s'impose jamais.

## Overview
Le `EventDirector` (serveur) tire, à la graine (flux `events`), des événements dans un catalogue de données (`events.json`) à des moments fixés par le planning de la partie (une fenêtre toutes les 2 à 3 vagues). Un événement est soit un **point d'intérêt** physique dans l'arène (autel, marchand, faille), soit une **anomalie** temporaire (règle étrange pendant 60 s).

## Player Fantasy
**« Je tente ? »** — un pari qui peut faire basculer la partie, jamais une taxe obligatoire.

## Detailed Design

### Core Rules
1. **Fréquence** : une fenêtre d'événement après les vagues 3, 6, 9, 12, 15, 18 (données) ; chaque fenêtre tire 1 événement parmi ceux débloqués (poids, `min_wave`).
2. **Catalogue initial (5)** : *Autel du Pacte* (sacrifier des PV max contre un objet puissant), *Marchand Louche* (objets à prix cassé, parfois maudits ; il ment), *Faille Instable* (portail vers une zone de butin chronométrée), *Convoi Écrasé* (piller vite/risqué ou escorter long/mieux payé), *Anomalie* (60 s de règle bizarre).
3. **Optionnel** : tout point d'intérêt reste au sol 60 s avant de disparaître ; l'ignorer n'a aucune pénalité.
4. **Pas d'événement pendant un boss** ni pendant l'écran d'amélioration.
5. **Récompenses via les systèmes existants** : objets par `LootOffer` (rareté minimale), monnaies (Monnaies & matériaux, 20), modificateurs `event:<id>` dans le StatBlock. Aucun nouveau canal de puissance.
6. **Malédictions** : un objet maudit est un objet avec un **inconvénient** (modificateur négatif sous la source `item:<id>`) clairement affiché à l'achat — « il ment » ne concerne que le ton du marchand, jamais les chiffres affichés.
7. **Coop** : l'événement est partagé ; chaque joueur décide pour lui (Autel) ; le butin de la Faille est individuel.
8. **Reproductibilité** : événements, lieux et récompenses tirés à la graine (flux `events`, sous-flux par événement).

### States and Transitions
`Planifié` → `Apparu` (point d'intérêt visible) → `Utilisé` / `Expiré` → `Retiré`. L'Anomalie : `Annoncée` (3 s) → `Active` (60 s) → `Terminée`.

### Interactions with Other Systems
Gestion de partie (9) : planning et pause/sauvegarde. Objets (8) : offres. Monnaies (20) : paiements/gains. Stats (4) : sacrifices et bonus. Arène procédurale (16) : emplacements des points d'intérêt. HUD : notifications. Hasard (2).

## Formulas
**F1 — Prix du Marchand** : `prix = prix_base(rareté) × (1 − remise)`, remise ∈ [0,3 ; 0,6], malédiction avec probabilité `p_curse = 0,25`.
**F2 — Autel** : PV max sacrifiés `= 10 % × (1 + niveau_pacte)` (max 30 %), objet de rareté ≥ épique.
**F3 — Faille** : durée 25 s, `n` coffres `= 3 + vague/5`, danger = ennemis supplémentaires `budget × 0,5`.
**F4 — Anomalie** : durée 60 s, une règle du catalogue (ennemis explosifs, gravité inversée…).

## Edge Cases
- Héros mort pendant un événement : l'événement continue pour les vivants, expire normalement.
- Pas assez de monnaie : le choix est grisé avec la raison.
- Autel : on ne peut pas sacrifier sous 50 % de PV max restants ; la ligne reste lisible.
- Suspension de partie : événements actifs sauvegardés avec leur temps restant (ou retirés si la suspension n'est autorisée qu'entre vagues, supposé).

## Dependencies
**Amont** : Gestion de partie (9), Objets (8), Hasard (2). **Aval** : Monnaies (20), HUD, Sons.

## Tuning Knobs
Fenêtres, poids, `min_wave`, remises, `p_curse`, durées — `events.json`.

## Visual/Audio Requirements
Colonne de lumière visible de loin pour un point d'intérêt ; son d'apparition distinct ; anomalie : bandeau + teinte d'écran légère.

## Game Feel
Prise de décision rapide (< 10 s) ; jamais de fenêtre de dialogue bloquante en plein combat (le choix se fait au contact, partie en cours, sauf Autel qui ouvre un panneau pause en solo).

## UI Requirements
Indicateur au bord de l'écran (flèche de danger réutilisée en couleur « intérêt ») ; panneau de choix à trois lignes max.

## Cross-References
`design/gdd/gestion-de-partie.md`, `design/gdd/objets-et-raretes.md`, `design/gdd/hasard-a-graine.md`.

## Acceptance Criteria
| ID | Critère | Preuve |
|---|---|---|
| CA-01 | Même graine ⇒ mêmes événements, emplacements et récompenses. | Logique |
| CA-02 | Aucun événement pendant un boss. | Intégration |
| CA-03 | Un objet maudit affiche son inconvénient avant l'achat. | Intégration |
| CA-04 | Ignorer un événement ne coûte rien. | Intégration |
| CA-05 | Autel : refus sous le plancher de PV. | Logique |

## Implémentation (2026-11-12, Claude, session autonome — décisions à valider)
Premier lot jouable : `EventDirector` (serveur, flux `events`), données `assets/data/events.json`, **Autel du Pacte** et
**Anomalie** (deux règles : *Apesanteur*, *Rage du Sang*), puis **Marchand Louche**. Faille Instable et Convoi Écrasé restent à faire.
**Convoi Écrasé (2026-12-03, Claude, décisions à valider)** : point d'intérêt (épave + colonne d'or) qui reste 75 s.
[Interagir] = **piller** : `20 + 4 × vague` or tout de suite, puis une **embuscade** de `2 + vague / 3` ennemis (max 6,
Faucheurs et Tireurs) annoncée autour de l'épave. **Escorter** : tant qu'un héros vivant reste à moins de 5 m, le convoi
avance de 0,5 m/s vers le centre ; au bout de 14 m, chaque héros vivant reçoit le double de l'or du pillage et une
offre d'objets. On peut piller en pleine escorte. Ignoré : il disparaît sans coût. **Solo seulement** pour l'instant
(`solo_only`) : le convoi n'est pas encore répliqué chez les invités. Valeurs : `events.json > convoi_ecrase`.
Décisions prises :
- **Question 1** : les événements **s'ajoutent** à la pause entre vagues ; l'autel reste 60 s et peut donc déborder sur la
  vague suivante (« parfois pendant »).
- **Autel** : pas de panneau ; l'invite au contact affiche le coût (« [F] −10 % PV max → objet épique ») et Interagir conclut
  le pacte. L'offre reçue est celle d'un boss de mi-parcours (toutes les cartes au moins épiques). Chaque joueur décide pour
  lui ; l'autel reste en place après un pacte (un 2e pacte coûte 20 %, comme en F2).
- **Plancher** *(révisé 2026-11-12, retour de jeu : on regagne des PV max en partie, l'autel devait suivre)* : **aucune
  limite de nombre de pactes** ; un pacte est permis tant que les PV max **actuels**, après sacrifice, restent ≥ 50 % des
  PV max **de base** du héros. Sans PV max regagnés, le 4e pacte est refusé comme avant ; avec des objets ou des niveaux
  qui remontent les PV max, l'autel se rouvre (coût toujours plafonné à 30 % par pacte).
- **Anomalies** : règles posées sur les héros seulement (source `event:<id>`) ; les ennemis ne lisent pas encore leurs stats
  en direct, donc pas d'anomalie côté ennemis pour l'instant.
- **Suspension** : les pactes sont sauvegardés et reposés à la reprise ; l'événement en cours est retiré.
- Pas encore fait : flèche « intérêt » au bord de l'écran, son d'apparition, teinte d'écran de l'anomalie.

**Marchand Louche (2026-11-12, même session)** — `events.json` > `marchand_louche`, `src/ui/merchant_shop.gd`. Décisions :
- Étal de 3 objets, **rares au minimum** (les communs s'obtiennent déjà aux montées de niveau), sans Unique.
- Prix de base en or par rareté : 50 (rare), 75 (super rare), 110 (épique), 160 (légendaire), puis remise F1 de 30 à 60 %.
  Repère : on démarre avec 40 or et une vague rapporte environ 60 or.
- Malédiction (25 %) : un inconvénient tiré parmi trois (−20 PV max, vitesse −10 %, recharge du dash +25 %), ajouté aux
  stats de l'objet et écrit « Maudit : … » avant l'achat (CA-03). Les boniments mentent, jamais les chiffres.
- **Question 3** : le marchand ne propose pas un objet dont le héros a déjà le nombre maximal d'exemplaires.
- En solo, l'étal met la partie en pause (comme le Forgeron). Un article acheté ne se revend pas.
- Interagir près d'un point d'intérêt d'événement lui revient : le Forgeron n'intercepte plus la touche.

## La Faille (2026-11-15, Claude — à valider par Juan David)

> Demande de Juan David (2026-11-15) : un vrai choix risque / récompense entre les vagues. Valeurs dans
> `assets/data/arena_waves.json` > `rift`. Violet = Faille (art bible).

### Règles
- **R-F1 Apparition** : au début d'une pause entre deux vagues (à partir de `from_wave`), une Faille s'ouvre avec la
  probabilité `chance` (flux `rift`), garantie après `pity` pauses sans Faille. Jamais si un boss arrive après la
  pause, jamais deux pauses de suite, au plus `max_per_match` par partie.
- **R-F2 Décision** : un portail violet apparaît dans l'arène ; la pause dure alors au moins `decision_time`
  secondes. Au contact, [Interagir] l'ouvre. L'ignorer ne coûte rien : il se referme au début de la vague.
- **R-F3 Vague de Faille** : la vague suivante est renforcée : budget ×`budget_mult`, PV ×`health_mult`, dégâts
  ×`damage_mult`, Élites +`elite_bonus`. Bannière « VAGUE DE FAILLE » et repères d'apparition violets.
- **R-F4 Récompense** : quand la vague de Faille est terminée (tous les ennemis tués ou temps écoulé), chaque
  héros vivant reçoit `reward` (or + poussière de Faille) et une offre d'objets au moins `reward_min_rarity`.
- **R-F5 Multijoueur** : un seul joueur ouvre la Faille pour toute l'équipe (décision serveur) ; la récompense est
  donnée à chaque joueur.

### Formules
`budget = budget_vague × budget_mult` ; `PV = PV_vague × health_mult` ; `p(Élite) = p_vague + elite_bonus`.
Valeurs de départ : budget ×1,4, PV ×1,25, dégâts ×1,15, Élites +0,2 ; récompense 40 or + 1 poussière + offre épique.

### Edge Cases
- Suspension (possible seulement pendant une pause) : une Faille non ouverte est perdue ; les compteurs (Failles
  ouvertes, pauses sans Faille) sont conservés.
- Boss de mi-parcours déclenché à l'heure pendant une vague de Faille : la vague s'arrête, sans récompense.
- Fin de partie pendant la vague de Faille : pas de récompense.
- Autel du Pacte ou Marchand déjà présents : la Faille ne s'ouvre pas pendant cette pause.
- Vague spéciale tirée pour la vague de Faille (Horde, Feu d'artifice…) : elle est remplacée par la vague de
  Faille (une seule annonce) ; le tirage a quand même lieu, pour garder le déterminisme.
- Coop (à faire avec le réseau, ADR-0015) : seul le joueur local (emplacement 1) voit l'offre ; or et poussière vont
  à chaque joueur. Le portail n'existe que côté serveur, comme l'Autel du Pacte.

### Acceptance Criteria
| # | Critère |
|---|---|
| CA-F1 | Même graine ⇒ mêmes pauses avec Faille. |
| CA-F2 | Pas de Faille avant `from_wave`, ni avant un boss, ni deux pauses de suite. |
| CA-F3 | Faille ouverte ⇒ vague suivante : budget ×1,4 et PV ×1,25 ; vague d'après normale. |
| CA-F4 | Vague de Faille finie ⇒ +40 or, +1 poussière et une offre épique par héros. |

## Faille Instable (2026-12-03, Claude — à valider par Juan David)

> GDD R2 (« portail vers une zone de butin chronométrée ») et F3. Valeurs : `assets/data/events.json` >
> `faille_instable`. Code : `event_director.gd` (section Faille Instable), `event_rules.gd` (`breach_*`), coffre
> `src/gameplay/events/breach_chest.gd`.

### Règles
- **R-I1 Apparition** : tirée comme les autres événements (poids 7, dès la vague 6, solo seulement). Un portail violet
  (voile de la Faille, couleur `rift.color`) se dresse dans l'arène ; ignoré, il se referme après `poi_seconds`.
- **R-I2 Ouverture** : [Interagir] au contact l'ouvre. `3 + ⌊vague ÷ 5⌋` coffres (max 8) jaillissent entre 3 et 7 m du
  portail et un compte à rebours de 25 s commence (affiché sur le portail).
- **R-I3 Coffres** : un coffre s'ouvre au simple contact d'un héros (on rafle en courant) ; il paie la source de gains
  « chest » de `currencies.json` (40 or, chances de ferrite, cendre, sève). Tous ramassés : la Faille se referme.
- **R-I4 Danger** : à l'ouverture, des ennemis sortent de la Faille, achetés avec la moitié du budget de la vague
  (`danger_budget_mult`, même achat pondéré et mêmes Élites qu'une vague), annoncés par les repères habituels.
- **R-I5 Fin** : 25 s écoulées, les coffres restants disparaissent. Un boss ou la fin de partie retire tout.

### Décision prise seul (à valider)
- La « zone de butin » est un anneau autour du portail dans l'arène, pas une salle à part (structure validée :
  arène unique). Distincte de **La Faille** (vague renforcée) : celle-ci est un pillage éclair.

## Historique des réglages de `assets/data/events.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de ces fichiers ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (fichier et chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`events.json` `_doc`** : Événements aléatoires (GDD Événements aléatoires, n° 15). windows_after_waves : vagues après lesquelles une fenêtre tire UN événement (poids, min_wave). kind : altar (point d'intérêt où l'on sacrifie des PV max contre une offre d'objets au moins épique), merchant (point d'intérêt : offer_count objets de rareté min_rarity au moins, payés en or, prix = base_price[rareté] × (1 − remise), remise tirée dans [discount_min, discount_max], malédiction avec la probabilité curse_chance : les stats de la malédiction s'ajoutent à celles de l'objet et son libellé est affiché avant l'achat ; pitches = boniments du marchand, le ton ment, jamais les chiffres) breach (Faille Instable, portail violet qui reste poi_seconds s : [Interagir] l'ouvre ; chests_base + vague ÷ chests_per_waves coffres (max chests_max, source de gains « chest » de currencies.json) jaillissent entre chest_ring_min et chest_ring_max m et se ramassent au contact pendant loot_seconds s ; danger = vague de danger_budget_mult × le budget de la vague, entre danger_ring_min et danger_ring_max m ; solo_only), convoy (Convoi Écrasé, point d'intérêt qui reste `seconds` s : [Interagir] = piller tout de suite, loot_gold_base + loot_gold_per_wave × vague en or, mais une embuscade de ambush_base + vague / ambush_per_waves ennemis (max ambush_max, types ambush_types) surgit à ambush_ring_min–ambush_ring_max m du convoi ; rester à moins de escort_radius m le fait avancer à escort_speed m/s, et au bout de escort_distance m chaque héros vivant reçoit l'or du pillage × escort_gold_mult et une offre d'objets ; solo_only : écarté à plusieurs tant que le convoi n'est pas répliqué ; model = épave modélisée, présentation seulement, repli sur des primitives si le fichier manque) ou anomaly (règle temporaire posée sur les héros sous la source event:<id>). Les modificateurs suivent le format des mutateurs (stat, layer, value). Durées en secondes.

## Open Questions
1. Les événements remplacent-ils la pause entre vagues ou s'y ajoutent-ils ?
2. Faut-il un événement « soin » pour les parties difficiles, ou le comeback (17) s'en charge-t-il ?
3. Le Marchand revend-il les objets déjà possédés ?
4. Interaction avec la suspension : événement en cours autorisé ou bloquant ?
