# Story 004: Musique adaptative : intensité F1, 3 couches, repli sur piste unique

> **Epic**: Sons & musique
> **Status**: Complete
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

- [x] F1 : `I = clamp(0,5 × vivants/max_alive + 0,3 × (1 − PV/PV_max) + 0,2 × min(w/20, 1), 0, 1)` lissée sur 2 s ; 20/30, 50 %, vague 10 → 0,58 (CA-05)
- [x] Couche base toujours ; percussions à I ≥ 0,35 ; cuivres/chœurs à I ≥ 0,7 ; fondus de 1,5 s
- [x] Thème de boss pendant le combat de boss (fondu de 2 s) ; hub/menus : base seule
- [x] Repli : si un thème n'a pas ses 3 couches mais une piste unique `<thème>.ogg|wav`, elle joue seule ; si rien, silence propre (aucune erreur)
- [x] Réglages dans `audio.json` (`music`), fichiers attendus documentés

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — music_model_test.gd (9) ; tests/unit/audio + feedback : 70 cas verts

---

## Dependencies

- Depends on: 001
- Unlocks: 005

---

## Completion Notes (2026-11-12, session autonome de Claude)

- `music_model.gd` : intensité F1 (`intensity(vivants, max_alive, PV/PV_max, vague)`), lissage exponentiel sur 2 s, couches par seuils (base toujours, percussions ≥ 0,35, cuivres/chœurs ≥ 0,7), fondus à vitesse constante (couche 1,5 s, changement de thème/boss 2 s), thème `hub` pour les menus, résolution des fichiers avec repli (`resolve_files` : 3 couches `.ogg` puis `.wav` → piste unique `<thème>.ogg|wav` → rien). Réglages dans `audio.json` → `music` (`MusicModel.configure`).
- **Changement de comportement** : avant, les couches suivaient seulement le nombre d'ennemis (tension pleine à 10, combat de 12 à 28). Elles suivent maintenant la formule F1 du GDD (ennemis rapportés à `max_alive`, PV manquants, avancée des vagues) ; les couches s'ouvrent par seuils au lieu de monter progressivement. Retour arrière : remettre `weights` à `[1, 0, 0]` et baisser les seuils dans `audio.json`.
- `music_service.gd` : lit `WaveManager.max_alive()` / `current_wave` et la vie du héros ; repli propre (hub → arène ; boss sans fichiers → arène ; rien → silence sans erreur) ; mode piste unique (un seul lecteur au volume de la couche la plus forte) ; `.ogg` et `.mp3` bouclés via `loop`. `set_target(thème, couches, manual)` : forçage durable possible pour les tests.
- Fichiers présents : `arena_0..2.wav` et les 3 thèmes de boss en 3 couches (boucles provisoires). Fichiers attendus (hub, OGG définitifs) documentés dans `assets/audio/CREDITS.md`. `music/_local/` jamais publié (inchangé).
- Tests : `tests/unit/audio/music_model_test.gd` réécrit (9 : CA-05 0,58 → base + percussions, bornes et seuils, lissage ~2 s, thèmes de boss et hub, fin de partie / héros mort, durées de fondu, repli 3 couches → piste unique → rien, réglages lus dans `audio.json`, thèmes livrés complets).
