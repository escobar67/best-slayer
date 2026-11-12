# Story 001: Données `meta.json`, points de maîtrise et rang

> **Epic**: Méta-progression
> **Status**: Complete
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 2h
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/meta-progression.md` — Core Rules 3 ; F1, F2 ; Edge Cases (abandon) ; CA-02
**ADR Governing Implementation**: ADR-0001 (données JSON), ADR-0008 (aucune puissance)
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] `assets/data/meta.json` déclaré dans `data_manifest.json` (clés obligatoires typées) ; `GameData` reste `READY`
- [x] F1 : `PM = min(pm_max, objectifs atteints + bonus de victoire)`, `pm_max` = 120 (CA-02)
- [x] Partie abandonnée : 0 PM ; une défaite garde ses objectifs mais pas le bonus de victoire
- [x] F2 : palier du rang r = `100 × r^1,5`, rang maximal 50 ; rang monotone croissant
- [x] Toutes les valeurs viennent de `meta.json` (aucune en dur)

---

## Files

- assets/data/meta.json
- assets/data/data_manifest.json
- src/core/meta_model.gd
- tests/unit/meta/meta_pm_rank_test.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — meta_pm_rank_test.gd (10) ; avec tests/unit/data : 30 cas verts

---

## Completion Notes (2026-11-12, session autonome)

- Le rang commence à 0 (0 PM) ; le rang 1 demande 100 PM, le rang 2 283 PM, le rang 50 35 355 PM.
- `data_version` du manifeste non modifiée (d'autres agents ajoutent des domaines la même nuit) ; l'empreinte `content_hash` change, comme pour tout ajout de données.
