# Story 001: Mouvement relatif à la caméra et saut

> **Epic**: Contrôleur du héros
> **Status**: Complete
> **Layer**: Foundation
> **Type**: Logic
> **Estimate**: M (≈ 4 h)
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/controleur-du-heros.md`
**Requirement**: `TR-controleur-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0006: Simulation à tick fixe 60 Hz avec serveur qui fait autorité
**ADR Decision Summary**: Simulation de gameplay à 60 Hz fixe dans `_physics_process`, serveur (local en solo) détenteur de l'état et du hasard, clients qui envoient leurs entrées.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: HIGH
**Engine Notes**: API réseau 4.7 à prototyper à 2 joueurs avant l'Alpha ; non utilisée dans cette story.

**Control Manifest Rules (this layer)**:
- Required: Toute valeur d'équilibrage vit dans `assets/data/` ; lire par `GameData.get_domain(name)` (lecture seule)
- Forbidden: Modifier un dictionnaire renvoyé par `GameData`
- Guardrail: GameData : chargement < 50 ms et < 2 Mo

---

## Acceptance Criteria

*From GDD `design/gdd/controleur-du-heros.md`, scoped to this story:*

- [x] Entrée (1, 0) et lacet de caméra de 90° : la direction tourne de 90° autour de Y (CA-01).
- [x] `move_speed_mult` est borné à [0,5 ; 2,5] (CA-02).
- [x] Saut de 8 m/s, gravité 21,56 : hauteur ≈ 1,48 m, temps en l'air ≈ 0,74 s (CA-03).
- [x] Saut accepté dans les 0,10 s après avoir quitté un rebord (coyote time) (CA-06).

---

## Implementation Notes

Extraire la logique de mouvement de `src/gameplay/player/` en fonctions pures testables (direction, bornes, hauteur de saut) appelées depuis `_physics_process`. Durées en ticks. Valeurs lues dans `GameData`.

---

## Out of Scope

*Handled by neighbouring stories — do not implement here:*

- Story 002 : dash.
- Story 003 : entrées et signaux.

---

## Files

- `src/gameplay/player/hero_movement.gd`
- `tests/unit/controller/hero_movement_test.gd`

---

## QA Test Cases

N/A — no qa-lead specs at this tier (lean review mode); implement against the Acceptance Criteria above. Squelette de tests :

- **AC-1**: Entrée (1, 0) et lacet de caméra de 90° : la direction tourne de 90° autour de Y (CA-01).
  - Given: entrée (1,0), lacet 90°
  - When: le héros avance
  - Then: direction tournée de 90°
  - Edge cases: valeurs limites du GDD
- **AC-2**: `move_speed_mult` est borné à [0,5 ; 2,5] (CA-02).
  - Given: valeur hors intervalle
  - When: la vitesse est calculée
  - Then: valeur bornée
  - Edge cases: valeurs limites du GDD
- **AC-3**: Saut de 8 m/s, gravité 21,56 : hauteur ≈ 1,48 m, temps en l'air ≈ 0,74 s (CA-03).
  - Given: sol plat
  - When: le héros saute
  - Then: valeurs attendues
  - Edge cases: valeurs limites du GDD
- **AC-4**: Saut accepté dans les 0,10 s après avoir quitté un rebord (coyote time) (CA-06).
  - Given: héros qui quitte un rebord
  - When: saut dans les 0,10 s
  - Then: saut accepté
  - Edge cases: valeurs limites du GDD

---

## Test Evidence

**Story Type**: Logic
**Required evidence**:
- Logic: `tests/unit/controller/hero_movement_test.gd` — must exist and pass

**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-11) — tests/unit/controller/hero_movement_test.gd

---

## Dependencies

- Depends on: `production/epics/donnees-equilibrage/story-001-chargeur-et-validation.md`
- Unlocks: `story-002-dash.md`, `story-003-entrees-et-signaux.md`

---

## Implementation Status

**Fait (2026-11-08)** : `src/gameplay/player/hero_movement.gd` (F1, F2, F3, F7 en fonctions pures, testées : CA-01, CA-02, CA-03). `player.gd` utilise `camera_relative_direction` (comportement identique). **Écarts avec le GDD, volontairement non modifiés pour ne pas changer la sensation de jeu** : pas de coyote time (CA-06) ; `move_speed_mult` n'est pas encore borné dans `player.gd` (CA-02) ; durées en secondes et non en ticks. À trancher avec Juan David avant de les corriger.

## Completion Notes (2026-11-11, session autonome de Claude)

- **Aligné sur le GDD** (décision de Juan David du 2026-11-10, `production/daily-reports/REPONSES.md` §2) :
  - coyote time de **6 ticks (0,10 s)** : `HeroMovement.can_jump(grounded, air_ticks, coyote_ticks, jump_spent)` ; un seul saut par séquence en l'air (le coyote time ne donne pas de double saut) ;
  - `move_speed_mult` **borné à [0,5 ; 2,5]** côté contrôleur (`HeroMovement.target_speed`), aussi pour la vitesse de sortie du dash ;
  - F6 : lissage du champ de vision avec **k = 20** (au lieu de 12).
- **Nouvelles données** : `assets/data/hero_controller.json` (domaine `hero_controller`, ajouté au manifeste) : accélération, contrôle en l'air, rotation, bornes de vitesse, saut, gravité, coyote time, dash (vitesse, ticks, recharge plancher, dashs aériens, FOV), mémoire d'entrée. Les `@export` de `player.gd` ne servent plus que de valeurs de repli.
- Vitesse de base et recharge du dash restent par héros (`heroes/<id>.json`).
- À valider en jeu par Juan David : la sensation du coyote time (GDD Open Question 1).
