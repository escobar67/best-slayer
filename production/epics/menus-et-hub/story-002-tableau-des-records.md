# Story 002: Tableau des records — statistiques complètes et historique avec graine copiable

> **Epic**: Menus & interface du hub
> **Status**: [x] Tests passés + captures retenues (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-11) — tests/unit/ui/launch_model_test.gd, tests/integration/menus/menus_smoke_test.gd ; production/qa/evidence/*-2026-11-11.png
> **Layer**: Presentation
> **Type**: UI
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/menus-et-hub.md` (Core Rule 5) ; `profil-et-sauvegarde.md` (F3 : `win_rate` affiché, jamais stocké)
**Requirement**: —

**Engine**: Godot 4.7 | **Risk**: LOW — `DisplayServer.clipboard_set` (à vérifier dans `docs/engine-reference/godot/`)

---

## Acceptance Criteria

- [x] Le panneau montre les stats globales (parties, victoires et taux, défaites, abandons, kills, dégâts, temps de jeu,
      meilleur temps, meilleur niveau) et par héros.
- [x] Historique des 20 dernières parties : date, héros, résultat, durée, niveau, code de graine canonique (`SeedCode`).
- [x] Un bouton « Copier » par ligne copie le code de graine ; « Rejouer cette graine » le colle dans la Porte de l'Arène.
- [x] Les lignes sont produites par `LaunchModel.history_lines(history)` (logique pure, testée).
- [x] Capture retenue `production/qa/evidence/records-board-2026-11-11.png`.

---

## Files

- src/core/launch_model.gd, src/levels/hub/hub.gd
- tests/unit/ui/launch_model_test.gd (ajouts)

---

## Test Evidence

**Story Type**: UI
**Status**: [ ] Tests ; [ ] capture

---

## Dependencies

- Depends on: profil-et-sauvegarde story-002
