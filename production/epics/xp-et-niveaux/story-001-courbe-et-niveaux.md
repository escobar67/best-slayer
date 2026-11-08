# Story 001: Courbe d'XP et gain de niveaux (calcul pur)

> **Epic**: XP & niveaux
> **Status**: Complete
> **Layer**: Core
> **Type**: Logic
> **Estimate**: 3h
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

- [x] cost/cumulative suivent la table GDD F2 (40/235/655/1300/2170/3265)
- [x] Le surplus d'XP est conservé et chaque niveau franchi est compté
- [x] Aucun niveau au-delà de max_level
- [x] Bonus par niveau (+3 PV, +0.015 dégâts) lus depuis progression.json

---

## Implementation Notes

Module pur `xp_math.gd`, paramètres dans progression.json. Non branché sur player.gd (courbe GDD ≠ courbe linéaire actuelle : décision joueur requise).

---

## Files

- src/gameplay/progression/xp_math.gd
- tests/unit/progression/xp_math_test.gd
- assets/data/progression.json

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-08)

---

## Dependencies

- Depends on: Données d'équilibrage 001
- Unlocks: Story 002, 003
