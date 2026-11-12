# Story 003: Événements sonores reliés aux déclencheurs du Feedback, couverture d'audio.json

> **Epic**: Sons & musique
> **Status**: Ready
> **Layer**: Presentation
> **Type**: Integration
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/sons-et-musique.md` — R5, R6, R7, R8 ; F2 ; CA-06 ; Interactions (Feedback)
**Requirement**: `TR-sons-003`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0002 (signaux) / ADR-0001 (audio.json)
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [ ] Les mêmes événements que le Feedback déclenchent les sons : coup porté / reçu (`Combat.events().damage_taken`), mort (`killed`), par une table `feedback_events` dans `audio.json` (plus d'appel en dur nécessaire pour ces cas)
- [ ] Pas de doublon : un appel direct existant et l'écouteur ne jouent pas deux fois le même son dans la même image
- [ ] F2 : volume plein jusqu'à 5 m, silence au-delà de 40 m ; plancher −18 dB pour les P1 hors champ
- [ ] Couverture vérifiée par test : chaque événement joué par le code (`Audio.play("…")`) existe dans `audio.json` ; préparations d'ennemis et de boss listées (manque de fichiers distincts signalé, CA-06)
- [ ] Fichiers attendus documentés dans `assets/audio/CREDITS.md`

---

## Implementation Notes

Écouteur dans `AudioService` sur `Combat.events()` ; aucun changement de gameplay.

---

## Files

- src/core/audio_service.gd
- assets/data/audio.json
- assets/audio/CREDITS.md
- tests/unit/audio/audio_coverage_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [ ] Tests gdUnit4

---

## Dependencies

- Depends on: 002
- Unlocks: —
