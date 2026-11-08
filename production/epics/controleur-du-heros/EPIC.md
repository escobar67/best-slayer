# Epic: Contrôleur du héros

> **Layer**: Foundation
> **GDD**: design/gdd/controleur-du-heros.md
> **Architecture Module**: Hero controller, LocalInput / InputRemapper, budget de performance
> **Status**: Ready
> **Stories**: 3 stories créées — voir le tableau ci-dessous

## Overview

Le Contrôleur du héros transforme les entrées du joueur (clavier-souris, manette partielle) en mouvement d'un héros en 3e personne : **déplacement relatif à la caméra, saut, dash invulnérable, orientation du corps et caméra orbitale**. C'est le premier contact du joueur avec le jeu et la base de tout le reste : chaque esquive, chaque placement pour la lame boomerang, chaque fuite devant un bond ennemi passe par lui. Il doit être **lisible en deux minutes** (bouger, sauter, dasher) et offrir un **plafond de maîtrise** (timing du dash, annulation d'attaque, placement).

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0002: Communication par signaux et services (autoloads) | chaque système émet des **signaux** typés pour ses événements ; quelques **autoloads** (services) seulement pour l'état global (GameData, Rng, Profile, Settings, Feedback, Audio) ; interdiction de… | LOW |
| ADR-0004: Détection des coups : zones actives balayées par la physique | détection par **requêtes de forme** de la physique (`PhysicsShapeQueryParameters3D` / `ShapeCast3D`) sur des calques dédiés, exécutées à chaque tick de physique pendant la phase active, avec un… | MEDIUM |
| ADR-0006: Simulation à tick fixe 60 Hz avec serveur qui fait autorité | simulation de gameplay à tick fixe 60 Hz (`_physics_process`), un serveur (local en solo) qui détient l'état et le hasard, des clients qui envoient leurs entrées, prédisent leur héros et… | HIGH |
| ADR-0010: Entrées : actions de la carte d'entrées, remappage et manette partielle | toutes les actions de jeu sont des actions nommées de la carte d'entrées Godot, lues uniquement par un composant d'entrée local qui produit un paquet d'entrées horodaté par tick, envoyé au serveur… | MEDIUM |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-controleur-001 | Contrôleur CharacterBody3D (Jolt) dont la logique tourne à tick fixe 60 Hz | ADR-0006 ✅ |
| TR-controleur-002 | Touches remappables dès le MVP via la carte d'entrées ; clavier-souris complet, manette partielle | ADR-0010 ✅ |
| TR-controleur-003 | Serveur qui fait autorité sur le mouvement ; entrées horodatées et prédiction client | ADR-0006 ✅ |
| TR-controleur-004 | Télémétrie des actions (jumped, dashed, landed) émise en signaux | ADR-0002 ✅ |
| TR-controleur-005 | États imposés par Combat (ralenti, étourdi, recul, direction d'attaque) via une interface définie | ADR-0004 ✅ |

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/controleur-du-heros.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)

## Stories

| # | Story | Type | Estimate | Status |
|---|-------|------|----------|--------|
| 001 | [Mouvement relatif à la caméra et saut](story-001-mouvement-et-saut.md) | Logic | M | In Progress |
| 002 | [Dash : durée, invulnérabilité et recharge](story-002-dash.md) | Logic | S | In Progress |
| 003 | [InputFrame, LocalInput et signaux de mouvement](story-003-entrees-et-signaux.md) | Integration | M | In Progress |
