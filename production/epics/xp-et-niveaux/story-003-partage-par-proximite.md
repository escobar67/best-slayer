# Story 003: Partage d'XP par proximité (XpDistributor, serveur)

> **Epic**: XP & niveaux
> **Status**: Ready
> **Layer**: Core
> **Type**: Logic
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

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

- [ ] Les coéquipiers à moins de 15 m reçoivent l'XP de la gemme ramassée (GDD F4)
- [ ] Décision prise côté serveur uniquement
- [ ] Test unitaire du calcul de partage

---

## Implementation Notes

Dépend du prototype réseau (ADR-0006).

---

## Files

- src/gameplay/progression/xp_distributor.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [ ] Not yet created

---

## Dependencies

- Depends on: Story 001
- Unlocks: —
