# Story 002: Drops tirés à la graine et transactions validées par le serveur

> **Epic**: Monnaies & matériaux
> **Status**: Complete
> **Layer**: Feature
> **Type**: Integration
> **Estimate**: 2h
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/monnaies-et-materiaux.md` — règles 2, 6, 7, 8 ; F1, F2 ; CA-01, CA-03, CA-05
**ADR Governing Implementation**: ADR-0006 (autorité serveur), ADR-0007 (hasard à graine)
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] CA-03 : même graine ⇒ mêmes drops (flux `drops:<slot>`, inscrit au registre des flux) ; tirer des drops ne change pas les offres d'objets du flux `loot`
- [x] CA-05 : un client (non-autorité) ne peut ni dépenser, ni créditer, ni tirer de drop ; le solde ne bouge pas
- [x] CA-01 : à la fin de la partie toutes les ressources expirent et les transactions sont refusées ; une nouvelle partie repart de la dotation de départ
- [x] CA-02 / règle 8 : `request_spend` refuse avec un motif lisible
- [x] CA-04 : `grant` au plafond convertit le surplus en XP pour le héros
- [x] Élites (selon l'affixe) et boss donnent Cendre, Sève et Poussière de Faille
- [x] Le portefeuille complet est sauvegardé avec la partie suspendue (dans l'état de forge)
- [x] API documentée en tête de `match_server.gd` : `wallet(slot)`, `request_spend(slot, costs)`, `grant(slot, gains)`, `roll_drops(source, wave, affix, slot)`, signaux `wallet_changed` et `resource_gained`

---

## Implementation Notes

Un seul bloc ajouté dans `match_server.gd` (section « Monnaies & matériaux ») ; `start()` n'appelle qu'une ligne (`_begin_economy()`). L'expiration écoute `phase_changed` (phase OVER) pour ne pas toucher `end_match`. Le portefeuille voyage dans `forge_state()["wallet"]`, donc `snapshot/restore` du serveur sont inchangés. Les modes sans forgeron ne distribuent rien (`economy_enabled()`), mais `grant` et `request_spend` y restent utilisables.

---

## Files

- src/gameplay/match/match_server.gd, src/core/rng.gd
- design/gdd/hasard-a-graine.md (registre des flux)
- tests/integration/economy/wallet_server_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — wallet_server_test.gd (10), forge_shop_test.gd, match_server_test.gd, tests/unit/rng

---

## Dependencies

- Depends on: 001
- Unlocks: 003, 004
