# Story 003: Jauge de déséquilibre et renvoi de l'orbe géant

> **Epic**: Boss scriptés
> **Status**: Complete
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

- [x] Gains : normal +1, finisher +8, lame +3 (+6 dans le dos, angle > 120°), projectile renvoyé +25, orbe géant renvoyé +35
- [x] Seuil `100 × (1 + 0,5 (N − 1))` ; baisse de 5 par seconde hors Étourdi et hors attaque (après 1 s sans coup reçu)
- [x] Jauge pleine → Étourdi 3 s, dégâts reçus × 1,25, puis jauge à 0 ; aucun recul ne l'interrompt (CA-06)
- [x] Orbe géant : frappé 2 fois, il continue ; à la 3ᵉ il repart et inflige 150 au boss (CA-07)
- [x] Signaux `stagger_changed(value, max)` et `staggered`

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — tests/unit/bosses/boss_stagger_test.gd ; tests/integration/bosses/boss_fight_test.gd (`test_full_gauge_stuns_boss_and_increases_damage_taken`, `test_giant_orb_needs_three_hits_then_deals_150_to_mere_crachat`, `test_threshold_during_stun_changes_phase_after_stun`)

---

## Dependencies

- Depends on: Story 001
- Unlocks: Story 006

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `BossStagger` (pur, en ticks) : gains F2 par étiquette, lame dans le dos (> 120°, `is_back_hit`), seuil coop, Étourdi 3 s ×1,25, jauge à 0 en sortie. `BossBase` délègue (`stagger_gauge`, `stagger` en lecture), nouveau signal `staggered`, `stagger_changed(value, max)` émis seulement quand la valeur change.
- Ordre de résolution d'un coup : déséquilibre d'abord, puis seuil de phase — un coup qui remplit la jauge et atteint un seuil étourdit, et la phase change après l'Étourdi (cohérent avec la story 002).
- **Écart GDD tranché** : R6 dit « baisse de 5 par seconde **hors attaque** », F2 dit « hors Étourdi ». Avec une baisse continue, CA-06 (102 points en 5 s → étourdi) est impossible (102 − 25 < 100). Décision : la jauge ne baisse qu'**hors Étourdi et après 1 s sans coup reçu** (`decay_delay`, données). CA-06 passe alors tel qu'écrit. À reporter dans le GDD (F2).
- Orbe géant renvoyé : +35 (table de la Mère-Crachat et exemple de F2) contre +25 pour un projectile ordinaire. La Mère-Crachat reconnaît ses propres orbes renvoyés (`_stagger_tag`, distance au point d'impact ≤ `giant_match_dist`) — `projectile.gd` (dossier ennemis) n'est pas modifié.
- Données : `stagger` (+ `decay_delay` 1,0, `gain_blade_back` 6, `gain_reflect_giant` 35, `back_angle_deg` 120), bloc `coop`, `mere_crachat.giant_match_dist`.
- Les 150 dégâts du renvoi sont multipliés par la stat « dégâts » du héros (comportement existant du projectile) ; le test le vérifie.
