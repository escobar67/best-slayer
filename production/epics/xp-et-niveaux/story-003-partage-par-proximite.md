# Story 003: Partage d'XP par proximité (XpDistributor, serveur)

> **Epic**: XP & niveaux
> **Status**: Complete
> **Layer**: Core
> **Type**: Logic
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-09

## Context

**GDD**: `design/gdd/xp-et-niveaux.md`
**Requirement**: `TR-xp-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0002 / ADR-0006
**ADR Decision Summary**: signaux typés ; simulation 60 Hz avec serveur autoritaire
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM

---

## Acceptance Criteria

- [x] Les coéquipiers à moins de 15 m reçoivent l'XP de la gemme ramassée (GDD F4)
- [x] Décision prise côté serveur uniquement
- [x] Test unitaire du calcul de partage

---

## Implementation Notes

Dépend du prototype réseau (ADR-0006).

---

## Files

- src/gameplay/progression/xp_distributor.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-09) — tests/unit/progression/xp_math_test.gd

---

## Dependencies

- Depends on: Story 001
- Unlocks: —

---

## Completion Notes

**Réalisé :**
- `XpMath.share_recipients` (F4, 15 m à plat, morts exclus) ; la gemme distribue côté serveur uniquement ; `xp_share_distance` dans `progression.json`.

**Écarts / points à suivre :**
- La correction d'inflation en équipe (`valeur / M(N)`) et l'aimant vers le héros vivant le plus proche restent à faire avec le réseau.
