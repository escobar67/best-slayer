# Story 001: Données currencies.json et portefeuille pur (Wallet)

> **Epic**: Monnaies & matériaux
> **Status**: Complete
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 2h
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/monnaies-et-materiaux.md`
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] `assets/data/currencies.json` déclare les 6 ressources (libellé, couleur, plafond Or 9 999 / matériaux 99, usage), la dotation de départ, F1, F2, les tables par source (normal, Élite par affixe, boss, vague courte, coffre) et la conversion du surplus en XP ; déclaré et validé au manifeste
- [x] CA-02 : une dépense supérieure au solde est refusée avec un motif lisible (« Il manque 24 or et 1 ferrite »), sans rien débiter
- [x] CA-04 : au plafond, `earn` rend le surplus, converti en XP par `overflow_xp`
- [x] CA-03 (logique) : `DropTables.roll` avec la même graine donne les mêmes drops ; les gains garantis ne consomment aucun tirage
- [x] `RunForge` utilise le `Wallet` (accesseurs `gold` / `ferrite` / `bones` conservés) ; ses constantes de récompense ont migré dans les données ; la forge fonctionne comme avant

---

## Implementation Notes

`Wallet` et `DropTables` sont des `RefCounted` purs dans `src/gameplay/economy/`. Le compteur « 1 ferrite tous les 24 kills » devient une probabilité (F2) : le test de forge correspondant a été réécrit, et la ligne d'aide de la boutique ne montre plus la progression.

---

## Files

- assets/data/currencies.json, assets/data/data_manifest.json
- src/gameplay/economy/wallet.gd, src/gameplay/economy/drop_tables.gd
- src/gameplay/match/run_forge.gd, src/ui/forge_shop.gd
- tests/unit/economy/wallet_test.gd, tests/unit/economy/drop_tables_test.gd, tests/integration/forge_shop_test.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — wallet_test.gd (11), drop_tables_test.gd (8), forge_shop_test.gd

---

## Dependencies

- Depends on: —
- Unlocks: 002
