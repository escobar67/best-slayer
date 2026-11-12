# Story 004: Musique adaptative : intensité F1, 3 couches, repli sur piste unique

> **Epic**: Sons & musique
> **Status**: Ready
> **Layer**: Presentation
> **Type**: Logic
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/sons-et-musique.md` — R9 ; F1 ; CA-05 ; Edge Cases (boss : fondu de 2 s)
**Requirement**: `TR-sons-002`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0013 (MusicModel pur, couches `<thème>_<couche>`)
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [ ] F1 : `I = clamp(0,5 × vivants/max_alive + 0,3 × (1 − PV/PV_max) + 0,2 × min(w/20, 1), 0, 1)` lissée sur 2 s ; 20/30, 50 %, vague 10 → 0,58 (CA-05)
- [ ] Couche base toujours ; percussions à I ≥ 0,35 ; cuivres/chœurs à I ≥ 0,7 ; fondus de 1,5 s
- [ ] Thème de boss pendant le combat de boss (fondu de 2 s) ; hub/menus : base seule
- [ ] Repli : si un thème n'a pas ses 3 couches mais une piste unique `<thème>.ogg|wav`, elle joue seule ; si rien, silence propre (aucune erreur)
- [ ] Réglages dans `audio.json` (`music`), fichiers attendus documentés

---

## Implementation Notes

`MusicModel` reste pur et testé ; `MusicService` lit MatchServer, la vague (`WaveManager.current_wave`, `max_alive`) et la vie du héros.

---

## Files

- src/core/music_model.gd
- src/core/music_service.gd
- assets/data/audio.json
- tests/unit/audio/music_model_test.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [ ] Tests unitaires gdUnit4

---

## Dependencies

- Depends on: 001
- Unlocks: 005
