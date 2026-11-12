# Story 002: Gestionnaire de voix : 48 voix, 4 par son, priorités, vol de voix, variations

> **Epic**: Sons & musique
> **Status**: Ready
> **Layer**: Presentation
> **Type**: Logic
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/sons-et-musique.md` — R2, R3, R4 ; CA-02, CA-04
**Requirement**: `TR-sons-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0013 / ADR-0007 (hasard cosmétique)
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [ ] Modèle pur `AudioVoiceModel` : au plus 48 voix, au plus 4 instances d'un même son (la plus ancienne est coupée si le nouveau son est plus prioritaire ou de même priorité ; sinon refus)
- [ ] Vol de voix : à 48, la voix la moins prioritaire (puis la plus ancienne) est coupée ; un P1 n'est jamais coupé
- [ ] 20 explosions au même tick → au plus 4 explosions ; un télégraphe de boss simultané est joué (CA-02)
- [ ] Variantes : jamais deux fois la même d'affilée ; hauteur ±(pitch_variation) et volume ±(volume_variation_db/2) ; aucun flux de gameplay n'avance (CA-04)
- [ ] `AudioService` délègue toutes ses décisions au modèle

---

## Implementation Notes

Le modèle ne connaît que des id de voix, des priorités et des horodatages ; `AudioService` crée/coupe les lecteurs.

---

## Files

- src/core/audio_voice_model.gd (nouveau)
- src/core/audio_service.gd
- tests/unit/audio/audio_voice_model_test.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [ ] Tests unitaires gdUnit4

---

## Dependencies

- Depends on: 001
- Unlocks: 003, 005
