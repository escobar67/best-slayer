# Story 004: Barres de vie ennemies : après un coup ou Élite

> **Epic**: HUD de combat
> **Status**: Complete
> **Layer**: Presentation
> **Type**: Logic
> **Estimate**: 1h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/hud-de-combat.md` — Core Rules R3 ; Tuning Knobs (affichage des barres) ; CA-09
**Requirement**: `TR-hud-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0002 / ADR-0014
**ADR Decision Summary**: le HUD écoute les signaux (héros local, Vagues, Boss, MatchServer) et n'écrit jamais l'état ; interface construite en code, échelle par réglage joueur
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Ennemi jamais touché : pas de barre ; après un coup, la barre apparaît et reste jusqu'à sa mort (CA-09)
- [x] Un Élite a toujours sa barre (et son affixe, déjà en place)
- [x] Réglage `enemy_bars` (`after_hit` / `always`) dans `assets/data/hud.json`

---

## Implementation Notes

Règle de visibilité pure : `enemy_bar_visible(ratio, touched, elite, mode)`.

---

## Files

- src/ui/health_bar_3d.gd, src/ui/combat_hud_model.gd, src/gameplay/enemies/enemy_base.gd (ajout minimal)
- tests/unit/ui/combat_hud_model_test.gd, tests/integration/ui/enemy_bar_visibility_test.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-11) — tests/integration/ui/enemy_bar_visibility_test.gd (suite complète : 449 tests, 0 échec)

---

## Dependencies

- Depends on: —
- Unlocks: —

---

## Completion Notes (2026-11-11, session autonome de Claude)

- `health_bar_3d.gd` : visibilité décidée par la règle pure `enemy_bar_visible(ratio, touched, elite, mode)`. Un ennemi jamais touché n'a pas de barre ; après un coup elle apparaît et **reste** jusqu'à sa mort (avant : elle disparaissait si la vie remontait à 100 %). Un Élite a toujours sa barre.
- `enemy_base.gd` : un seul ajout dans `_make_elite()` (`health_bar.set_elite(true)`).
- Réglage `enemy_bars` (`after_hit` / `always`) dans `assets/data/hud.json`. Les boss gardent leur barre 3D masquée (`boss_base.gd` inchangé).
- Tests : `tests/integration/ui/enemy_bar_visibility_test.gd` (Rouillard jamais touché → pas de barre, puis barre après un coup ; Élite Incendiaire → barre d'emblée ; règle pure, tous les cas). Le test Élite échoue sur l'ancien code (barre cachée à 100 %).
- Story Logic : pas de capture requise. À regarder en jeu : vague avec un Élite, sa barre est visible avant le premier coup.
