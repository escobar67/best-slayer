# Story 003: InputFrame, LocalInput et signaux de mouvement

> **Epic**: Contrôleur du héros
> **Status**: Complete
> **Layer**: Foundation
> **Type**: Integration
> **Estimate**: M (≈ 4 h)
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-09

## Context

**GDD**: `design/gdd/controleur-du-heros.md`
**Requirement**: `TR-controleur-003`, `TR-controleur-004`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0010: Entrées : actions de la carte d'entrées, remappage et manette partielle
**ADR Decision Summary**: Actions nommées lues uniquement par `LocalInput`, qui produit un `InputFrame` horodaté par tick envoyé au serveur.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM
**Engine Notes**: Ne jamais tester `event.device == 0` ; vérifier `InputMap` en 4.7.

**Control Manifest Rules (this layer)**:
- Required: Toute valeur d'équilibrage vit dans `assets/data/` ; lire par `GameData.get_domain(name)` (lecture seule)
- Forbidden: Modifier un dictionnaire renvoyé par `GameData`
- Guardrail: GameData : chargement < 50 ms et < 2 Mo

---

## Acceptance Criteria

*From GDD `design/gdd/controleur-du-heros.md`, scoped to this story:*

- [x] Les signaux `jumped`, `dashed(direction)` et `landed` sont émis (CA-09).
- [x] `LocalInput` produit un `InputFrame` par tick pour le héros local ; la simulation ne lit jamais `Input.*` (CA-08, partie locale).

---

## Implementation Notes

Créer `InputFrame` (direction, saut, dash, attaque, tick) et `LocalInput`. Le contrôleur lit uniquement l'`InputFrame`. En solo, `MatchServer` local reçoit les paquets comme en multijoueur. Ne jamais tester `event.device == 0`. La prédiction et la correction client relèvent de l'Alpha.

---

## Out of Scope

*Handled by neighbouring stories — do not implement here:*

- Remappage persistant (épopée Profil & Menus).
- Prédiction client à 2 joueurs (Alpha).

---

## Files

- `src/gameplay/player/input_frame.gd`
- `src/gameplay/player/local_input.gd`
- `tests/integration/controller/input_frame_test.gd`

---

## QA Test Cases

N/A — no qa-lead specs at this tier (lean review mode); implement against the Acceptance Criteria above. Squelette de tests :

- **AC-1**: Les signaux `jumped`, `dashed(direction)` et `landed` sont émis (CA-09).
  - Given: un saut, un dash, un atterrissage
  - When: l'action se produit
  - Then: signal émis
  - Edge cases: valeurs limites du GDD
- **AC-2**: `LocalInput` produit un `InputFrame` par tick pour le héros local ; la simulation ne lit jamais `Input.*` (CA-08, partie locale).
  - Given: un héros local en solo
  - When: un tick de physique s'exécute
  - Then: le contrôleur consomme l'`InputFrame`
  - Edge cases: valeurs limites du GDD

---

## Test Evidence

**Story Type**: Integration
**Required evidence**:
- Integration: `tests/integration/controller/input_frame_test.gd` OU document de playtest

**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-09) — tests/unit/controller/input_frame_test.gd, tests/integration/controller/input_frame_test.gd

---

## Dependencies

- Depends on: `story-001-mouvement-et-saut.md`
- Unlocks: None

---

## Implementation Status

**Fait (2026-11-08)** : les signaux `jumped`, `dashed`, `landed` existent (testé). **Reste** : `dashed(direction)` sans paramètre aujourd'hui ; `InputFrame` / `LocalInput` (ADR-0010) non créés, à faire avec le `MatchServer`.

---

## Completion Notes

**Terminé le** 2026-11-09 (session autonome, suite 231/231 verte).

**Réalisé :**
- `InputFrame` (tick, déplacement, lacet, fronts de boutons ; sérialisable) et `LocalInput` (seul lecteur de `Input`, caméra souris/manette).
- Le héros consomme un `InputFrame` par tick ; `submit_frame` permet le rejeu et le réseau ; rejouer les mêmes paquets donne la même trajectoire (test).
- Signaux `jumped`, `dashed(direction)`, `landed` testés ; test de contrat : `player.gd` ne lit jamais `Input`.

**Écarts / points à suivre :**
- En solo, `LocalInput` alimente directement le héros (pas encore via `MatchServer.submit_input`) : le passage par le serveur viendra avec le réseau (ADR-0015).
