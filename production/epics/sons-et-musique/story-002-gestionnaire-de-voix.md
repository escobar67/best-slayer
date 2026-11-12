# Story 002: Gestionnaire de voix : 48 voix, 4 par son, priorités, vol de voix, variations

> **Epic**: Sons & musique
> **Status**: Complete
> **Layer**: Presentation
> **Type**: Logic
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/sons-et-musique.md` — R2, R3, R4 ; CA-02, CA-04
**Requirement**: `TR-sons-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0013 / ADR-0007 (hasard cosmétique)
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Modèle pur `AudioVoiceModel` : au plus 48 voix, au plus 4 instances d'un même son (la plus ancienne est coupée si le nouveau son est plus prioritaire ou de même priorité ; sinon refus)
- [x] Vol de voix : à 48, la voix la moins prioritaire (puis la plus ancienne) est coupée ; un P1 n'est jamais coupé
- [x] 20 explosions au même tick → au plus 4 explosions ; un télégraphe de boss simultané est joué (CA-02)
- [x] Variantes : jamais deux fois la même d'affilée ; hauteur ±(pitch_variation) et volume ±(volume_variation_db/2) ; aucun flux de gameplay n'avance (CA-04)
- [x] `AudioService` délègue toutes ses décisions au modèle

---

## Implementation Notes

Le modèle ne connaît que des id de voix, des priorités et des horodatages ; `AudioService` crée/coupe les lecteurs.

---

## Files

- src/core/audio_voice_model.gd (nouveau)
- src/core/audio_service.gd
- tests/unit/audio/audio_voice_model_test.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — audio_voice_model_test.gd (8) ; tests/unit/audio + rng : verts

---

## Dependencies

- Depends on: 001
- Unlocks: 003, 005

---

## Completion Notes (2026-11-12, session autonome de Claude)

- `src/core/audio_voice_model.gd` (nouveau) : modèle pur des voix — 48 voix, 4 instances par son (la plus ancienne remplacée si le nouveau son est au moins aussi important, sinon refus), vol de la voix la moins importante puis la plus ancienne, P1 jamais volé et toujours joué (même au-delà de 48 si tout est P1), choix de variante sans répétition, variation de hauteur/volume à partir de tirages fournis.
- `audio_service.gd` : délègue toutes les décisions au modèle ; un seul point de hasard cosmétique (`_u()` → `Rng.cosmetic()`), le lint RNG reste dans sa référence (2) ; la variante n'est plus un hachage déterministe mais un vrai tirage cosmétique.
- Décision : pour un son P1 qui atteint sa limite d'instances (4 télégraphes identiques), la plus ancienne instance du MÊME son est remplacée (l'information est la même, la plus récente compte) ; aucune autre voix P1 n'est jamais coupée.
- La coupure « la plus lointaine » (R3) n'est pas implémentée : le critère est l'ancienneté (les effets ne sont pas encore tous spatialisés, ADR-0013 §8).
- Tests : `tests/unit/audio/audio_voice_model_test.gd` (8 : 20 explosions → ≤ 4 et télégraphe de boss joué — CA-02, vol de voix, refus, P1 protégé, limite par son, libération, 10 coups → ≥ 3 variantes et hauteurs différentes sans faire avancer les flux de gameplay — CA-04, jamais deux fois la même variante). Lint RNG vert.
