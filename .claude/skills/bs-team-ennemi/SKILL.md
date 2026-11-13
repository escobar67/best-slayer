---
name: "bs-team-ennemi"
description: "Crée un nouvel ennemi Best Slayer de bout en bout avec des agents spécialisés : design, silhouette, IA, VFX, tests. À utiliser pour « ajoute un ennemi », « nouvel élite », « nouveau type d'ennemi »."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# Équipe Ennemi — Best Slayer

Orchestre des sous-agents spécialisés pour livrer un ennemi jouable. Réponds en français. Tu coordonnes ; les spécialistes produisent. Les décisions restent à Juan David (protocole : Question → Options → Décision → Brouillon → Approbation). Aucun commit sans demande explicite.

Charge d'abord le skill `bs-studio` (protocole commun, roster, portes G1-G8) et applique-le. Pour un boss, utilise `bs-team-boss`.

## Avant de lancer les agents
1. Lis `project.yaml`, `design/gdd/ia-ennemie.md`, `design/gdd/donnees-equilibrage.md`, `design/art/art-bible.md`, `design/registry/entities.yaml`.
2. Liste `.claude/agents/` et choisis pour chaque rôle l'agent le plus proche (ex. game-designer, art/technical-artist, ai-programmer ou gameplay-programmer, godot-gdscript-specialist, sound/VFX, qa-tester). Si un rôle n'existe pas, utilise un agent général avec le brief du rôle.
3. Pose au plus 3 questions (rôle de l'ennemi, silhouette voulue, couleur d'attaque) via AskUserQuestion. Si la demande est claire, ne demande rien.
4. Signale tout écart entre code et GDD qui change le résultat avant de trancher.

## Phase 1 — Design (agent game-designer)
Produit : rôle dans la vague, PV/dégâts/vitesse/cooldowns, télégraphie de l'attaque, drops. Les valeurs vont dans les données JSON prévues (`assets/data/`), jamais en dur. Présente 2 options si le rôle est ambigu. **Pause : approbation.**

## Phase 2 — Silhouette et visuel (agent art)
Le visuel d'abord, sans intégration. Reconnaissable depuis la caméra de jeu. Rappel des silhouettes existantes : Faucheur pointu, Tireur rond avec orifice, Tank large et carré, Pétard petit et rond avec mèche — la nouvelle doit se distinguer. Couleurs : rouge = corps à corps, vert acide = tirs, orange = feu/explosions, bleu électrique = foudre, violet = Faille, or = récompenses. **Pause : approbation du visuel.**

## Phase 3 — Implémentation (en parallèle)
Lance en parallèle, chacun avec un brief écrit et les fichiers à lire :
- **Gameplay/IA** : scène + contrôleur en réutilisant les composants existants (`StatBlock`, `Combat.apply(DamagePacket)`), logique en ticks, aucun hasard hors `Rng.stream` serveur, déterminisme préservé.
- **VFX/audio** : télégraphie et feedback d'impact, effet local uniquement (ADR-0005).
- **Données** : entrée dans le JSON d'équilibrage + registre des entités.
Chaque agent écrit uniquement dans son périmètre ; liste des fichiers touchés en retour.

## Phase 4 — Intégration
Branche l'ennemi dans les vagues par budget. Vérifie qu'aucun système ne suppose un joueur unique.

## Phase 5 — Validation (agent qa-tester, indépendant)
- Tests GdUnit4 concernés (commande `commands.test` de `project.yaml`).
- Scénario dans le jeu : déplacement, dash, plusieurs ennemis à l'écran, lisibilité de l'attaque depuis la caméra de jeu.
- Capture comparée au visuel validé de `design/art/PNG/` s'il couvre l'ennemi, sinon à sa planche de `design/art/concepts/` et au `moodboard/` (direction artistique générale).
- Portes de `bs-studio` : G1 relecture par `lead-programmer`, G2 `performance-analyst` (l'ennemi à 60 exemplaires reste dans le budget de 16,6 ms), G4 aucun joueur unique supposé, G5 `data_version`, G6 `creative-director` pour un nouveau type ou un nouvel Élite si le mode de revue l'exige, G7 story.

## Rapport final
Fichiers modifiés, vérifications réellement effectuées avec leurs résultats, points à valider, commande exacte ou chemin de scène pour reproduire le test.

## Suite
Livre via `bs-livraison` (branche, commits, PR, HANDOFF), puis propose la prochaine étape logique en une ligne.
