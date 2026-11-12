# Story 004: SettingsService robuste et retour visuel de sauvegarde

> **Epic**: Profil & sauvegarde
> **Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) + capture production/qa/evidence/save-icon-2026-11-12.png
> **Layer**: Core
> **Type**: Logic (+ UI pour l'icône)
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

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
- [x] `settings.cfg` écrit à la fermeture du menu d'options (règle 4), pas à chaque mouvement de curseur.
- [x] Icône de sauvegarde (coin de l'écran, 1 s) à chaque écriture réussie du profil ; message clair et non technique
      sur `save_failed` ou `load_notice`. Capture retenue `production/qa/evidence/save-icon-2026-11-12.png`.
- [x] CA-14 — Une écriture de profil mesurée < 50 ms (test de performance) et jamais pendant une vague active.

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) + capture production/qa/evidence/save-icon-2026-11-12.png

---

## Dependencies

- Depends on: story-001
- Unlocks: menus-et-hub story-004

---

## Completion Notes

- CA-12 vérifié (déjà livré, `settings_load_test.gd`).
- **API ADR** : la case était cochée mais l'API n'existait pas. Ajout de `Settings.get_setting(key, fallback)`,
  `Settings.set_setting(key, value)` et `Settings.apply()` (clés `section/nom`). Décision : les noms `get`/`set` de l'ADR
  sont impossibles sur un `Node` (ils masqueraient `Object.get/set`) → suffixe `_setting`.
- **Écriture à la fermeture** : `Settings.begin_edit()` / `end_edit()` + `persist()` ; `options_menu.gd` ouvre la session
  quand il devient visible et l'écrit une seule fois en se cachant (ou en quittant l'arbre). Hors menu, une modification
  s'écrit tout de suite comme avant.
- **Indicateur de sauvegarde** : nouvel autoload `SaveIndicator` (`src/ui/save_indicator.gd`, modèle pur
  `save_indicator_model.gd`) — anneau d'accent + « Sauvegarde » en bas à droite 1 s après chaque `ProfileService.saved`,
  bandeau de message en haut sur `save_failed` / `load_notice` (5 s, messages en file). `ProfileService` garde les avis
  émis avant la création de l'interface (`take_pending_notices()`). Durées dans `assets/data/hud.json`
  (`save_icon_seconds`, `save_notice_seconds`, `save_fade_seconds`).
- **CA-14** : `tests/integration/profile/profile_save_perf_test.gd` — écriture du profil réel < 50 ms, aucune écriture
  pendant 30 ticks de vague avec coups portés.
- Tests ajoutés : `tests/unit/settings/settings_write_on_close_test.gd` (5), `tests/unit/ui/save_indicator_model_test.gd` (4),
  `tests/integration/profile/profile_save_perf_test.gd` (3).
- Capture : `production/qa/evidence/save-icon-2026-11-12.png` (hub, 1920×1080, icône + avis « copie de secours restaurée »)
  — script `tools/qa/capture_save_indicator.gd`.
