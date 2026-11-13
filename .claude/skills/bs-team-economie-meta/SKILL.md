---
name: "bs-team-economie-meta"
description: "Équipe Économie et Méta Best Slayer : monnaies, matériaux, artisanat, méta-progression, mutateurs de partie et événements aléatoires. À utiliser pour « économie », « craft », « forge », « méta-progression », « mutateur », « événement aléatoire »."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# Équipe Économie et Méta — Best Slayer

Charge d'abord le skill `bs-studio` (protocole commun, roster, portes G1-G8) et applique-le. Réponds en français. Aucun commit sans demande explicite. Les chiffres et les règles se décident avec Juan David.

## Périmètre
Monnaies et matériaux, artisanat d'objets (forge, fusion, enchantement), méta-progression et déblocages, mutateurs de partie, événements aléatoires, et ce qui est enregistré dans le profil. Les objets eux-mêmes relèvent de `bs-team-objet`, les chiffres de combat de `bs-team-equilibrage`.

## Règles du projet à ne pas casser
- **Aucune puissance persistante** : un héros débloqué arrive niveau 1 avec ses stats de base ; les déblocages se font sans mur de progression.
- **Aucun objet puissant ne s'achète au hub** (GDD v0).
- **Artisanat** (`design/gdd/artisanat-d-objets.md`) : forge `valeur_cran = valeur_base × (1 + 0,2 × cran)` plafonnée à +5, coût en Or `40 × 1,6^cran` et en Ferrite `cran + 1` ; fusion à rareté + 1 ; enchantement à 3 propositions pondérées ; **garde-fou F4** : un résultat ne dépasse jamais le légendaire équivalent × 1,25 et un Unique n'est jamais strictement meilleur qu'un légendaire ; un Unique ne se fusionne pas. L'atelier est indisponible pendant un boss et pendant une vague. Hasard dans le flux `craft`, valeurs dans `crafting.json`.
- Le serveur valide toute action ; les effets se posent dans le `StatBlock` ; même graine et mêmes actions donnent le même résultat.
- Profil et sauvegarde : écriture atomique avec copies de secours, selon l'ADR-0009 ; ne casse aucun format de sauvegarde sans plan de migration.
- Valeurs dans `assets/data/`, `data_version` incrémentée.

## Préparation
Lis `design/gdd/monnaies-et-materiaux.md`, `meta-progression.md`, `artisanat-d-objets.md`, `mutateurs-de-partie.md`, `evenements-aleatoires.md`, `profil-et-sauvegarde.md`. Agents (dossier `.claude/agents/`) : `economy-designer` (lead), `systems-designer`, `game-designer`, `gameplay-programmer`, `qa-tester` ; `ux-designer` et `ui-programmer` pour l'atelier via `bs-team-interface`.

## Phase 1 — Diagnostic (en parallèle, lecture seule)
Sources et puits de chaque monnaie, inflation possible, exploits (boucles de craft, duplication), cohérence avec les raretés et le budget de puissance. Distingue ce qui est implémenté, validé et seulement imaginé.

## Phase 2 — Propositions
2 ou 3 options chiffrées avec leurs risques (ex. un mutateur qui rend une stratégie dominante). **Pause : Juan David choisit.**

## Phase 3 — Implémentation
Données d'abord, puis logique pure testable, puis interface (`bs-team-interface`). Un mutateur ou un événement s'abonne aux signaux existants, jamais à un état global.

## Phase 4 — Validation (agent indépendant)
Tests GdUnit4 : formules, garde-fou F4 en lot, déterminisme par graine, refus sans matériaux, indisponibilité pendant vague et boss. Sauvegarde : aller-retour du profil. Portes de `bs-studio` : G1, G4, G5, G6 (`creative-director` si une règle de méta change l'identité du jeu), G7.

## Rapport final
Rapport standard de `bs-studio` (section 6), avec les sources et puits de chaque monnaie avant/après.

## Suite
Livre via `bs-livraison` (branche, commits, PR, HANDOFF), puis propose la prochaine étape logique en une ligne.
