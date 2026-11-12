# Story 002: Statistiques, historique et abandon = défaite

> **Epic**: Profil & sauvegarde
> **Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — tests/unit/profile/, tests/integration/profile/profile_match_stats_test.gd
> **Layer**: Core
> **Type**: Logic
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — tests/unit/profile/, tests/integration/profile/profile_match_stats_test.gd

---

## Dependencies

- Depends on: story-001
- Unlocks: story-003, menus-et-hub story-003

---

## Completion Notes

- Vérification 2026-11-12 contre `src/core/profile_service.gd` (commit d54ddfc) : CA-05, CA-06, multijoueur sans écriture
  déjà couverts par `profile_v2_test.gd` / `profile_save_test.gd`.
- Écarts corrigés :
  - **Graines 64 bits tronquées** : le profil passait par `JSON.parse_string` qui relit tout nombre en flottant (53 bits) —
    une graine 8593334250505234209 revenait 8593334250505234432 (mauvais code BS-… dans les records). Nouveau codec pur
    `encode_big_ints` / `decode_big_ints` (préfixe `#i64:`), appliqué au profil et à `suspend.json`. Test vu en échec avant.
  - **F3 dégâts infligés** : rien ne les comptait. `MatchServer.damage_dealt` cumule `final_damage` des coups de l'équipe
    `hero` (`Combat.events().hit_landed`), est transmis à `record_match`, et survit à la suspension (2 lignes dans
    `wave_manager.gd`).
  - **R9** : `_check_abandon` ne compte plus d'abandon si un `suspend.json` **valide** existe (arrêt entre écriture de la
    suspension et effacement du marqueur) ; une suspension abîmée compte toujours comme abandon.
- Décision : `record_match` garde sa signature positionnelle (+ `damage_dealt` optionnel) plutôt qu'un dictionnaire ADR —
  un seul appelant, changement non nécessaire au résultat.
- Tests : `tests/unit/profile/profile_abandon_test.gd` (7), `tests/integration/profile/profile_match_stats_test.gd` (2).
