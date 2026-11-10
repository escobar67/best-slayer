# Story 005: Combat de boss dans l'arène (vagues, récompense, victoire, autorité)

> **Epic**: Boss scriptés
> **Status**: Ready
> **Layer**: Feature
> **Type**: Integration
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/boss-scriptes.md` — R2, R9, R11, Interactions (Vagues R11, Gestion de partie), table du Contremaître ; CA-02, CA-08, CA-09, CA-10
**Requirement**: `TR-boss-001`, `TR-boss-002`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0004 / ADR-0006 / ADR-0011
**ADR Decision Summary**: dégâts par `Combat.apply` (serveur seul) ; MatchServer seul décide de la victoire
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM

---

## Acceptance Criteria

- [ ] Pendant les 2 s d'entrée, aucun dégât n'est pris et le boss n'attaque pas (CA-02)
- [ ] Pendant le combat, aucune vague ne démarre ; le boss de 20:00 attend la mort du premier
- [ ] Onde du marteau : héros au sol dans l'anneau → 25 dégâts ; héros en l'air → 0 (CA-08)
- [ ] Mort d'un boss de 10:00 : offre dont toutes les cartes sont au moins épiques, vagues qui reprennent après la pause de 6 s (CA-09)
- [ ] Mort du Grand Recycleur : victoire émise une seule fois (CA-10)
- [ ] Hors serveur, le boss ne décide rien et ne tire aucun hasard (autorité ADR-0006)

---

## Implementation Notes

Tests d'intégration dans l'arène réelle (`arena.tscn`), boss lancé par le directeur de vagues.

---

## Files

- src/gameplay/bosses/boss_base.gd
- tests/integration/bosses/boss_fight_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [ ] tests/integration/bosses/boss_fight_test.gd

---

## Dependencies

- Depends on: Story 001, 002, 003, 004
- Unlocks: Story 006
