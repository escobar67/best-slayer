# Story 002: Statistiques, historique et abandon = défaite

> **Epic**: Profil & sauvegarde
> **Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-11) — tests/unit/profile/profile_v2_test.gd, tests/unit/settings/settings_load_test.gd
> **Layer**: Core
> **Type**: Logic
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/profil-et-sauvegarde.md` (Core Rules 4, 8, 9 ; F3 ; Edge Case plantage pendant une offre d'objet)
**Requirement**: `TR-profil-003`

**ADR Governing Implementation**: ADR-0009 (+ ADR-0011 cycle de vie de la partie)
**ADR Decision Summary**: `match_in_progress` écrit en Préparation, effacé en fin de partie ou à la suspension ; au
lancement, un marqueur sans `suspend.json` valide = défaite (abandon). Une seule écriture par `match_ended`.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

**Control Manifest Rules (Core)** : jamais d'écriture pendant une vague active ; le multijoueur n'enregistre rien au MVP.

---

## Acceptance Criteria

- [x] CA-05 — Victoire en 24:10 (1450 s), niveau 18 : `record_match` reçu deux fois pour la même partie (même `match_id`
      = graine + horodatage du marqueur) → `played` +1, `best_time` = 1450 si meilleur, une seule entrée d'historique.
- [x] CA-06 — 25 parties → historique de 20, la plus récente en tête.
- [x] F3 — `damage_dealt` cumulé ; `best_time` seulement sur victoires ; abandon compte dans `lost` et `abandoned` ;
      chaque entrée d'historique porte graine, mode, héros, résultat, durée, `data_version`.
- [x] CA-07 — Marqueur présent au lancement, sans `suspend.json` valide → une défaite (abandon) enregistrée une seule fois,
      marqueur effacé.
- [x] Une partie multijoueur (mode non `arena_solo_*`) n'écrit ni marqueur ni statistique.

---

## Implementation Notes

- `record_match` prend aujourd'hui 6 arguments positionnels : passer à `record_match(stats: Dictionary)` (forme ADR)
  en gardant l'appel de `match_server.gd:265` fonctionnel (changement additif : un dictionnaire construit à cet endroit).
- `begin_match` écrit `match_id` dans le marqueur ; `record_match` ignore un `match_id` déjà présent en tête d'historique.
- Écart corrigé : `_check_abandon` ne vérifie pas aujourd'hui qu'un `suspend.json` **valide** manque (règle 9).

---

## Files

- src/core/profile_service.gd, src/gameplay/match/match_server.gd (appel uniquement)
- tests/unit/profile/profile_record_match_test.gd, profile_history_cap_test.gd (nouveaux)
- tests/integration/profile/profile_abandon_test.gd (nouveau)

---

## Test Evidence

**Story Type**: Logic
**Status**: [ ] Tests à écrire puis passer

---

## Dependencies

- Depends on: story-001
- Unlocks: story-003, menus-et-hub story-003
