---
status: draft
date: 2026-11-08
source: docs vision-du-jeu / gdd-best-slayer-v0 §9
verified-by: —
---

# Mutateurs de partie (14)

> **Status**: Draft — conçu en session autonome le 2026-11-08, à valider par Juan David
> **Author**: Juan David + Claude (rôle : game-designer)
> **Palier**: Vertical Slice
> **Implements Pillar**: Pilier 5 — Rejouabilité ; Pilier 2 — Le hasard au service du joueur

## Summary
Au début de chaque partie, **1 à 3 mutateurs** (règles globales) sont tirés à la graine. Ils s'appliquent à tous (joueurs **et** ennemis), sont annoncés dans le hub avant le départ, et changent la façon de jouer sans changer la puissance persistante.

## Overview
Un mutateur est une **donnée** (`assets/data/mutators.json`) : un identifiant, un libellé, une liste de **modificateurs de stats** (via le StatBlock, source `mutator:<id>`), éventuellement un **crochet de règle** nommé (ex. soin à la mort d'un ennemi). La partie tire N mutateurs compatibles (flux `mutators`), les affiche au chargement et dans la fiche Tab, et les journalise dans le code de graine (même graine = mêmes mutateurs).

## Player Fantasy
**« Cette partie est une nouvelle règle du jeu. »** On adapte son build à la règle du jour, on raconte « la partie Sang Chaud ».

## Detailed Design

### Core Rules
1. **Nombre** : 1 mutateur à partir du palier de mode « Partie complète » ; 1 à 3 selon la difficulté choisie (VS : 1 à 2). La tranche rapide peut être sans mutateur.
2. **Tirage** : flux `mutators`, tirage pondéré sans remise, en respectant les **incompatibilités** déclarées (ex. deux mutateurs de recharge).
3. **Catalogue initial (5)** : *Gravité Lunaire* (sauts/dash plus longs, chutes lentes), *Sang Chaud* (soin à chaque kill, dégâts subis ×1,5), *Nuit Néon* (visibilité réduite, ennemis éclairés par leurs attaques), *Cadence Folle* (recharges −40 % pour tous, ennemis compris), *Double Boss* (deux boss à PV réduits).
4. **Portée** : un mutateur agit sur les joueurs, les ennemis ou les deux (`scope`). Les ennemis reçoivent leurs modificateurs à l'apparition.
5. **Application** : uniquement via `StatBlock.add_modifier` (couches flat/add/mult, plafonds respectés) ; les règles non-stat passent par des crochets nommés du `MatchServer` (jamais de code par mutateur dans les systèmes).
6. **Équilibre** : chaque mutateur porte un **score de menace** (−2 à +2) ; la somme des mutateurs d'une partie reste dans [−2, +2].
7. **Transparence** : mutateurs affichés avant la partie (hub), en bandeau au début, dans la fiche Tab.
8. **Profil** : le mutateur n'accorde aucune récompense persistante supplémentaire (pilier 6) ; l'historique garde la liste pour les statistiques.

### States and Transitions
`Tirage` (début de partie, serveur) → `Actif` (toute la partie) → `Fin`. Pas de mutateur activé en cours de partie, sauf l'**Anomalie** du système Événements (15), qui est temporaire.

### Interactions with Other Systems
Gestion de partie (9) : tirage et crochets. Stats (4) : modificateurs `mutator:<id>`. Hasard (2) : flux `mutators`, inscrit dans le code de graine. Vagues (11) : `Double Boss`. HUD, Hub. Réseau (Alpha) : tirage serveur, diffusé au lancement.

## Formulas
**F1 — Menace totale** : `Σ menace_i ∈ [−2, +2]`. **F2 — Tirage** : poids `w_i` des données, retirage si incompatible (max 8 essais, sinon moins de mutateurs). **F3 — Exemple Sang Chaud** : `damage_taken_mult +0,5 (add)` sur les joueurs ; crochet `on_kill: heal 2 % PV max`.

## Edge Cases
- Aucun mutateur compatible : partie sans mutateur (journalisée).
- Mutateur de recharge + objet de recharge : les plafonds de la formule des recharges (0,3–2,0) s'appliquent.
- `Double Boss` + coop : PV du boss multipliés une seule fois par l'échelle coop.
- Reprise après suspension : les mutateurs sont restaurés depuis le `snapshot`, pas retirés à nouveau.

## Dependencies
**Amont** : Gestion de partie (9), Stats (4), Hasard (2). **Aval** : HUD, Hub, Sons (ambiance Nuit Néon), Profil (liste dans l'historique).

## Tuning Knobs
Poids, menace, incompatibilités, valeurs des modificateurs, nombre de mutateurs par mode — dans `mutators.json`.

## Visual/Audio Requirements
Icône + nom par mutateur ; Nuit Néon : réglage d'ambiance dédié (jamais illisible : un plancher de visibilité réglable en accessibilité).

## Game Feel
La règle doit se *sentir* dès les 10 premières secondes ; jamais punitive au point de masquer le skill.

## UI Requirements
Liste dans l'écran de lancement du hub ; bandeau de début de partie ; fiche Tab (lignes « Mutateurs »).

## Cross-References
`design/gdd/gestion-de-partie.md`, `design/gdd/stats-et-modificateurs.md`, `design/gdd/hasard-a-graine.md` (§ registre des flux).

## Acceptance Criteria
| ID | Critère | Preuve |
|---|---|---|
| CA-01 | Même graine ⇒ mêmes mutateurs, dans le même ordre. | Logique |
| CA-02 | Deux mutateurs incompatibles ne sont jamais tirés ensemble. | Logique |
| CA-03 | Sang Chaud : dégâts subis ×1,5 et soin au kill ; les ennemis ne se soignent pas. | Intégration |
| CA-04 | Cadence Folle respecte le plancher/plafond des recharges. | Logique |
| CA-05 | La somme des menaces reste dans [−2, +2]. | Logique |

## Historique des réglages de `assets/data/mutators.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de ces fichiers ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (fichier et chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`mutators.json` `_doc`** : Mutateurs de partie (GDD Mutateurs de partie, n° 14). count_by_mode : [min, max] de mutateurs tirés par mode ([0, 0] = aucun). threat : menace de -2 à +2 ; la somme d'une partie reste dans [threat_min, threat_max]. scope : players | enemies | both (un modificateur peut porter son propre scope). hooks : crochets nommés lus par MatchServer, le directeur de vagues et l'habillage d'arène.

## Open Questions
1. Les mutateurs sont-ils choisis par le joueur (difficulté personnalisée) en plus du tirage ?
2. Un mutateur peut-il être « maudit » (très fort mais très risqué) pour les parties à haut risque ?
3. Combien de mutateurs au lancement de la VS (5 existants suffisent-ils) ?
4. Compatibilité PVP : mêmes mutateurs pour les deux équipes (supposé oui).
