# Story 002: Application des modificateurs de stats (héros et ennemis)

> **Epic**: Mutateurs de partie
> **Status**: Complete
> **Layer**: Feature
> **Type**: Integration
> **Estimate**: 2h
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/mutateurs-de-partie.md` — R3 (Gravité Lunaire), R4, R5 ; États `Tirage` → `Actif`
**ADR Governing Implementation**: ADR-0008, ADR-0011
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Le `MatchServer` tire les mutateurs au début de la partie (flux `mutators`) et les garde pour toute la partie
- [x] Les modificateurs passent uniquement par `StatBlock.add_modifier`, source `mutator:<id>` ; poser deux fois ne cumule pas
- [x] La portée (`scope`) est respectée : un mutateur « players » ne touche pas les ennemis, et inversement
- [x] Les héros reçoivent leurs modificateurs au début ; les ennemis à l'apparition
- [x] Gravité Lunaire agit réellement : saut plus haut, chute plus lente, dash plus long
- [x] Les lancements depuis le menu principal et le hub activent le tirage ; une scène d'arène lancée seule (tests, F6) reste sans mutateur

---

## Implementation Notes

`MutatorSet` (pur) porte les identifiants actifs et pose les modificateurs. Le serveur expose `mutators`, `apply_mutators_to_enemy(enemy)` et `mutator_hook(nom, défaut)`. `MatchSettings.mutators` vaut `"off"` par défaut, `"auto"` depuis le menu et le hub, ou une liste forcée (`"sang_chaud,nuit_neon"`) pour les essais et les captures.

---

## Files

- src/gameplay/mutators/mutator_set.gd
- src/gameplay/match/match_server.gd
- src/core/match_settings.gd
- src/gameplay/player/player.gd
- src/gameplay/enemies/enemy_base.gd
- src/levels/hub/hub.gd
- src/ui/main_menu.gd
- tests/unit/mutators/mutator_set_test.gd
- tests/integration/mutators/mutator_stats_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — mutator_set_test.gd (13), mutator_stats_test.gd (8, dans l'arène réelle)

---

## Dependencies

- Depends on: 001
- Unlocks: 003, 004, 005

---

## Completion Notes (2026-11-12, session autonome)

- Le héros lit trois nouvelles stats : `gravity_mult` (gravité au sol et en l'air), `jump_velocity_mult` (impulsion du saut), `dash_speed_mult` (vitesse donc longueur du dash). L'élévation de Sévère (lévitation) garde sa propre gravité.
- Décision : Gravité Lunaire est de portée « players ». Les ennemis ne sautent pas via ces stats ; les étendre aux bonds des ennemis et des boss demanderait de toucher chaque type.
- Décision : `MatchSettings.mutators = "off"` par défaut pour que les 800 tests existants, qui ouvrent l'arène sans passer par le menu, restent déterministes.
- Les modificateurs d'ennemis sont posés après `_setup()` : si un mutateur change `max_health`, les PV sont remis à l'échelle (rapport avant/après), ce qui vaut aussi pour les boss.
