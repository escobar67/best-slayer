# Story 004: SettingsService robuste et retour visuel de sauvegarde

> **Epic**: Profil & sauvegarde
> **Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-11) — tests/unit/profile/profile_v2_test.gd, tests/unit/settings/settings_load_test.gd
> **Layer**: Core
> **Type**: Logic (+ UI pour l'icône)
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/profil-et-sauvegarde.md` (Core Rule 14 ; Visual/Audio Requirements ; Game Feel) et CA-12, CA-14
**Requirement**: `TR-profil-005`

**ADR Governing Implementation**: ADR-0009, ADR-0010
**ADR Decision Summary**: `settings.cfg` (`ConfigFile`), une clé inconnue ou invalide reprend sa valeur par défaut sans
bloquer le reste ; signaux `profile_loaded`, `save_failed(reason)`.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW (ConfigFile stable)

---

## Acceptance Criteria

- [x] CA-12 — `settings.cfg` avec un volume invalide (texte, NaN, type erroné) → ce volume reprend **sa valeur par
      défaut** et les touches remappées restent actives. **Bug constaté** : aujourd'hui `float("abc")` donne 0 → le bus
      est coupé au lieu de revenir à la valeur par défaut.
- [x] API ADR `get(key)`, `set(key, value)`, `apply()` (clés `section/nom`), en plus des fonctions existantes.
- [ ] `settings.cfg` écrit à la fermeture du menu d'options (règle 4), pas à chaque mouvement de curseur.
- [ ] Icône de sauvegarde (coin de l'écran, 1 s) à chaque écriture réussie du profil ; message clair et non technique
      sur `save_failed` ou `load_notice`. Capture retenue `production/qa/evidence/save-icon-2026-11-11.png`.
- [ ] CA-14 — Une écriture de profil mesurée < 50 ms (test de performance) et jamais pendant une vague active.

---

## Implementation Notes

- La logique de validation passe dans `settings_model.gd` (fonction pure `sanitize_audio(saved: Dictionary)`), testable
  sans disque ; le service garde la lecture/écriture.
- L'icône est un petit `CanvasLayer` écoutant `ProfileService.profile_saved` — fichier nouveau `src/ui/save_indicator.gd`,
  hors des fichiers HUD des autres équipes.

---

## Files

- src/core/settings_model.gd, src/core/settings_service.gd
- src/ui/save_indicator.gd (nouveau)
- tests/unit/settings/settings_load_test.gd (nouveau)
- tests/integration/profile/profile_save_perf_test.gd (nouveau)

---

## Test Evidence

**Story Type**: Logic + UI
**Status**: [ ] Tests à écrire puis passer ; [ ] capture à retenir

---

## Dependencies

- Depends on: story-001
- Unlocks: menus-et-hub story-004
