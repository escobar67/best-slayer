# Story 003: Cartes : Uniques, étiquettes, comparaison, navigation manette

> **Epic**: Écran d'amélioration
> **Status**: In Progress
> **Layer**: Presentation
> **Type**: UI
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/ecran-d-amelioration.md` — R2, R3, R8, R9 ; CA-05, CA-07, CA-08 ; Visual/Audio Requirements
**Requirement**: `TR-amelioration-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0014 (interface en code, thème « Cour des Astres Morts »)
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [ ] Carte : rareté (couleur + libellé + forme de cadre distincte par rareté), nom, étiquettes, effets, avant → après, « ×2 → ×3 » (R2, CA-05)
- [ ] Unique : cadre propre animé (liseré qui tourne sur l'arc-en-ciel), nom généré, liste complète de ses effets (R3, CA-08)
- [ ] Rareté reconnaissable sans la couleur (libellé + motif de cadre) (R9, CA-08)
- [ ] Navigation clavier (←/→, Entrée) et manette (gauche/droite + A ; Y = relance) : la carte sélectionnée est choisie (CA-07)
- [ ] Survol / sélection : panneau de comparaison des stats qui changent (R8)
- [ ] Sons d'interface : ouverture, éclat de rareté selon la meilleure carte, survol, choix (par l'autoload Audio)
- [ ] Capture `tools/qa/capture_levelup.gd` depuis la caméra de jeu

---

## Implementation Notes

Les textes et décisions viennent du modèle (story 001) ; la vue ne lit que lui et le héros.

---

## Files

- src/ui/levelup_ui.gd
- src/ui/levelup_card.gd (nouveau)
- tools/qa/capture_levelup.gd (nouveau)
- assets/data/audio.json (sons d'interface)
- tests/integration/upgrade/levelup_navigation_test.gd
- production/qa/evidence/levelup-*-2026-11-12.png

---

## Test Evidence

**Story Type**: UI
**Status**: [ ] Tests d'intégration + captures

---

## Dependencies

- Depends on: story 001, 002
- Unlocks: —
