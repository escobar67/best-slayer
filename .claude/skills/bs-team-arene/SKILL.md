---
name: "bs-team-arene"
description: "Crée une nouvelle arène Best Slayer avec des agents spécialisés : scène de test, collisions, circulation, décor, validation. À utiliser pour « nouvelle arène », « nouveau niveau », « refais le décor »."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# Équipe Arène — Best Slayer

Orchestre des sous-agents pour construire une arène en commençant par le jouable, puis le décor. Réponds en français. Décisions pour Juan David à chaque pause ; aucun commit sans demande explicite.

Charge d'abord le skill `bs-studio` (protocole commun, roster, portes G1-G8) et applique-le.

## Préparation
1. Lis `project.yaml`, `design/gdd/arene-procedurale.md`, `design/art/art-bible.md` et ouvre les visuels validés de `design/art/PNG/`, qui font foi : arène de combat = `design/art/PNG/Image ChatGPT 11 nov. 2026, 17_21_47.png` (cour gothique céleste, astrolabe et anneaux en périphérie, sol central sombre et mat, obstacles bas), hub = `design/art/PNG/hub_concept.png`. Le `moodboard/` reste la direction artistique générale (ambiance, matières, nouvelle arène) : consulte-le aussi. En cas d'écart sur ce que montre un PNG validé, le PNG l'emporte.
2. Rappelle les règles : périphérie = forteresse gothique + machines célestes (astrolabe, anneaux) ; centre sombre, mat, dégagé, obstacles bas ; grandes surfaces désaturées.
3. Repère les agents disponibles dans `.claude/agents/` (level-designer, art/technical-artist, godot-specialist, qa-tester…) et prends le plus proche pour chaque rôle.

## Phase 1 — Blockout (agent level-designer)
Scène de test **séparée**, volumes gris seulement. Valide : échelle (par rapport au héros et au dash), passages, collisions, points d'apparition, circulation des ennemis. Même graine ⇒ même arène (déterminisme). **Pause : Juan David teste la scène.**

## Phase 2 — Technique (agent godot-specialist)
Collisions Jolt, navigation, budget de performance (ADR-0012), points d'apparition branchés sur le `MatchServer` existant (autorité des apparitions inchangée).

## Phase 3 — Décor (agents art + shader, en parallèle)
Seulement après validation du blockout. Respecte la palette de couleurs sémantiques (rouge corps à corps, vert acide tirs, orange feu, bleu foudre, violet Faille, or récompenses) en gardant le décor désaturé. Les GLB générés sont des bases de travail : vérifie échelle, pivot, textures, séparation des pièces animées avant de les garder.

## Phase 4 — Validation (agent qa-tester, indépendant)
Au minimum : déplacement, dash, contournement des obstacles, une vague d'ennemis. Capture depuis la caméra de jeu comparée à la référence PNG validée. Tests GdUnit4 concernés. Portes de `bs-studio` : G1 `lead-programmer` (collisions, navigation), G2 `performance-analyst` avec 60 ennemis dans l'arène (2 000 appels de dessin au plus, 16,6 ms par image), G4 multijoueur (même graine, même arène, `gen_version`), G6 `creative-director` pour une arène nouvelle si le mode de revue l'exige.

## Rapport final
Fichiers modifiés, vérifications réelles et résultats, points à valider, chemin de la scène de test ou commande pour la lancer.

## Suite
Livre via `bs-livraison` (branche, commits, PR, HANDOFF), puis propose la prochaine étape logique en une ligne.
