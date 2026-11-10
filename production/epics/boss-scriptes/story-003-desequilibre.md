# Story 003: Jauge de déséquilibre et renvoi de l'orbe géant

> **Epic**: Boss scriptés
> **Status**: Ready
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/boss-scriptes.md` — R6, F2, R10 (seuil coop), table de la Mère-Crachat ; CA-06, CA-07
**Requirement**: `TR-boss-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0003 / ADR-0004 / ADR-0006
**ADR Decision Summary**: composants réutilisables ; dégâts uniquement par `Combat.apply` ; ticks
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [ ] Gains : normal +1, finisher +8, lame +3 (+6 dans le dos, angle > 120°), projectile renvoyé +25, orbe géant renvoyé +35
- [ ] Seuil `100 × (1 + 0,5 (N − 1))` ; baisse de 5 par seconde hors Étourdi
- [ ] Jauge pleine → Étourdi 3 s, dégâts reçus × 1,25, puis jauge à 0 ; aucun recul ne l'interrompt (CA-06)
- [ ] Orbe géant : frappé 2 fois, il continue ; à la 3ᵉ il repart et inflige 150 au boss (CA-07)
- [ ] Signaux `stagger_changed(value, max)` et `staggered`

---

## Implementation Notes

Objet pur `BossStagger` (en ticks). La Mère-Crachat reconnaît ses propres orbes géants renvoyés (étiquette
`reflect_giant`) sans modifier `projectile.gd`.

---

## Files

- src/gameplay/bosses/boss_stagger.gd (nouveau), boss_base.gd, mere_crachat.gd
- assets/data/bosses.json (`stagger`)

---

## Test Evidence

**Story Type**: Logic
**Status**: [ ] tests/unit/bosses/boss_stagger_test.gd, tests/integration/bosses/giant_orb_test.gd

---

## Dependencies

- Depends on: Story 001
- Unlocks: Story 006
