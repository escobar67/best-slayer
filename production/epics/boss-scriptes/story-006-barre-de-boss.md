# Story 006: Barre de boss (PV, marqueurs de phase, déséquilibre, Étourdi)

> **Epic**: Boss scriptés
> **Status**: Complete
> **Layer**: Presentation
> **Type**: UI
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/boss-scriptes.md` — UI Requirements, Visual/Audio (Étourdi) ; `design/gdd/hud-de-combat.md`
**Requirement**: `TR-boss-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0002 / ADR-0005
**ADR Decision Summary**: l'interface écoute les signaux du boss, jamais l'inverse ; retour visuel local
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Barre de vie en haut de l'écran avec nom et **marqueurs de phase** aux seuils
- [x] Jauge de déséquilibre sous la barre ; elle s'illumine pendant l'Étourdi (signal `staggered`)
- [x] Bannière d'entrée (nom + sous-titre), annonce de phase
- [x] Capture d'écran retenue dans `production/qa/evidence/`

---

## Implementation Notes

Logique de placement des marqueurs testable sans scène (fractions → positions).

---

## Files

- src/ui/hud_extra.gd, src/ui/boss_bar_model.gd (nouveau), src/gameplay/bosses/boss_base.gd
- tools/qa/capture_boss_bar.gd (nouveau)

---

## Test Evidence

**Story Type**: UI
**Status**: [x] Captures retenues (2026-11-10) — production/qa/evidence/boss-bar-phase1-2026-11-10.png, production/qa/evidence/boss-bar-stunned-2026-11-10.png ; tests passés : tests/unit/bosses/boss_bar_model_test.gd, tests/integration/bosses/boss_fight_test.gd (`test_boss_bar_shows_phase_markers_and_stun_state`)

---

## Dependencies

- Depends on: Story 002, 003
- Unlocks: —

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `src/ui/boss_bar_model.gd` (pur) : ancres des marqueurs de phase, fin de l'affichage « Étourdi ». `hud_extra.gd` : traits aux seuils sur la barre de PV (1 pour les boss de mi-parcours, 2 pour le Grand Recycleur), jauge qui passe en couleur éclatante avec le libellé « ÉTOURDI ! » au signal `staggered`, retour à la normale quand la jauge revient à 0. Bannière d'entrée et annonce de phase : déjà en place, conservées.
- La barre de vie 3D au-dessus du boss réapparaissait à chaque coup (`HealthBar3D.set_ratio`), en doublon de la barre du HUD : elle reste masquée pour les boss (`boss_base.gd`).
- Captures retenues (caméra de jeu, Godot 4.7.2 sous Xvfb, rendu OpenGL llvmpipe, 1280×720) : `production/qa/evidence/boss-bar-phase1-2026-11-10.png` (70 % de PV, marqueur à 50 %, jauge à moitié, télégraphe rouge de la charge au sol) et `boss-bar-stunned-2026-11-10.png` (jauge pleine éclatante + « ÉTOURDI ! »). Script reproductible : `tools/qa/capture_boss_bar.gd` (graine aléatoire : la scène varie d'une capture à l'autre).
- **Écarts restants** : pas de système de localisation dans le projet (les textes du HUD, dont « ÉTOURDI ! », sont en dur comme le reste du HUD) ; pas de test aux résolutions min/max ; constat visuel : le Contremaître ne fait qu'environ 1,5× la taille du héros, loin des ×3 – ×5 du GDD (Visual Requirements) — à traiter avec les modèles des boss.
- Validation du créateur à faire en jeu sur la lisibilité de la barre (la barre peut recouvrir le haut du boss quand il est loin de la caméra).
