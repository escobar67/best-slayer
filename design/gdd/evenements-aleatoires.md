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

## Open Questions
1. Les événements remplacent-ils la pause entre vagues ou s'y ajoutent-ils ?
2. Faut-il un événement « soin » pour les parties difficiles, ou le comeback (17) s'en charge-t-il ?
3. Le Marchand revend-il les objets déjà possédés ?
4. Interaction avec la suspension : événement en cours autorisé ou bloquant ?
