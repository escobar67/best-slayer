---
name: "bs-team-vfx"
description: "Équipe VFX Best Slayer, appelée à la demande : crée ou ajuste un effet visuel (impact, télégraphe, aura, trail, explosion) en respectant la lisibilité et le budget. À utiliser pour « ajoute un effet », « VFX de X », « le télégraphe est illisible »."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# Équipe VFX — Best Slayer

Orchestre des sous-agents pour concevoir, implémenter et valider un effet visuel. Décisions artistiques pour Juan David.

Charge d'abord le skill `bs-studio` (protocole commun, roster, portes G1-G8) et applique-le.

## Contraintes du projet (à respecter)
- **Visuel et local uniquement** (ADR-0005) : un effet ne modifie jamais la simulation. En multijoueur chaque client joue ses effets ; ceux des coéquipiers/adversaires sont allégés (P3 réduit de moitié) et ne secouent pas mon écran.
- **Arrêt sur image** : fige l'affichage (animations, caméra), jamais `Engine.time_scale` ; cumul au plus long, plafond 120 ms par seconde.
- **Priorités** : P1 télégraphes ennemis/boss (jamais réduits, dessinés au-dessus), P2 coups reçus et danger au sol, P3 coups portés et effets d'objets, P4 ambiance. Budget de lisibilité : au-delà du seuil d'effets, P4 puis P3 sont réduits.
- **Couleurs sémantiques** : rouge = corps à corps, vert acide = tirs, orange = feu/explosions, bleu électrique = foudre, violet = Faille, or = récompenses. Grandes surfaces du décor désaturées.
- **Accessibilité** : respecter secousse 0-100 %, arrêt sur image on/off, mode photosensibilité (pas de flash plein écran, max 3 flashs/s).
- **Vu de dos, ce qui part vers l'avant est caché** (leçon répétée les 2026-11-25 et 2026-12-02) : la caméra est derrière le héros, donc un effet lancé devant lui ou depuis une cible dans l'axe du coup est masqué par le héros ou la cible. Faire partir les gerbes sur les côtés et vers le haut, et le vérifier sur une capture depuis la caméra de jeu.
- Toutes les durées, intensités et couleurs dans `assets/data/feedback.json`. Hasard cosmétique via `Rng.cosmetic()`.

## Préparation
Lis `design/gdd/feedback-et-juice.md`, `design/art/art-bible.md`, `docs/architecture/adr-0005-feedback-visuel-local.md`, et le code de `src/core/fx.gd` / `Feedback` pour réutiliser la bibliothèque existante (anneau, rayon, chiffre, flash, secousse, écrasement) avant de créer du neuf. Repère dans `.claude/agents/` le technical-artist, le godot-shader-specialist et le gameplay-programmer.

## Phase 1 — Brief d'effet
Précise : déclencheur (signal de Combat/IA/Objets), priorité P1-P4, couleur sémantique, durée, intensité de secousse/arrêt, jumeau sonore prévu. Pose au plus 2 questions si le ressenti voulu est flou, avec 2 options (subtil / spectaculaire). **Pause si ambigu.**

## Phase 2 — Réalisation (en parallèle)
- **Technical-artist** : particules/mesh/anneaux, en réutilisant la bibliothèque.
- **Shader-specialist** (seulement si un shader est nécessaire) : vérifie les API Godot 4.7 dans `docs/engine-reference/godot/` et le budget GPU.
- **Gameplay-programmer** : branche l'effet sur le signal, ajoute les clés dans `feedback.json`, aucun appel dans la simulation.

## Phase 3 — Validation (agent indépendant)
- Capture depuis la caméra de jeu, en mouvement, avec plusieurs ennemis et d'autres effets à l'écran ; vérifie que les télégraphes P1 restent visibles.
- Test à intensité maximale (ultime, chaîne d'objets) : le budget de lisibilité réduit bien P4/P3.
- Vérifie le mode photosensibilité et la version allégée pour un coéquipier.
- Porte G3 : `accessibility-specialist` relit l'effet (flashs, secousse, arrêt sur image, contraste).
- Porte G2 : `performance-analyst` mesure l'effet à intensité maximale (particules, appels de dessin, budget de 16,6 ms par image).
- Porte G1 : `lead-programmer` relit le branchement (`/code-review`).
- Tests GdUnit4 concernés.

## Rapport final
Rapport standard de `bs-studio` (section 6), avec les captures avant/après et, si nécessaire, le son jumeau à demander à l'équipe son.
