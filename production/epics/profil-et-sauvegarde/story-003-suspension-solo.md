# Story 003: Suspension solo entre deux vagues et reprise

> **Epic**: Profil & sauvegarde
> **Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-11) — tests/unit/profile/profile_v2_test.gd, tests/unit/settings/settings_load_test.gd
> **Layer**: Core
> **Type**: Integration
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/profil-et-sauvegarde.md` (Core Rules 10, 11, 12 ; F4 ; Edge Cases mise à jour, fichier modifié à la main)
**Requirement**: `TR-profil-004`

**ADR Governing Implementation**: ADR-0009, ADR-0007
**ADR Decision Summary**: `suspend.json` (graine, `Rng.snapshot()`, état de partie et du héros, `data_version`,
`content_hash`) écrit uniquement entre deux vagues en solo, effacé **avant** la reprise.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM (déterminisme de la vague reprise)

**Control Manifest Rules** : flux de hasard nommés uniquement ; l'autorité serveur reste seule à décider des apparitions.

---

## Acceptance Criteria

- [x] CA-08 — Vague en cours : `can_suspend()` faux ; pause entre vagues (BREAK) ou préparation (PREP) : vrai.
- [x] CA-09 — Suspension après la vague 6 (niveau 9, 4 objets, 2 relances, 1 réapparition) → la reprise démarre la vague 7
      avec exactement cet état, `suspend.json` n'existe plus, et la vague 7 est identique (mêmes apparitions, même ordre)
      à celle d'une partie non suspendue de même graine.
- [x] CA-10 — Partie reprise puis plantage → au relancement, défaite (abandon) et aucune reprise possible.
- [x] CA-11 — `suspend.json` modifié à la main ou d'une autre `data_version` → reprise refusée avec message, défaite
      enregistrée avec la graine et le héros du fichier.
- [x] `suspend.json` passe par la même écriture atomique que le profil (sans secours : `.tmp` → relecture → renommage).
- [x] Bonus actifs et série de kills remis à zéro à la reprise (F4).

---

## Implementation Notes

- Le chemin est déjà largement en place : `wave_manager.can_suspend/suspend/_restore`, `ProfileService.save_suspend/
  take_suspend`, marqueur réécrit par `match_server.start()` à la reprise (CA-10 couvert par construction — à prouver).
- Écarts trouvés : (1) `save_suspend` écrit directement `suspend.json`, sans `.tmp` ; (2) `take_suspend` lit la graine
  d'un fichier rejeté via `data` vide → l'abandon est enregistré avec la graine 0 ; lire l'en-tête brut avant validation.
- CA-09 : comparer la liste des apparitions de la vague 7 (type + point + tick) entre une partie continue et une partie
  suspendue/reprise, en tête de `tests/integration/profile/`.

---

## Files

- src/core/profile_service.gd, src/gameplay/waves/wave_manager.gd (minimal, additif)
- tests/integration/profile/profile_suspend_window_test.gd, profile_suspend_resume_test.gd, profile_resume_crash_test.gd
- tests/unit/profile/profile_suspend_invalid_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [ ] Tests à écrire puis passer

---

## Dependencies

- Depends on: story-001, story-002
- Unlocks: menus-et-hub story-001
