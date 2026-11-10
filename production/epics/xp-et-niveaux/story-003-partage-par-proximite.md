# Story 003: Partage d'XP par proximité (XpDistributor, serveur)

> **Epic**: XP & niveaux
> **Status**: Complete
> **Layer**: Core
> **Type**: Logic
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — tests/unit/progression/xp_distributor_test.gd

---

## Dependencies

- Depends on: Story 001
- Unlocks: —

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `src/gameplay/progression/xp_distributor.gd` : `shares(picker, positions, alive, value, distance, fraction, is_server)` pur ; distance à plat (X/Z), strictement « à moins de » 15 m ; morts exclus ; client → rien.
- Données : `xp_share_distance` (15.0) et `xp_share_fraction` (1.0) ajoutés à `assets/data/progression.json` (réglages du GDD, optionnels avec valeurs par défaut — pas de changement du manifeste requis).
- `xp_gem.gd` distribue via `XpDistributor` à tous les héros du groupe `player`. **En solo, comportement identique** (le ramasseur reçoit la valeur).
- **Écarts restants (hors story)** : XP stockée en entier (le GDD prévoit du décimal côté serveur ; sans effet tant que `share_fraction` = 1,0) ; la cible de l'aimant reste « le premier héros trouvé » (GDD F5, à corriger avec le réseau) ; l'égalité « deux héros au même tick » n'est pas encore départagée (aimant mono-cible).
- Observable seulement en multijoueur (Alpha).
