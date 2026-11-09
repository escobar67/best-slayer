# Story 002: Dash : durée, invulnérabilité et recharge

> **Epic**: Contrôleur du héros
> **Status**: Complete
> **Layer**: Foundation
> **Type**: Logic
> **Estimate**: S (≈ 2 h)
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-09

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

- [x] Dash par défaut : 9 ticks à 24 m/s (≈ 3,6 m), invulnérable pendant le dash, recharge démarrée au début (CA-04).
- [x] Un dash aérien déjà utilisé est refusé en l'air et rechargé à l'atterrissage (CA-05).

---

## Implementation Notes

Le dash est une machine d'états en ticks (pas de `Timer`). L'invulnérabilité est exposée à `Combat` par `is_dashing`.

---

## Out of Scope

*Handled by neighbouring stories — do not implement here:*

- Entrées et signaux (story 003).

---

## Files

- `src/gameplay/player/hero_dash.gd`
- `tests/unit/controller/hero_dash_test.gd`

---

## QA Test Cases

N/A — no qa-lead specs at this tier (lean review mode); implement against the Acceptance Criteria above. Squelette de tests :

- **AC-1**: Dash par défaut : 9 ticks à 24 m/s (≈ 3,6 m), invulnérable pendant le dash, recharge démarrée au début (CA-04).
  - Given: dash par défaut
  - When: le dash est déclenché
  - Then: durée, distance et invulnérabilité attendues
  - Edge cases: valeurs limites du GDD
- **AC-2**: Un dash aérien déjà utilisé est refusé en l'air et rechargé à l'atterrissage (CA-05).
  - Given: dash aérien utilisé
  - When: le héros est encore en l'air
  - Then: second dash refusé
  - Edge cases: valeurs limites du GDD

---

## Test Evidence

**Story Type**: Logic
**Required evidence**:
- Logic: `tests/unit/controller/hero_dash_test.gd` — must exist and pass

**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-09) — tests/integration/controller/input_frame_test.gd

---

## Dependencies

- Depends on: `story-001-mouvement-et-saut.md`
- Unlocks: None

---

## Implementation Status

**Fait (2026-11-08)** : formules du dash testées (CA-04, valeurs du GDD). **Écarts** : le code a `dash_duration` = 0,16 s (≈ 9,6 ticks, 3,84 m) contre 9 ticks (0,15 s, 3,6 m) au GDD ; pas de limite « un dash en l'air » (CA-05) ; la recharge démarre bien au début du dash. À trancher avant de modifier.

---

## Completion Notes

**Terminé le** 2026-11-09 (session autonome, suite 231/231 verte).

**Réalisé :**
- Dash en ticks (`dash_ticks` = 9 à 24 m/s), invulnérable, recharge lancée au début.
- Un seul dash aérien, rechargé à l'atterrissage.

**Écarts / points à suivre :**
- `dash_duration` (secondes) reste dans le héros pour compatibilité mais n'est plus utilisé par la simulation.
