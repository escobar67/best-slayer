# Story 002: Machine à états de la partie (Match) et signaux

> **Epic**: Gestion de partie
> **Status**: Complete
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

- [x] Phases Préparation → Manche → Fin avec signaux phase_changed, hero_died, hero_respawned, match_won, match_lost, match_ended
- [x] Données figées (graine, data_version, content_hash) à l'entrée en Préparation
- [x] Événements envoyés par un client ignorés (serveur seul)

---

## Implementation Notes

Dépend de l'ADR-0011 (cycle de la partie).

---

## Files

- src/gameplay/match/match.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-08) — tests/integration/match_server_test.gd, tests/unit/match/

---

## Dependencies

- Depends on: Story 001
- Unlocks: —

---

## Completion Notes

**Terminé le** 2026-11-08 (session de travail autonome, suite 219/219 verte).

**Réalisé :**
- `MatchServer` possède la phase (PREP/WAVE/BREAK/BOSS/OVER), les kills, la série, les réapparitions, les points de réapparition sûrs, la fin de partie ; `snapshot`/`restore` et version de données figée.
