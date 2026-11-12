# Story 003: Lame boomerang, Rouille mordante et Tempête de ferraille

> **Epic**: Héros & compétences
> **Status**: Complete
> **Layer**: Feature
> **Type**: Integration
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/heros-et-competences.md` — Héros 1 (compétence, passif, ultime) ; F3, F4 ; CA-02, CA-03, CA-04, CA-06
**Requirement**: `TR-heros-003`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0004
**ADR Decision Summary**: zones actives balayées par requêtes de forme ; registre « déjà touché » par attaque, remis à zéro au demi-tour de la lame
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: MEDIUM

---

## Acceptance Criteria

- [x] CA-02 / TR-heros-003 : un ennemi sur la trajectoire est touché 2 fois (12 + 12) ; rattrapée, la recharge restante est divisée par 2 ; re-clic droit → retour immédiat
- [x] CA-03 / F3 : 3 marques → la lame fait 12 + 24 = 36, marques à 0, recharge −0,9 s, éclat de 10 sur un autre ennemi à 1,5 m (pas sur l'ennemi d'origine)
- [x] CA-04 : 1 marque disparaît après 4 s sans coup ; un 4ᵉ coup ne dépasse pas 3 marques ; un coup rafraîchit la durée
- [x] CA-06 : jauge pleine + E → jauge à 0, préparation invulnérable, 8 lames ; un ennemi à 5 m touché à l'aller et au retour (18 + arrachement, puis 18) ; marques arrachées ; les coups de l'ultime ne remplissent pas la jauge

---

## Implementation Notes

Comportement déjà en place (`boomerang.gd`, `rust_marks.gd`, `player.gd`) : la story le **prouve** par des tests sur la
vraie scène d'arène (ennemis figés, vagues coupées). Le test aller/retour a été vu **échouer** quand la remise à zéro du
registre (`_hits.reset()` au demi-tour) est retirée.

---

## Files

- tests/integration/heroes/heroes_blade_and_ultimate_test.gd, tests/unit/heroes/heroes_rust_marks_test.gd
- aucun changement de code de jeu

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — 6 tests d'intégration + 4 unitaires

---

## Dependencies

- Depends on: story-001 (jauge)
- Unlocks: story-005 (Boomerang Jumeau)

---

## Completion Notes (2026-11-12, session autonome de Claude)

- Aucun écart de comportement trouvé avec le GDD sur la lame, les marques et l'ultime.
- Écart de nommage seulement : le GDD propose des fichiers `test_boomerang.gd`, `test_rust_marks.gd`… ; les tests suivent
  la convention du projet (`heroes_<fonctionnalité>_test.gd`).
- Non couvert par test automatique : sensation du « tac » au rattrapage, lisibilité des 8 lames (à voir en jeu).
