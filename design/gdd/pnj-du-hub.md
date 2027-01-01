---
status: draft
date: 2026-11-08
source: docs gdd-best-slayer-v0 §14
verified-by: —
---

# PNJ du hub (29)

> **Status**: Draft — conçu en session autonome le 2026-11-08, à valider par Juan David
> **Author**: Juan David + Claude (rôle : writer)
> **Palier**: Vertical Slice
> **Implements Pillar**: ton sérieux et sarcastique ; Pilier 6 (aucun objet puissant ne s'achète au hub)

## Summary
Quatre PNJ sarcastiques animent le hub : **Vulcain** (veilleur des armes, explique les crafts), **Madame Rancune** (cosmétiques, titres, moqueries), **Coach Bot-7** (terrain d'entraînement, ennemis à la demande), **Le Chroniqueur** (commente stats et rang). Ils parlent, ils ne vendent aucune puissance.

## Overview
Chaque PNJ est une station du hub (comme la Garde-robe) avec une **réplique d'accueil** tirée d'un répertoire de lignes (`npcs.json`) selon le contexte (dernière partie, rang, objectifs). Le texte est **localisable** (clés de traduction, ADR interface et localisation). Le tirage des répliques est purement cosmétique (`Rng.cosmetic()`).

## Player Fantasy
**« Le hub a des personnalités, et elles se moquent de moi (gentiment). »** Un lieu agréable à traverser, pas un détour.

## Detailed Design

### Core Rules
1. **Vulcain** (apparence refaite le 2026-12-31, à la demande de Juan David : ni robot, ni forge) : vieux demi-dieu déchu qui veille sur les armes des héros et grave dans sa peau une entaille par ennemi tué ; une corne brisée, un œil aveugle qui luit. Il explique chaque action d'artisanat (forge, fusion, enchantement) avec un exemple chiffré ; ne vend rien.
2. **Madame Rancune** : cosmétiques et titres (déblocages de la Méta-progression, 18) ; aucune monnaie de jeu n'y est dépensée ; les cosmétiques se débloquent par objectifs.
3. **Coach Bot-7** : lance le **terrain d'entraînement** : mannequin (déjà au hub), ennemis à la demande (un type à la fois, sans XP ni butin), chrono d'entraînement, aucun effet sur le profil.
4. **Le Chroniqueur** : lit le profil (parties, victoires, meilleur temps) et commente avec cynisme ; propose le conseil du jour tiré des statistiques (« tu meurs 60 % du temps contre le Tank »).
5. **Répliques** : 6 à 12 lignes par PNJ et par contexte, jamais deux fois la même d'affilée ; ton sarcastique mais jamais humiliant envers le joueur ou un groupe ; aucune réplique n'est obligatoire (touche pour passer).
6. **Aucune puissance** : aucun PNJ ne vend, ne donne ni ne conditionne une stat, un objet ou un avantage de partie.
7. **Interaction** : touche `interact` ; dialogue en bulle courte (≤ 140 caractères par ligne) ; navigation manette.
8. **Localisation** : toutes les lignes sont des clés ; le français est la langue de référence.

### States and Transitions
`Inactif` → `Proche` (invite d'interaction) → `Dialogue` (jeu en pause douce) → `Fermé`. Coach : `Menu d'entraînement` → `Session` → retour au hub.

### Interactions with Other Systems
Menus & hub (27) : stations et panneaux. Méta-progression (18) : cosmétiques/titres. Artisanat (19) : explications. Profil (21) : statistiques pour le Chroniqueur. Ennemis (10) : entraînement. Sons (28) : voix/bruitages (direction artistique).

## Formulas
**F1 — Choix de réplique** : poids `w = base × (contexte_correspond ? 3 : 1)` ; exclusion de la dernière ligne dite ; tirage cosmétique.
**F2 — Conseil du jour** : plus forte part de morts par type d'ennemi sur les 10 dernières parties, si ≥ 30 % et ≥ 5 parties.

## Edge Cases
- Profil vide : réplique d'accueil neutre (« Nouvelle tête. Parfait. »).
- Profil en lecture seule : le Chroniqueur le signale sans bloquer.
- Entraînement : les ennemis d'entraînement ne comptent ni kills ni XP.
- Langue non traduite : repli sur le français avec marqueur discret.

## Dependencies
**Amont** : Méta-progression (18), Menus & hub (27). **Aval** : aucun système de gameplay.

## Tuning Knobs
Répertoire de lignes, poids de contexte, seuils du conseil du jour — `npcs.json`.

## Visual/Audio Requirements
Modèles stylisés et voix : **direction artistique** (hors périmètre technique MVP). Silhouettes identifiables à 15 m.

## Game Feel
Dialogue en moins de 3 secondes ; sortie instantanée ; le hub reste fluide.

## UI Requirements
Bulle de dialogue ancrée au PNJ, 2 boutons max (Parler / Partir ; Entraînement pour Coach).

## Cross-References
`design/gdd/menus-et-hub.md`, `design/gdd/meta-progression.md`, `design/gdd/artisanat-d-objets.md`.

## Acceptance Criteria
| ID | Critère | Preuve |
|---|---|---|
| CA-01 | Aucune réplique ne se répète deux fois de suite. | Logique |
| CA-02 | Aucun PNJ ne modifie le StatBlock ni l'inventaire. | Logique (contrat) |
| CA-03 | Coach Bot-7 : session sans impact sur le profil. | Intégration |
| CA-04 | Toute ligne a une clé de traduction. | Logique (lint) |
| CA-05 | Le conseil du jour respecte ses seuils. | Logique |

## Open Questions
1. Voix : doublage ou sons de babillage (coût) ?
2. Le Chroniqueur peut-il commenter la dernière partie à chaud (écran de fin) ?
3. Ton « trolling » jusqu'où ? (limite : jamais d'insulte, jamais de discrimination.)
4. Quels PNJ pour le lancement de la VS : les quatre ou deux seulement ?
