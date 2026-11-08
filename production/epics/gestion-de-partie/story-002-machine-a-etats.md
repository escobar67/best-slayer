# Story 002: Machine à états de la partie (Match) et signaux

> **Epic**: Gestion de partie
> **Status**: Ready
> **Layer**: Core
> **Type**: Logic
> **Estimate**: 6h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/gestion-de-partie.md`
**Requirement**: `TR-gestion-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0011
**ADR Decision Summary**: cycle de vie de la partie piloté par le serveur
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM

---

## Acceptance Criteria

- [ ] Phases Préparation → Manche → Fin avec signaux phase_changed, hero_died, hero_respawned, match_won, match_lost, match_ended
- [ ] Données figées (graine, data_version, content_hash) à l'entrée en Préparation
- [ ] Événements envoyés par un client ignorés (serveur seul)

---

## Implementation Notes

Dépend de l'ADR-0011 (cycle de la partie).

---

## Files

- src/gameplay/match/match.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [ ] Not yet created

---

## Dependencies

- Depends on: Story 001
- Unlocks: —
