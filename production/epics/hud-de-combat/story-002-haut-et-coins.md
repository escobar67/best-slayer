# Story 002: Haut de l'écran et coins : vague, temps, chrono, kills, série, vies, relances

> **Epic**: HUD de combat
> **Status**: Complete
> **Layer**: Presentation
> **Type**: UI
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/hud-de-combat.md` — Core Rules R1, R2 ; Edge Cases (boss + vague spéciale) ; CA-01, CA-02, CA-07
**Requirement**: `TR-hud-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0002 / ADR-0014
**ADR Decision Summary**: le HUD écoute les signaux (héros local, Vagues, Boss, MatchServer) et n'écrit jamais l'état ; interface construite en code, échelle par réglage joueur
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Haut centre : numéro de vague, type de vague spéciale, **temps restant** de la vague, chrono de partie (CA-01)
- [x] Pendant un boss : la barre de boss **remplace** la zone de vague (CA-07)
- [x] Haut gauche : kills et série de kills
- [x] Bas droite : réapparitions restantes (♥ ×N) ; bas gauche : relances restantes et offres en attente
- [x] Centre libre : aide des touches masquée après la préparation (CA-02)
- [x] Capture retenue

---

## Implementation Notes

Le HUD lit l'état exposé (`phase`, `current_wave`, `elapsed`) et un accesseur en lecture seule du temps restant ; il ne décide rien.

---

## Files

- src/ui/combat_hud_model.gd, src/ui/hud.gd, src/ui/hud_extra.gd
- src/gameplay/waves/wave_manager.gd (ajout minimal : `wave_time_left()`)
- tests/unit/ui/combat_hud_model_test.gd

---

## Test Evidence

**Story Type**: UI
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-11) — tests/integration/ui/combat_hud_test.gd, tests/unit/ui/combat_hud_model_test.gd (suite complète : 439 tests, 0 échec) ; captures retenues production/qa/evidence/hud-top-and-corners-2026-11-11.png, production/qa/evidence/hud-boss-zone-2026-11-11.png

---

## Dependencies

- Depends on: 001
- Unlocks: —

---

## Completion Notes (2026-11-11, session autonome de Claude)

- Haut centre : « Vague N / total » puis une ligne « [type spécial] · reste m:ss · chrono ». Le temps restant vient de `WaveManager.wave_time_left()` (nouvel accesseur en lecture seule, -1 hors vague).
- Pendant un boss, la barre de boss monte en haut (y = 8) et masque la vague et le chrono ; tout revient à la mort du boss (CA-07).
- Haut gauche : kills, et la série de kills dessous (or récompense). Bas droite : « ♥ ×N » (réapparitions). Bas gauche : « Relances : N » lu dans `MatchServer.rerolls` et « Offre ×N [Tab] » (lit `LevelUpUI.pending_count()` s'il existe — fourni par l'écran d'amélioration, story 005 de cet epic).
- L'aide des touches en haut s'efface (0,6 s) au début de la première vague : le haut reste dégagé (CA-02). La graine n'est plus affichée en combat (elle passe dans le tableau de bord, story 005).
- Tests : `tests/integration/ui/combat_hud_test.gd` (icônes et touches, remappage → [F] avec un fichier de réglages de test, lame barrée, temps de vague, barre de boss à la place de la vague) ; textes dans `tests/unit/ui/combat_hud_model_test.gd`.
- Captures : `production/qa/evidence/hud-top-and-corners-2026-11-11.png` (vague 2, temps restant, relances 2, ♥ ×2), `production/qa/evidence/hud-boss-zone-2026-11-11.png` (Contremaître : barre en haut, vague masquée). Reproduire : `capture_hud.gd -- corners` / `-- boss`.
- Constaté pendant la capture du boss (hors périmètre UI) : `SCRIPT ERROR: Nonexistent function '_clamp_to_arena'` sur `wave_manager.gd` appelé par le boss — à signaler à l'équipe boss/vagues.
- Écart : le type de vague spéciale s'affiche à côté du temps (pas sur sa propre ligne) pour garder le haut compact.
