# Story 003: Profil v3 (migration) et enregistrement de la méta-progression en fin de partie

> **Epic**: Méta-progression
> **Status**: Complete
> **Layer**: Feature
> **Type**: Integration
> **Estimate**: 2h
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/meta-progression.md` — Core Rules 6, 8 ; Edge Cases (abandon, suspension, profil illisible) ; CA-03, CA-04
**ADR Governing Implementation**: ADR-0009 (schéma versionné, migrations en chaîne, somme de contrôle)
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Schéma de profil v3 : bloc `meta` (`pm`, `active`, `completed`, `cursor`, `since_rotation`, `recent`, `title`) ; migration `migrate_v2_to_v3` dans la chaîne existante
- [x] Un profil v2 qui a déjà joué garde les 4 héros ; un profil sans partie ne reçoit que le Fantassin
- [x] CA-03 : un déblocage et les PM persistent après rechargement, sans avertissement (somme de contrôle valide)
- [x] CA-04 : `meta` modifié à la main ⇒ fichier ignoré avec avertissement (secours restauré, ou profil neuf) ; le jeu reste jouable
- [x] `MatchServer.end_match` transmet vague atteinte, série maximale, boss vaincus, meilleur temps de boss et réapparitions utilisées ; abandon = 0 PM
- [x] Partie suspendue puis reprise : les mesures suivent la suspension, les PM sont calculés à la fin réelle

---

## Implementation Notes

`ProfileService.record_match` reçoit un dernier paramètre facultatif `extra` (clés inconnues tolérées) et appelle `MetaModel.apply_match`. Le bilan reste dans `ProfileService.last_meta_report` (vidé à `begin_match`) pour l'écran de fin. La somme de contrôle couvre tout le dictionnaire du profil : aucun code d'intégrité supplémentaire n'a été nécessaire pour les nouveaux champs, les tests le prouvent.

---

## Files

- src/core/profile_service.gd (schéma v3, migration, `extra`, `last_meta_report`)
- src/gameplay/match/match_server.gd (`run_stats`, envoi en fin de partie, suspension)
- src/gameplay/waves/wave_manager.gd (5 lignes : vague, apparition et mort de boss, suspension)
- tests/integration/meta/meta_profile_test.gd
- tests/integration/meta/meta_match_server_test.gd
- tests/unit/profile/profile_v2_test.gd (une assertion : la chaîne de migration va maintenant jusqu'à v3)

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — meta_profile_test.gd (9), meta_match_server_test.gd (4) ; avec tests/unit/profile, tests/integration/profile et tests/unit/meta : 92 cas verts

---

## Completion Notes (2026-11-12, session autonome)

- Chaque entrée de l'historique porte maintenant `pm` (PM gagnés par la partie).
- Une ancienne partie suspendue (sans `run_stats`) reprend avec la vague courante mais sans la série maximale ni les boss déjà vaincus.
- `_check_abandon` (partie restée « en cours » au lancement) passe aussi par `apply_match` : 0 PM, aucune rotation.
