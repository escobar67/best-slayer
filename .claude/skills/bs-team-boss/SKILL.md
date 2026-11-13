---
name: "bs-team-boss"
description: "Équipe Boss Best Slayer : conçoit et implémente un boss (phases, patterns, télégraphes, durée de combat cible, thème musical). À utiliser pour « nouveau boss », « refais le Contremaître », « pattern de boss », « phase 2 »."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# Équipe Boss — Best Slayer

Charge d'abord le skill `bs-studio` (protocole commun, roster, portes G1-G8) et applique-le. Réponds en français. Aucun commit sans demande explicite. Décisions de design pour Juan David à chaque pause.

## Contexte du projet
- Boss existants : Le Contremaître, Mère-Crachat, Grand Recycleur. `BossBase extends EnemyBase` + phases ; signal `phase_changed(state, tick)` ; les attaques passent par `AttackRunner` (préparation → active → récupération, en ticks).
- IA exécutée sur le serveur uniquement, décision à 20 Hz (tous les 3 ticks) ; cible choisie par menace parmi les héros vivants (N joueurs, jamais de groupe global) ; hasard dans le flux `boss` / `enemy_ai`.
- Paliers de partie : boss intermédiaires à 10:00 et 20:00, boss final. Durées de combat cibles du test `tests/balance/boss_ttk_test.gd` : 60-90 s aux deux premiers, 120-180 s pour le final. PV dans les JSON (`bosses`, `arena_waves`).
- Télégraphes P1 : jamais réduits, dessinés au-dessus des autres effets, indicateur de bord d'écran si l'attaque vise le héros hors champ.
- Musique : un thème `boss_<id>` à 3 couches de durée identique.

## Préparation
Lis `design/gdd/boss-scriptes.md`, `design/gdd/boss-adaptatifs.md` (signale si la demande relève du scripté ou de l'adaptatif), `design/gdd/ia-ennemie.md`, `design/art/art-bible.md`, `assets/data/bosses.json`. Pose au plus 3 questions : palier visé, rôle (test de quoi ?), fantasme du boss.

## Phase 1 — Design (game-designer + systems-designer, ai-programmer en consultation)
Phases et seuils de PV, patterns avec phases en ticks, fenêtres de punition, comportement à N héros (menace, anti-kite, anti-camping), durée cible. 2 options si le rôle est ouvert. **Pause : approbation.** Porte G6 : `creative-director` pour un nouveau boss.

## Phase 2 — Identité visuelle
Appelle `bs-team-asset` : concept d'abord, silhouette reconnaissable depuis la caméra de jeu, couleurs sémantiques (rouge corps à corps, vert acide tirs, orange feu, bleu foudre, violet Faille, or récompenses). L'intégration en scène est une tâche distincte.

## Phase 3 — Implémentation (en parallèle)
- **ai-programmer** : scène + script du boss sur `BossBase`, patterns via `AttackRunner`, valeurs dans les JSON.
- **level-designer** : seulement si l'arène de combat change (appelle `bs-team-arene`).
- **vfx et son** : appelle `bs-team-vfx` (télégraphes) et `bs-team-son` (thème `boss_<id>`, sons de télégraphe).

## Phase 4 — Équilibrage
Ajoute ou ajuste le créneau dans `boss_ttk_test.gd`, lance-le ; si hors cible, passe par `bs-team-equilibrage` plutôt que d'élargir la plage.

## Phase 5 — Validation (agent indépendant) et portes
Tests GdUnit4 ; combat complet en jeu depuis la caméra de jeu avec des ennemis en renfort ; plusieurs héros ; G1 relecture, G2 performance (boss + 60 ennemis), G3 si UI/flashs, G4 N héros, G5 `data_version`, G7 story.

## Rapport final
Rapport standard de `bs-studio` (section 6), avec la durée de combat mesurée par rapport à la cible.

## Suite
Livre via `bs-livraison` (branche, commits, PR, HANDOFF), puis propose la prochaine étape logique en une ligne.
