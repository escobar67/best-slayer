# Story 001: Bus de mixage Général / Musique / Effets / Voix / Interface

> **Epic**: Sons & musique
> **Status**: Complete
> **Layer**: Presentation
> **Type**: Integration
> **Estimate**: 1h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/sons-et-musique.md` — R1 ; CA-01
**Requirement**: `TR-sons-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0013 (bus, réglages linéaires par Settings) / ADR-0001
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] `default_bus_layout.tres` : Master (« Général ») ← Musique, Effets, Voix, Interface, chargé au démarrage
- [x] Limiteur sur Général (anti-saturation) ; passe-bas sur Musique, coupé par défaut (pause, story 005)
- [x] Volume Musique à 0 : la musique est muette, les effets restent (CA-01) ; le réglage reste géré par `Settings` (persistant)
- [x] Compensations de bus (`audio.json` → `buses`) appliquées aux sons eux-mêmes : elles ne sont plus écrasées par les réglages du joueur

---

## Implementation Notes

Fichier généré par `tools/audio/make_bus_layout.gd` (API `AudioServer.generate_bus_layout`). `AudioService` garde la création des bus manquants comme repli.

---

## Files

- default_bus_layout.tres (nouveau)
- tools/audio/make_bus_layout.gd (nouveau)
- src/core/audio_service.gd
- assets/data/audio.json
- tests/unit/audio/audio_bus_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — audio_bus_test.gd (4) ; tests/unit/audio + settings : 24 cas verts

---

## Dependencies

- Depends on: —
- Unlocks: 002, 004, 005

---

## Completion Notes (2026-11-12, session autonome de Claude)

- `default_bus_layout.tres` (nouveau, généré par `tools/audio/make_bus_layout.gd`) : Master (« Général » dans les options) ← Musique, Effets, Voix, Interface ; `AudioEffectHardLimiter` sur Master (plafond −0,3 dB) ; passe-bas 900 Hz sur Musique, coupé (activé en pause, story 005). Avant, les bus étaient créés à l'exécution sans limiteur et il n'y avait pas de bus Voix.
- Défaut corrigé : les compensations de bus de `audio.json` (`Musique` −6 dB, `Interface` −3 dB) étaient écrites sur les bus par `AudioService` puis écrasées par `Settings.apply_audio()` (lancé après). Elles s'appliquent maintenant au volume des sons eux-mêmes (`Audio.bus_trim_db(bus)`, aussi dans `MusicService`).
- Le bus Voix n'a pas encore de curseur dans les options (`settings_model.gd` hors de ma zone) : il reste à 0 dB, piloté par Général.
- Tests : `tests/unit/audio/audio_bus_test.gd` (4 : routage vers Général, limiteur et passe-bas, Musique à 0 muette sans toucher Effets — CA-01, compensations lues dans les données). La persistance du réglage est déjà couverte par les tests de `tests/unit/settings` (verts).
