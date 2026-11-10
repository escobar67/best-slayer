# Story 006: Séparation des groupes, déterminisme et budget de performance

> **Epic**: IA ennemie
> **Status**: Ready
> **Layer**: Feature
> **Type**: Integration
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/ia-ennemie.md` (Core Rules 6, 9, 11 ; Tuning Knobs ; CA-12, CA-13, CA-14)
**Requirement**: `TR-ia-004`, `TR-ia-006`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0007 / ADR-0012
**ADR Decision Summary**: tout le hasard de l'IA dans `enemy_ai` ; plafond de 60 ennemis vivants dans le budget d'image.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM (ADR-0012)

---

## Acceptance Criteria

- [ ] **CA-13** — 20 Rouillards autour d'un héros : après 1 s de poursuite, aucune paire de centres à moins de
      `separation_distance` (1,2 m, tolérance 0,1 m).
- [ ] **CA-12** — même graine, mêmes entrées → mêmes décisions de l'IA (phases et ticks, durées de préparation, sens
      d'orbite, affixes) ; aucun `randf()` / `randi()` / `RandomNumberGenerator.new` dans `src/gameplay/enemies/`.
- [ ] **CA-14** — 60 ennemis vivants, 600 ticks : coût moyen de l'IA mesuré et consigné (cible < 2 ms par tick sur la
      machine cible).

---

## Implementation Notes

- Nouveau `src/gameplay/enemies/separation.gd` (pilotage pur : poussée proportionnelle au chevauchement, et composante
  de poursuite vers un voisin trop proche annulée → les ennemis « font la queue »).
- Positions des ennemis lues une fois par tick (cache statique) pour rester en O(n²) léger à 60 ennemis.
- Mesure : compteur statique opt-in `EnemyBase.profile_ai` (désactivé en jeu).

---

## Files

- src/gameplay/enemies/separation.gd (nouveau), enemy_base.gd
- assets/data/enemies.json
- tests/unit/enemies/separation_test.gd, tests/integration/enemies/separation_test.gd,
  tests/integration/enemies/ai_determinism_test.gd, tests/integration/enemies/ai_perf_test.gd (nouveaux)

---

## Test Evidence

**Story Type**: Integration
**Status**: [ ] tests ci-dessus

---

## Dependencies

- Depends on: production/epics/ia-ennemie/story-001 à story-005
- Unlocks: —
