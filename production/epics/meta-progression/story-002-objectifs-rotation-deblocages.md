# Story 002: Objectifs de maîtrise, rotation, déblocages et contrat « aucune puissance »

> **Epic**: Méta-progression
> **Status**: Complete
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 3h
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/meta-progression.md` — Core Rules 1, 2, 4, 5, 6 ; States and Transitions ; Edge Cases ; CA-01, CA-05
**ADR Governing Implementation**: ADR-0008 (source `meta:` interdite)
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] CA-01 : test de contrat sur `meta.json` — aucun déblocage ne porte de modificateur de stat ni de clé de puissance ; genres limités à `hero` et `title`
- [x] CA-05 : un héros se débloque par un défi unique (ou par le rang) ; un déblocage ne s'efface jamais et n'est annoncé qu'une fois
- [x] 3 objectifs actifs ; seuls les objectifs actifs rapportent des PM ; un objectif accompli est remplacé (Edge Cases)
- [x] Rotation déterministe sans hasard (point de départ dérivé de l'identifiant de profil, curseur dans le profil) ; rotation lente après `rotation_every_matches` parties sans objectif accompli
- [x] Chaque objectif de `meta.json` utilise une métrique réellement enregistrée par la partie
- [x] Partie abandonnée : aucun objectif, aucun déblocage par défi, pas de rotation

---

## Implementation Notes

`MetaModel.apply_match(profile, run, cfg)` est le point d'entrée unique : il met à jour `profile.meta`, `profile.unlocks`, `profile.titles` et renvoie le bilan de l'écran de fin. `MatchRunStats` mesure la vague atteinte, la série maximale, les boss vaincus et le meilleur temps de boss (les deux dernières mesures n'existaient pas).

---

## Files

- src/core/meta_model.gd
- src/gameplay/match/match_run_stats.gd
- tests/unit/meta/meta_objectives_test.gd
- tests/unit/meta/meta_contract_test.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — meta_objectives_test.gd (18), meta_contract_test.gd (4) ; dossier tests/unit/meta : 32 cas verts

---

## Completion Notes (2026-11-12, session autonome)

- Questions ouvertes du GDD tranchées : le défi d'un héros est **unique** (non rejouable) ; rang **privé** ; pas de prestige ; cosmétiques et boutique hors périmètre.
- Les objectifs sont **rejouables par cycle** : quand tous ont été accomplis, la liste repart (sinon le rang 50, 35 355 PM, serait inatteignable avec 14 objectifs).
- « Esquive parfaite » et « partie sans dégâts d'un boss » (exemples du GDD) ne sont pas mesurés par le jeu : aucun objectif ne s'en sert.
- Le rang 2 de Demain-9 se vérifie après l'ajout des PM de la partie : la partie qui fait passer le rang débloque le héros.
