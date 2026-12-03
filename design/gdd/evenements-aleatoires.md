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
**Anomalie** (deux règles : *Apesanteur*, *Rage du Sang*), puis **Marchand Louche**. Faille Instable reste à faire ; Convoi Écrasé fait le 2026-12-03 (section dédiée).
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

## Convoi Écrasé (2026-12-03, Claude — à valider par Juan David)

> GDD R2 : « piller vite/risqué ou escorter long/mieux payé ». Valeurs dans `assets/data/events.json` >
> `convoi_ecrase`. Code : `event_director.gd` (section Convoi), `event_rules.gd` (`convoy_*`), épave
> `src/gameplay/events/convoy_wreck.gd`.

### Règles
- **R-C1 Apparition** : tiré comme les autres événements (poids 8, dès la vague 6). Un chariot renversé apparaît dans
  l'arène, colonne dorée, invite au contact. L'ignorer ne coûte rien (60 s, CA-04).
- **R-C2 Piller** : [Interagir] au contact verse tout de suite `loot_reward` (45 or + 2 ferrite) au héros, puis une
  embuscade s'annonce autour du convoi (repères d'arrivée habituels) et l'événement se termine.
- **R-C3 Escorter** : un héros vivant à moins de `escort_radius` (5 m) fait avancer le convoi ; il traverse l'arène vers
  le centre et au-delà sur `escort_distance` (14 m) en `escort_seconds` (30 s) d'escorte. Sans escorte il s'arrête.
  Une escorte commencée ne disparaît plus à la fin des 60 s ; elle peut déborder sur la vague suivante (le risque).
- **R-C4 Arrivée** : chaque héros à portée reçoit `escort_reward` (70 or + 4 ferrite) et une offre au moins épique
  (même chemin que l'Autel du Pacte).
- **R-C5 Abandon** : escorte commencée puis aucun héros à portée pendant `abandon_seconds` (8 s) : convoi perdu, rien
  n'est dû. Piller reste possible pendant l'escorte (on renonce à la grosse récompense).
- **R-C6 Coop** : pas encore montré chez l'invité ; `solo_only` l'exclut du tirage hors solo.

### Formules
`ennemis de l'embuscade = min(ambush_base + ⌊vague ÷ ambush_per_waves⌋, ambush_max)` = min(3 + ⌊v/4⌋, 8), types aux
poids `ambush_types` (Faucheur 3, Pétard 1), à 5–8 m du convoi. Avancée par seconde d'escorte = 1 ÷ `escort_seconds`.

### Décisions prises seul (à valider)
- Choix à une seule touche : Interagir = piller ; rester près = escorter (pas de panneau, GDD Game Feel « < 10 s »).
- Les ennemis ne visent pas le convoi (pas de nouveau comportement d'IA) : le risque de l'escorte vient de la vague
  qui reprend pendant qu'on reste collé au chariot.
- Épave en primitives (base de travail), à remplacer par un vrai modèle.

## Open Questions
1. Les événements remplacent-ils la pause entre vagues ou s'y ajoutent-ils ?
2. Faut-il un événement « soin » pour les parties difficiles, ou le comeback (17) s'en charge-t-il ?
3. Le Marchand revend-il les objets déjà possédés ?
4. Interaction avec la suspension : événement en cours autorisé ou bloquant ?
