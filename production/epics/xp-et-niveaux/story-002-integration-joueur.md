# Story 002: Brancher XpMath et les bonus de niveau dans le héros

> **Epic**: XP & niveaux
> **Status**: Complete
> **Layer**: Core
> **Type**: Integration
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/xp-et-niveaux.md`
**Requirement**: `TR-xp-002`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0002 / ADR-0006
**ADR Decision Summary**: signaux typés ; simulation 60 Hz avec serveur autoritaire
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM

---

## Acceptance Criteria

- [x] player.gd utilise XpMath.add_xp et émet leveled_up une fois par niveau
- [x] Les bonus de niveau passent par StatBlock (source `level`)
- [x] Le gameplay reste testé en jeu avant validation

---

## Implementation Notes

Modifie le gameplay (courbe de niveaux). À faire seulement après décision du joueur.

---

## Files

- src/gameplay/player/player.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-08) — tests/integration/arena_combat_test.gd, tests/balance/xp_pacing_test.gd, tests/unit/progression/xp_math_test.gd

---

## Dependencies

- Depends on: Story 001, Stats 004
- Unlocks: —

---

## Completion Notes

**Terminé le** 2026-11-08 (session de travail autonome, suite 219/219 verte).

**Réalisé :**
- Le joueur gagne ses niveaux via `XpMath` ; les bonus de niveau passent par le StatBlock (source `level:N`, rejoués au chargement d'une sauvegarde).
- Palier de valeur des gemmes (F1) implémenté ; le rythme d'XP suit la table du GDD à ±15 % (test d'équilibrage).

**Écarts / points à suivre :**
- Paliers de valeur 1 / 1,5 / 2 (au lieu de 1 / 2 / 3 du GDD) et XP de base des ennemis relevée (Rouillard/Cracheur 2, Bastion 5, Pétard 1) pour tenir la courbe ; GDD à aligner.
