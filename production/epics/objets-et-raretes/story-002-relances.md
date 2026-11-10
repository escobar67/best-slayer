# Story 002: Relances de l'offre (3 par partie)

> **Epic**: Objets & raretés
> **Status**: Complete
> **Layer**: Core
> **Type**: Logic
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-10

## Context

**GDD**: `design/gdd/objets-et-raretes.md`
**Requirement**: `TR-objets-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0007 / ADR-0001
**ADR Decision Summary**: tirages via flux seedés SHA-256 ; données dans JSON
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM

---

## Acceptance Criteria

- [x] Relance tirée dans le flux loot_reroll:<slot>, offres passées inchangées
- [x] Relance refusée à 0 restante

---

## Implementation Notes

Compteur de relances côté serveur (ADR-0006).

---

## Files

- src/gameplay/items/reroll_state.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-10) — tests/unit/items/reroll_state_test.gd, tests/integration/match_server_test.gd

---

## Dependencies

- Depends on: Story 001
- Unlocks: —

---

## Completion Notes (2026-11-10, session autonome de Claude)

- `src/gameplay/items/reroll_state.gd` : compteur par joueur (slot), `consume` refuse à 0, `stream_key(slot)` → `loot_reroll:<slot>`, snapshot/restore.
- `MatchServer.rerolls` détient le compteur (remis à `rerolls_per_game` à chaque `start`). `LevelUpUI.rerolls_left` devient une propriété qui lit/écrit ce compteur (la suspension de partie continue de fonctionner sans changement de format).
- **Écart connu (mineur)** : si une relance tire un Unique, le contenu de cet Unique vient du flux `uniques:1`, partagé avec les offres normales ; les *offres* suivantes restent identiques (testé), mais le contenu d'un Unique ultérieur peut changer. Traité par la story 003 (générateur d'Uniques).
- Code review léger : OK. Pas de changement visible en jeu (la touche R / bouton « Relancer » se comporte comme avant).
