# Story 002: Tableau des records — statistiques complètes et historique avec graine copiable

> **Epic**: Menus & interface du hub
> **Status**: [x] Tests passés + capture retenue (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — tests/unit/ui/launch_model_test.gd, tests/unit/profile/profile_abandon_test.gd ; production/qa/evidence/records-board-2026-11-12.png
> **Layer**: Presentation
> **Type**: UI
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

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
**Status**: [x] Tests passés + capture retenue (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — tests/unit/ui/launch_model_test.gd, tests/unit/profile/profile_abandon_test.gd ; production/qa/evidence/records-board-2026-11-12.png

---

## Dependencies

- Depends on: profil-et-sauvegarde story-002

---

## Completion Notes

- Vérification 2026-11-12 : stats globales, historique de 20 parties avec code BS-…, « Copier » / « Rejouer » en place
  (commit d166771).
- **Écart corrigé** : les statistiques **par héros** demandées par le critère 1 manquaient. `ProfileService` tient
  désormais `profile.hero_stats[héros] = {played, won, kills, best_time, best_level}` (clé optionnelle, absente des anciens
  profils = vide, pas de migration) ; `LaunchModel.hero_records_lines()` (pur, testé) produit une ligne par héros joué,
  triée par parties, avec le taux de victoire calculé à l'affichage (jamais stocké, F3).
- Les graines affichées sont désormais exactes même en 64 bits (correctif de la story profil-002).
- Tests : `launch_model_test.gd::test_hero_records_lines_sorted_with_win_rate`,
  `profile_abandon_test.gd::test_hero_stats_are_kept_per_hero`.
- Capture : `production/qa/evidence/records-board-2026-11-12.png` (`tools/qa/capture_menus.gd`, 1920×1080).
- Limite : la ligne d'historique affiche l'id capitalisé (« Breche ») et non le nom des données (« Brèche »).
