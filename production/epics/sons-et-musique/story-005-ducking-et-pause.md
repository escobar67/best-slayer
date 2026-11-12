# Story 005: Ducking pendant un télégraphe de boss, musique filtrée en pause

> **Epic**: Sons & musique
> **Status**: Complete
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

- [x] Pendant un télégraphe de boss (événement P1 marqué `duck`), la musique et les sons P4 baissent de 4 dB (`duck_db`) pendant sa durée, puis reviennent (CA-03)
- [x] Pause solo : la musique continue, filtrée (passe-bas du bus Musique) plutôt que coupée ; les effets 3D sont en pause
- [x] Valeurs dans `audio.json` (`duck_db`, `duck_hold_s`)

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — audio_ducking_test.gd (5) ; audio + feedback + rng : 107 cas verts

---

## Dependencies

- Depends on: 002, 004
- Unlocks: —

---

## Completion Notes (2026-11-12, session autonome de Claude)

- Ducking : `audio_voice_model.gd` (`start_duck`, `duck_db`, règle `ducks`) ; `AudioService` le déclenche quand un son marqué `duck` démarre (`boss_slam` : toujours ; `telegraph` : `"boss"` = seulement si un boss est dans l'arène), pendant la durée du son (au moins `duck_hold_s` = 1 s). La musique (`MusicService`) et les sons P4 baissent de `duck_db` = −4 dB, puis reviennent.
- Décision : les bosses appellent le même événement `telegraph` que les ennemis (fichiers d'autres agents, non modifiés) ; la règle `"boss"` évite de toucher à leur code mais baisse aussi la musique pour un télégraphe d'ennemi pendant un combat de boss. Un événement `boss_telegraph` dédié serait plus juste (à faire avec les sons de préparation par type).
- Pause solo : `MusicService` active le passe-bas du bus Musique tant que `get_tree().paused` (musique étouffée, pas coupée) ; les lecteurs d'effets 3D sont en `PROCESS_MODE_PAUSABLE` (figés en pause), les sons d'interface continuent.
- `docs/architecture/adr-0013-audio-bus-et-musique-adaptative.md` : amendement du 2026-11-12 (bus, modèle de voix, F1, repli, ducking).
- Vérification : partie lancée sous xvfb avec affichage (capture `offer`) : aucune erreur de script de `Audio` / `Music` (pilote audio factice faute de carte son dans la VM). À écouter par Juan David : voir « Ce qui reste ».
- Tests : `tests/unit/audio/audio_ducking_test.gd` (5 : −4 dB pendant la durée puis retour — CA-03, télégraphes qui se chevauchent, règles lues dans `audio.json`, passe-bas en pause sans couper le bus, aucun ducking au repos).
