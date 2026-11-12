# Story 005: Ducking pendant un télégraphe de boss, musique filtrée en pause

> **Epic**: Sons & musique
> **Status**: Ready
> **Layer**: Presentation
> **Type**: Integration
> **Estimate**: 1h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/sons-et-musique.md` — R2 ; CA-03 ; Edge Cases (pause solo)
**Requirement**: `TR-sons-001`, `TR-sons-002`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0013
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [ ] Pendant un télégraphe de boss (événement P1 marqué `duck`), la musique et les sons P4 baissent de 4 dB (`duck_db`) pendant sa durée, puis reviennent (CA-03)
- [ ] Pause solo : la musique continue, filtrée (passe-bas du bus Musique) plutôt que coupée ; les effets 3D sont en pause
- [ ] Valeurs dans `audio.json` (`duck_db`, `duck_hold_s`)

---

## Implementation Notes

Le modèle de voix calcule l'atténuation ; `MusicService` l'applique à ses couches.

---

## Files

- src/core/audio_voice_model.gd
- src/core/audio_service.gd
- src/core/music_service.gd
- assets/data/audio.json
- tests/unit/audio/audio_ducking_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [ ] Tests gdUnit4

---

## Dependencies

- Depends on: 002, 004
- Unlocks: —
