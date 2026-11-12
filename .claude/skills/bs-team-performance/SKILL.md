---
name: "bs-team-performance"
description: "Équipe Performance Best Slayer : mesure et optimise (60 fps, 16,6 ms, 60 ennemis, 48 voix, 2 000 appels de dessin) sans optimiser à l'aveugle. À utiliser pour « ça rame », « profile le jeu », « budget de perf », « trop d'effets », « fps »."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# Équipe Performance — Best Slayer

Charge d'abord le skill `bs-studio` (protocole commun, roster, portes G1-G8) et applique-le. Réponds en français. Aucun commit sans demande explicite. On mesure d'abord, on optimise ensuite, on remesure.

## Budget du projet (ADR-0012)
60 fps, soit 16,6 ms par image, répartis entre simulation, IA, physique, rendu, interface et audio. Plafonds de contenu : 60 ennemis vivants, 48 voix audio, 2 000 appels de dessin. Les mesures obligatoires de l'ADR-0012 passent avant toute optimisation. La simulation tourne à 60 Hz et l'IA décide à 20 Hz.

## Préparation
Lis `docs/architecture/adr-0012-budget-de-performance.md`, `project.yaml` (`commands.run`, `commands.smoke`, `commands.test`) et les rapports déjà présents dans `production/qa/`. Agents (dossier `.claude/agents/`) : `performance-analyst` (lead), `engine-programmer`, `tools-programmer` (outils de mesure), `godot-specialist`, `technical-artist` (appels de dessin, shaders, particules), `ai-programmer` (coût de l'IA à 60 ennemis).

## Limite à dire franchement
Les mesures sans fenêtre (`commands.smoke`, mode headless) ne couvrent pas le GPU. Pour le rendu, il faut un essai fenêtré sur la machine de Juan David : prépare le scénario et la commande, demande-lui de le lancer et de renvoyer les chiffres, sans inventer de mesure.

## Phase 1 — Scénario de mesure
Définis un scénario reproductible : taille de vague, nombre de héros, effets actifs, durée. Même graine à chaque essai.

## Phase 2 — Mesure (performance-analyst, tools-programmer)
Temps par image, répartition par poste, appels de dessin, mémoire, nombre de voix. Utilise `/perf-profile`. Sortie : tableau mesuré vs budget.

## Phase 3 — Diagnostic et propositions
Goulots classés par impact, avec l'emplacement dans le code et le gain attendu. 2 ou 3 pistes avec leur coût en lisibilité ou en ressenti (le budget de lisibilité du feedback réduit P4 puis P3, jamais les télégraphes P1). **Pause : Juan David choisit.**

## Phase 4 — Optimisation (engine-programmer, technical-artist)
Seulement les pistes approuvées, plus petit changement possible, sans toucher à la simulation ni au déterminisme.

## Phase 5 — Remesure et portes
Même scénario, même graine : avant/après chiffré. Tests GdUnit4 verts. G1 relecture (`lead-programmer`), G4 N héros, G5 si des plafonds passent dans les données.

## Rapport final
Rapport standard de `bs-studio` (section 6), avec le tableau avant/après et ce qui n'a pas pu être mesuré.

## Suite
Livre via `bs-livraison` (branche, commits, PR, HANDOFF), puis propose la prochaine étape logique en une ligne.
