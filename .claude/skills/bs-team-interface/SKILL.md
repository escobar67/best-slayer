---
name: "bs-team-interface"
description: "Équipe Interface Best Slayer : conçoit et implémente HUD, menus, hub et écran d'amélioration, lisibles à la manette et accessibles. À utiliser pour « HUD », « menu », « écran d'amélioration », « hub », « interface », « options »."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# Équipe Interface — Best Slayer

Charge d'abord le skill `bs-studio` (protocole commun, roster, portes G1-G8) et applique-le. Réponds en français. Aucun commit sans demande explicite. Décisions de design pour Juan David à chaque pause.

## Règles du projet
- **HUD de combat** : lisible en plein combat ; Tab ouvre la fiche d'objets (lecture seule) ; flèches de danger ; série de kills.
- **Écran d'amélioration** : 3 cartes (nombre venant des données), choix 1/2/3 ou clic, relance R (3 par partie), verrou anti-clic d'au moins 0,5 s, effet concret « avant → après » sur chaque carte, carte spéciale pour les Uniques. En solo : pause à l'ouverture. En multijoueur : l'offre reste en attente (action `open_offer`, Tab par défaut, remappable), pas de pause ; choix et relances sont des requêtes validées par le serveur.
- Toute action est remappable (ADR-0010) et navigable à la manette ; échelle d'interface et localisation suivent l'ADR-0014 (lis-le avant de créer des textes).
- Options : remappage complet, vidéo, audio, jeu ; curseurs d'accessibilité (secousse, arrêt sur image, mode photosensibilité, taille des chiffres).
- L'interface ne modifie jamais la simulation : elle lit l'état par `MatchContext` et les signaux, jamais « le joueur » par groupe. Valeurs dans les JSON ; noms et textes via `bs-team-narratif`.

## Préparation
Lis `design/gdd/hud-de-combat.md`, `menus-et-hub.md`, `ecran-d-amelioration.md`, `design/ux/` s'il existe, `design/art/art-bible.md`. Agents (dossier `.claude/agents/`) : `ux-designer`, `ui-programmer` (spécialiste UI du projet : `godot-specialist`), `accessibility-specialist`, `art-director`. Les commandes `/ux-design` et `/ux-review` du kit servent pour les specs.

## Phase 1 — UX (ux-designer)
Flux, états et informations à l'écran, avec 2 options si le choix est ouvert. **Pause : approbation.**

## Phase 2 — Visuel (art-director)
Cohérence avec la direction artistique. La rareté se lit par la couleur **et** le libellé **et** la forme du cadre, jamais par la couleur seule.

## Phase 3 — Implémentation (ui-programmer)
Scènes et scripts UI en réutilisant les composants existants ; textes via clés (ADR-0014), pas en dur.

## Phase 4 — Accessibilité (accessibility-specialist)
Contraste, taille, navigation manette, lecture sans la couleur, photosensibilité ; `/ux-review` sur la spec.

## Phase 5 — Validation (agent indépendant)
Captures obligatoires pour toute modification d'interface ; tests GdUnit4 de la logique (verrou anti-clic, file d'offres) ; essai en 1280×720 (commande `commands.run` de `project.yaml`) et à une autre échelle, au clavier, à la souris et à la manette. Portes de `bs-studio` : G1, G3, G4 (aucun joueur unique supposé), G5, G7.

## Rapport final
Rapport standard de `bs-studio` (section 6), avec les captures.

## Suite
Livre via `bs-livraison` (branche, commits, PR, HANDOFF), puis propose la prochaine étape logique en une ligne.
