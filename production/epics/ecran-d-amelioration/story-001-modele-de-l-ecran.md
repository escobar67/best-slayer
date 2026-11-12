# Story 001: Modèle pur de l'écran (file, demandes, sélection, textes)

> **Epic**: Écran d'amélioration
> **Status**: Complete
> **Layer**: Presentation
> **Type**: Logic
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/ecran-d-amelioration.md` — R1, R2, R3, R5, R7, R9, R10 ; CA-03 à CA-06 (partie logique)
**Requirement**: `TR-amelioration-001`, `TR-amelioration-002`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0006 (demandes au serveur) / ADR-0011 (pause solo seulement)
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] File des offres : plusieurs montées de niveau s'enchaînent dans l'ordre, titre « NIVEAU 7 !  (1/2) » (R7, CA-06)
- [x] Récompense de boss prioritaire sur les montées de niveau (comportement existant conservé)
- [x] Politique d'ouverture : solo → ouverture immédiate + pause ; multijoueur → en attente, ouverture sur `open_offer` ou à la mort (R1)
- [x] Une seule demande (choix ou relance) en vol à la fois ; latence mesurée à la confirmation (R10, CA-04)
- [x] Sélection gauche/droite bornée aux cartes présentes (R9) ; moins de 3 cartes gérées (Edge Cases)
- [x] Textes : exemplaires « ×2 → ×3 » / « Nouveau », étiquettes (Feu, Compétence, Défense…), effets complets d'un Unique (R2, R3)
- [x] Durée moyenne de décision mesurée (cible 2 – 5 s)

---

## Implementation Notes

Modèle `RefCounted` sans dépendance à la scène : `levelup_ui.gd` (story 002/003) ne fait que le lire.

---

## Files

- src/ui/levelup_model.gd (nouveau)
- tests/unit/upgrade/levelup_model_test.gd (nouveau)

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — tests/unit/upgrade/levelup_model_test.gd (12 cas)

---

## Dependencies

- Depends on: —
- Unlocks: story 002, 003, 004

---

## Completion Notes (2026-11-12, session autonome de Claude)

- `src/ui/levelup_model.gd` : modèle pur (file d'offres avec boss prioritaire, titre « NIVEAU 7 !  (1/2) », politique d'ouverture solo/multi, une seule demande en vol avec mesure de latence, sélection bornée, textes « ×2 → ×3 », étiquettes, lignes d'effets d'un Unique, rang de rareté, durée moyenne des décisions).
- Étiquettes déduites des mots entiers des clés de stats / effet spécial (`TAG_RULES`, textes d'interface, aucune valeur d'équilibrage).
- Tests : `tests/unit/upgrade/levelup_model_test.gd` (12 cas).
- Décision : la sélection ne boucle pas (gauche sur la première carte reste sur la première), comme une rangée de boutons Godot.
