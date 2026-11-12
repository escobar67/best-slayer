# Story 004: Double Boss et Nuit Néon

> **Epic**: Mutateurs de partie
> **Status**: In Review — à valider en jeu par Juan David
> **Layer**: Feature
> **Type**: Integration
> **Estimate**: 3h
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/mutateurs-de-partie.md` — R3 (Double Boss, Nuit Néon) ; Edge Case « Double Boss + coop » ; Visual/Audio Requirements (plancher de visibilité)
**ADR Governing Implementation**: ADR-0011, ADR-0005
**Engine**: Godot 4.7 | **Risk**: MEDIUM (deux boss simultanés)

---

## Acceptance Criteria

- [x] Double Boss : chaque combat de boss fait apparaître `boss_count` boss (2), chacun à `boss_health_mult` (60 %) de ses PV
- [x] Le combat ne se conclut (pause, récompense, victoire) qu'à la mort du dernier boss ; la mort du premier compte comme un kill
- [x] La barre de boss passe au survivant quand le boss affiché meurt
- [x] L'échelle coop est appliquée une seule fois, par chaque boss, sur ses propres PV
- [x] Nuit Néon : ambiance, soleil, ciel et exposition assombris ; l'ambiance ne passe jamais sous `visibility_floor`
- [x] Nuit Néon : chaque ennemi porte une lueur à la couleur de son attaque, plus vive pendant sa préparation ; halo autour du héros
- [x] Tous les réglages sont dans `mutators.json` (`hooks` de `double_boss`, bloc `neon_night`)

---

## Implementation Notes

Le directeur de vagues lit deux crochets (`boss_count`, `boss_health_mult`) et ne nomme pas le mutateur. `NeonNight` est un nœud de présentation ajouté par l'habillage d'arène ; il écoute `mutators_changed` du serveur et les apparitions d'ennemis.

---

## Files

- src/gameplay/waves/wave_manager.gd
- src/levels/arena/neon_night.gd
- src/levels/arena/arena_look.gd
- assets/data/mutators.json
- tests/integration/mutators/mutator_double_boss_test.gd
- tests/integration/mutators/mutator_neon_night_test.gd
- production/qa/evidence/mutateurs-nuit-neon-2026-11-12.png

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — mutator_double_boss_test.gd (5), mutator_neon_night_test.gd (5). Capture Nuit Néon depuis la caméra de jeu : `production/qa/evidence/mutateurs-nuit-neon-2026-11-12.png` (xvfb, opengl3).

**À valider en jeu** : lancer une partie avec `MatchSettings.mutators = "double_boss"` (ou attendre le tirage) et combattre les deux boss jusqu'au bout ; lancer une partie Nuit Néon et juger la lisibilité en mouvement avec une vague complète.

---

## Dependencies

- Depends on: 002
- Unlocks: —

---

## Completion Notes (2026-11-12, session autonome)

- Double Boss est testé sur l'apparition, les PV, l'enchaînement des morts, la victoire finale. Il n'a PAS été joué de bout en bout : deux boss qui attaquent en même temps (ondes de choc, invocations, musique, ducking) n'ont été vérifiés que par les tests, pas à la manette.
- La barre de boss ne montre qu'un boss à la fois (le premier, puis le survivant). Une double barre serait plus juste.
- Les récompenses (forge, offre épique) tombent une seule fois, à la mort du dernier boss.
- Nuit Néon, première version trop sombre (sol presque noir à la capture) : réglages remontés (`ambient_mult` 0,75, `sun_mult` 0,4, plancher 0,3) et halo ajouté autour du héros. Le plancher n'est pas encore relié à une option d'accessibilité du menu Options : il se règle dans `mutators.json`.
- Les lueurs d'ennemis sont des `OmniLight3D` sans ombre (une par ennemi, jusqu'à 30 à 60 en fin de partie) : coût à mesurer sur le PC de Juan David. La capture a été faite en opengl3 ; le rendu Forward+ peut différer.
- Les ennemis apparus par d'autres voies que le directeur de vagues (invocations qui ne passent pas par `enemy_spawned`) n'ont pas de lueur.
