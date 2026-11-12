# Story 004: Offres en attente (multijoueur) : compteur, ouverture à la demande, sans pause

> **Epic**: Écran d'amélioration
> **Status**: Complete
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

- [x] Hors solo, la montée de niveau n'ouvre rien : l'offre est mise en attente, compteur « Offre ×1 [C] » lisible par le HUD (`pending_count()`)
- [x] L'action `open_offer` (ou C par défaut) ouvre l'offre sans pause ; Échap la remet en attente (pas de refus, R6)
- [x] Le héros mort : l'offre en attente s'ouvre automatiquement
- [x] Bouton « Offres en attente : N » sur l'écran quand d'autres offres suivent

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — levelup_pending_test.gd (4) ; dossiers upgrade : 33 cas verts

---

## Dependencies

- Depends on: story 002
- Unlocks: —

---

## Completion Notes (2026-11-12, session autonome de Claude)

- `levelup_ui.gd` : hors solo (`MatchServer.is_solo()` faux, ou `force_multiplayer` pour les tests), la montée de niveau met l'offre en attente sans pause ; `pending_count()` alimente le compteur déjà présent dans le HUD (« Offre ×N [Tab] ») ; l'action d'ouverture s'ouvre sans pause ; Échap (`ui_cancel`) la remet en attente avec les MÊMES cartes (pas de nouveau tirage, `levelup_model.shelve_current()` garde id et objets) ; à la mort du héros (`MatchServer.hero_died`) l'offre s'ouvre d'elle-même. Ligne sous le titre : « Offres en attente : N » (+ « Échap : plus tard » en multijoueur).
- Décision (GDD Open Question 1) : pas de nouvelle action dans le remappage. L'ouverture utilise `open_offer` si l'action existe dans l'InputMap, sinon l'action du tableau de bord `sheet` (Tab / Retour) : « Tab ouvre l'offre s'il y en a une en attente, sinon le tableau de bord ». Ajouter `open_offer` à `settings_model.gd` suffira pour la rendre distincte.
- Le jeu n'a pas encore de multijoueur : ce comportement n'est visible en jeu qu'avec `force_multiplayer = true` sur le nœud `LevelUpUI` de `arena.tscn`.
- Tests : `tests/integration/upgrade/levelup_pending_test.gd` (4) + `levelup_model_test.gd` (offre rangée rouverte avec les mêmes cartes, refus pendant une demande en vol).
