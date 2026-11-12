# Story 003: Événements sonores reliés aux déclencheurs du Feedback, couverture d'audio.json

> **Epic**: Sons & musique
> **Status**: Complete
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

- [x] Les mêmes événements que le Feedback déclenchent les sons : coup porté / reçu (`Combat.events().damage_taken`), mort (`killed`), par une table `feedback_events` dans `audio.json` (plus d'appel en dur nécessaire pour ces cas)
- [x] Pas de doublon : un appel direct existant et l'écouteur ne jouent pas deux fois le même son dans la même image
- [x] F2 : volume plein jusqu'à 5 m, silence au-delà de 40 m ; plancher −18 dB pour les P1 hors champ
- [x] Couverture vérifiée par test : chaque événement joué par le code (`Audio.play("…")`) existe dans `audio.json` ; préparations d'ennemis et de boss listées (manque de fichiers distincts signalé, CA-06)
- [x] Fichiers attendus documentés dans `assets/audio/CREDITS.md`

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — audio_coverage_test.gd (5) ; CA-06 partiel (fichiers à produire, voir notes)

---

## Dependencies

- Depends on: 002
- Unlocks: —

---

## Completion Notes (2026-11-12, session autonome de Claude)

- `audio_service.gd` : écouteurs data-driven sur `Combat.events()` — table `combat_events` (`killed` → `enemy_die`, `projectile_reflected` → `reflect`, `crit` → à produire) et `damage_types` (feu / foudre / faille → à produire) dans `audio.json`. Ce sont les mêmes signaux que ceux du Feedback (`damage_taken` pour les chiffres et étincelles). Les appels directs `Audio.play(...)` déjà placés à côté des appels Feedback (coups, dash, télégraphes, ultime…) sont conservés.
- Doublons : un même son relancé dans les 40 ms à moins de 1,5 m (appel direct + écouteur, ou cinq ennemis touchés par le même coup) n'est joué qu'une fois (`dedup_ms`, `dedup_radius_m`).
- F2 : atténuation calculée par le modèle (`attenuation_db`) au départ du son selon la distance à la caméra de jeu — plein ≤ 5 m, silence ≥ 40 m, P1 jamais sous −18 dB ; le lecteur 3D garde le panoramique (`ATTENUATION_DISABLED`). Réglages `spatial` dans `audio.json`.
- CA-06 non atteint faute de fichiers : Faucheur, Tireur, Tank et boss partagent `telegraph_1.wav`. Le test `test_shared_telegraph_users_are_known` fige cette liste (il faudra le mettre à jour quand un type aura son son). Fichiers attendus listés dans `assets/audio/CREDITS.md` (section « Fichiers attendus »).
- Tests : `tests/unit/audio/audio_coverage_test.gd` (5 : chaque `Audio.play("…")` du code existe dans `audio.json`, tables de combat valides, doublon joué une fois, atténuation F2 et plancher P1, utilisateurs du télégraphe partagé).
