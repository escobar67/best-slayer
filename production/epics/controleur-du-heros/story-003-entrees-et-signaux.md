# Story 003: InputFrame, LocalInput et signaux de mouvement

> **Epic**: Contrôleur du héros
> **Status**: Complete
> **Layer**: Foundation
> **Type**: Integration
> **Estimate**: M (≈ 4 h)
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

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

**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-11) — tests/integration/controller/input_frame_test.gd, tests/unit/controller/hero_signals_test.gd

---

## Dependencies

- Depends on: `story-001-mouvement-et-saut.md`
- Unlocks: None

---

## Implementation Status

**Fait (2026-11-08)** : les signaux `jumped`, `dashed`, `landed` existent (testé). **Reste** : `dashed(direction)` sans paramètre aujourd'hui ; `InputFrame` / `LocalInput` (ADR-0010) non créés, à faire avec le `MatchServer`.

## Completion Notes (2026-11-11, session autonome de Claude)

- `InputFrame` (`src/gameplay/player/input_frame.gd`) : tick, direction (≤ 1), lacet de caméra, fronts de boutons
  (saut, dash, attaque, compétence, ultime) ; `to_dict` / `from_dict` compacts (boutons en bits) pour le réseau et le rejeu.
- `LocalInput` (`src/gameplay/player/local_input.gd`, enfant créé par le héros) : **seul script du gameplay qui lit `Input`**
  (test-lint `test_simulation_never_reads_input_singleton`). Il mémorise les appuis entre deux ticks, gère la capture de
  la souris (le clic de recapture ne déclenche pas d'attaque) et la caméra (souris, stick droit).
- `player.gd` : un paquet par tick (`_next_frame`) ; `push_input_frame(frame)` permet au serveur, aux rejeux et aux tests
  d'injecter des entrées. Attaque, compétence et ultime passent aussi par le paquet (≤ 1 tick de décalage).
- **Mémoire d'entrée (F7)** pour le saut et le dash : 7 ticks (0,12 s, `hero_controller.json` → `input.buffer_seconds`).
  **Écart assumé** : le GDD parle de « temps réel » parce que l'ancien hit-stop ralentissait `Engine.time_scale` ;
  depuis l'ADR-0005 le hit-stop ne ralentit plus la simulation, la mémoire en ticks est donc équivalente et rejouable.
- `dashed(direction: Vector3)` émis avec la direction normalisée du dash.
- Priorité physique du héros `-10` (GDD, cas « dash au même tick qu'un coup ennemi »).
- **Reste (Alpha)** : `MatchServer.submit_input` et la prédiction / réconciliation à 2 joueurs (hors périmètre de la story).
