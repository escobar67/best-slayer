# Story 004: Offres en attente (multijoueur) : compteur, ouverture à la demande, sans pause

> **Epic**: Écran d'amélioration
> **Status**: In Progress
> **Layer**: Presentation
> **Type**: Integration
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/ecran-d-amelioration.md` — R1, R6 ; CA-02 ; Open Question 1 (touche)
**Requirement**: `TR-amelioration-002`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0011 (aucune pause en multijoueur)
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [ ] Hors solo, la montée de niveau n'ouvre rien : l'offre est mise en attente, compteur « Offre ×1 [C] » lisible par le HUD (`pending_count()`)
- [ ] L'action `open_offer` (ou C par défaut) ouvre l'offre sans pause ; Échap la remet en attente (pas de refus, R6)
- [ ] Le héros mort : l'offre en attente s'ouvre automatiquement
- [ ] Bouton « Offres en attente : N » sur l'écran quand d'autres offres suivent

---

## Implementation Notes

Le jeu n'a pas encore de multijoueur : le mode est décidé par `MatchServer.heroes().size() > 1` (ou `force_multiplayer` pour les tests).

---

## Files

- src/ui/levelup_ui.gd
- tests/integration/upgrade/levelup_pending_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [ ] Tests d'intégration gdUnit4

---

## Dependencies

- Depends on: story 002
- Unlocks: —
