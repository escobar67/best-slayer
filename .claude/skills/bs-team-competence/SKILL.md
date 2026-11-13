---
name: "bs-team-competence"
description: "Équipe Compétences Best Slayer : crée ou modifie une pièce du kit d'un héros (attaque, compétence, ultime, passif) ou un héros entier. À utiliser pour « nouvelle compétence », « nouvel ultime », « nouveau héros », « passif »."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# Équipe Compétences — Best Slayer

Orchestre des sous-agents pour créer une pièce de kit ou un héros. Réponds en français. Décisions pour Juan David à chaque pause ; aucun commit sans demande explicite.

Charge d'abord le skill `bs-studio` (protocole commun, roster, portes G1-G8) et applique-le.

## Préparation
Lis `project.yaml`, `design/gdd/heros-et-competences.md`, `design/gdd/controleur-du-heros.md`, `design/gdd/combat-et-degats.md`, `assets/data/heroes/` et `design/art/art-bible.md`. Repère dans `.claude/agents/` : game-designer, systems-designer, gameplay-programmer, technical-artist, qa-tester.

## Règles du projet
- **Kit en 4 pièces** : Attaque (clic gauche, propre au héros), Compétence (clic droit, à recharge), Ultime (E, jauge 0-100 conservée à la mort, remise à 0 en fin de partie), Passif (toujours actif). Le joueur n'apprend que 6 actions : n'ajoute pas de touche.
- **Le passif doit lier au moins deux pièces du kit** ; un passif qui ajoute juste une stat est refusé.
- Chaque héros a un rôle (Rempart, Combattant, Assassin, Tireur, Arcaniste, Soutien) et des stats dans les bandes du rôle. **Score de puissance F1 dans [0,95 ; 1,05]** de la référence (Fantassin Rouillé) : calcule-le explicitement.
- Attaques par phases en ticks (préparation → active → récupération), détection par requêtes de forme (ADR-0004), dégâts via `Combat.apply(DamagePacket)`, simulation à 60 Hz, aucune logique de gameplay dans `_process`.
- Valeurs dans `assets/data/heroes/<id>.json`, jamais en dur. Composants réutilisés (`HeroBase` + composants de kit, ADR-0003).
- Serveur autoritaire : il valide lancers, recharge et jauge ; le client prédit animation et son. Tout code doit fonctionner avec N héros.
- Pas de puissance persistante ; en PVP chaque héros n'est pris qu'une fois par équipe.
- Les objets modifient les pièces par étiquette (`attack`, `skill`, `ultimate`, `passive`) : prévois ces points d'accroche.

## Phase 1 — Design (game-designer + systems-designer)
Boucle de maîtrise (« facile à prendre en main, difficile à maîtriser »), télégraphe lisible, risque/récompense, coût de jauge, score F1. Pour un héros entier : rôle, stats, les 4 pièces, silhouette. 2 options si ambigu. **Pause : approbation.** Porte G6 : `creative-director` pour un nouveau héros (rôle, identité, fantasme), selon le mode de revue.

## Phase 2 — Implémentation (en parallèle)
- **Gameplay-programmer** : données + composant de la pièce, entrées réutilisant le Contrôleur existant.
- **Technical-artist** : animation/modèle si nécessaire (visuel d'abord via `bs-team-asset`, intégration ensuite).
- **VFX/son** : appelle `bs-team-vfx` / `bs-team-son` pour la télégraphie et l'impact.
- **HUD** : recharge, jauge d'ultime, marques ; lisible à la manette.

## Phase 3 — Vérification (qa-tester indépendant)
Tests GdUnit4 (recharge, jauge, phases en ticks, déterminisme), vérification en jeu depuis la caméra de jeu : mouvement, dash, plusieurs ennemis, interruption/étourdissement, et un second héros pour confirmer l'absence d'hypothèse de joueur unique. Propose ensuite `bs-team-equilibrage`. Portes de `bs-studio` : G1 `lead-programmer` (`/code-review`), G2 `performance-analyst`, G5 `data_version`, G7 story.

## Rapport final
Pièce(s) créée(s), score F1, fichiers touchés, résultats réels des tests, points à valider au ressenti, commande ou scène pour reproduire.

## Suite
Livre via `bs-livraison` (branche, commits, PR, HANDOFF), puis propose la prochaine étape logique en une ligne.
