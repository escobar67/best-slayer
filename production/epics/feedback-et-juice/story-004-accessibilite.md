# Story 004: Accessibilité du feedback (photosensibilité, taille des chiffres, arrêt sur image)

> **Epic**: Feedback & juice
> **Status**: Complete
> **Layer**: Presentation
> **Type**: Logic
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/feedback-et-juice.md` (Core Rule 8 ; UI Requirements ; Edge Case « secousse à 0 % »)
**Requirement**: `TR-feedback-004` (couverture partielle de l'ADR-0002, précisée ici)
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0005, ADR-0002
**ADR Decision Summary**: réglages d'accessibilité lus dans l'autoload `Settings` (propriétaire de `settings.cfg`) ;
Feedback les applique localement.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

**Control Manifest Rules (Presentation)** : un seul propriétaire par état — `Settings` possède les réglages, Feedback
ne fait que les lire.

---

## Acceptance Criteria

- [x] CA-07 : en mode photosensibilité, 10 flashs demandés en 1 s → au plus 3 affichés (atténués à 45 %) et aucun en
      plein écran.
- [x] Le flash blanc des ennemis touchés passe par `Feedback.flash_strength()` (durée `flash.enemy_s` = 0,15 s).
- [x] Taille des chiffres : `Feedback.number_scale()` (0,5 – 2,0) multiplie la police des chiffres de dégâts.
- [x] Arrêt sur image on/off et secousse 0 – 100 % : déjà possédés par `Settings` (`hitstop`, `screen_shake`) ;
      Feedback relit `hitstop` à chaque `gameplay_changed`.
- [ ] Cases « Mode photosensibilité » et curseur « Taille des chiffres » dans l'écran d'options — **reporté à l'équipe
      Profil + Menus** (fichiers `settings_model.gd` / options hors de ce périmètre). Le service lit déjà les clés
      `Settings.gameplay["photosensitive"]` (bool) et `Settings.gameplay["number_size"]` (float) si elles existent.

---

## Implementation Notes

- `src/core/feedback/flash_gate.gd` : `request(now_s, fullscreen) -> intensité`.
- `feedback_service.gd` : `apply_settings()` (abonné à `Settings.gameplay_changed`), `set_accessibility(photo, size)`,
  `flash_strength(fullscreen)`, `enemy_flash_time()`, `number_scale()`.
- `enemy_base.gd::_flash()` : intensité et durée fournies par Feedback.

---

## Files

- src/core/feedback/flash_gate.gd (nouveau)
- src/core/feedback_service.gd, src/gameplay/enemies/enemy_base.gd
- tests/unit/feedback/feedback_accessibility_test.gd (nouveau)

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-11) — `tests/unit/feedback/feedback_accessibility_test.gd`
(6 tests). Suite complète : 457 tests, 0 échec, 1 orphan (préexistant).

---

## Dependencies

- Depends on: story-001, story-002
- Unlocks: story-005 (vignette plein écran soumise au mode photosensibilité)

---

## Completion Notes (2026-11-11, session autonome de Claude)

- **Décisions** : (1) en photosensibilité, les flashs autorisés sont atténués (mélange 45 %, `flash.photosensitive_enemy_mix`)
  plutôt que pleins ; (2) les flashs du héros (`player.gd::_flash`, autre équipe) ne passent pas encore par la porte —
  à brancher par l'équipe joueur avec `Feedback.flash_strength()`.
- Pour activer réellement les options, l'équipe Menus ajoute `"photosensitive": false, "number_size": 1.0` à
  `SettingsModel.GAMEPLAY_DEFAULTS` (le service de réglages ne relit que les clés par défaut) puis les contrôles
  d'options ; aucun changement côté Feedback. En attendant : `Feedback.set_accessibility(true, 1.5)`.
