# Story 005: Objets qui modifient une pièce du kit

> **Epic**: Héros & compétences
> **Status**: Complete
> **Layer**: Feature
> **Type**: Integration
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/heros-et-competences.md` — Core Rule R8 ; Edge Case « Boomerang Jumeau + passif » ; CA-11 ; `design/gdd/objets-et-raretes.md` (Boomerang Jumeau)
**Requirement**: `TR-heros-004`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0003
**ADR Decision Summary**: le kit est configuré par les données ; un objet déclare la pièce qu'il modifie, la pièce lit l'effet au moment d'agir, la fiche du héros n'est jamais modifiée
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] R8 : chaque objet qui vise un héros (`hero`) déclare la pièce du kit qu'il modifie (`kit` : `attack`, `skill`, `ultimate`, `passive`) ; un objet sans étiquette ou avec une pièce inconnue est signalé
- [x] CA-11 : avec le Boomerang Jumeau, chaque lame arrache seulement les marques des ennemis qu'elle touche ; un ennemi hors des trajectoires garde ses 3 marques ; une lame qui repasse sur un ennemi déjà arraché ne fait que ses dégâts de base
- [x] Nouvel objet **Tempête élargie** (épique, Fantassin, pièce `ultimate`) : la Tempête de ferraille projette 4 lames de plus (12 au lieu de 8, haut de la plage sûre 6 – 12 du GDD) ; ne sort que pour le Fantassin ; la fiche du héros reste à 8
- [x] Valeurs dans `loot_items.json` (`special_params.storm_blades.blades_add`, budget de puissance 5 points = épique)

---

## Implementation Notes

Pas de nouveau système : les objets de héros utilisaient déjà des stats propres (`blade_range_mult`…) ou des effets
spéciaux (`twin_boomerang`). L'étiquette `kit` rend la pièce visée explicite et vérifiable (`HeroKit.item_kit_errors`).
`player.gd` lit `storm_blades` au lancement de l'ultime (une ligne).

---

## Files

- assets/data/loot_items.json (étiquette `kit` sur les 30 objets de héros existants, objet `tempete_elargie`, effet `storm_blades`)
- src/gameplay/player/hero_kit.gd (`item_kit_errors`), src/gameplay/player/player.gd (`_release_ultimate`)
- tests/unit/heroes/heroes_kit_items_test.gd, tests/integration/heroes/heroes_kit_items_test.gd
- tools/qa/capture_heroes.gd (scénarios `storm`, `wide_storm`)

---

## Test Evidence

**Story Type**: Integration
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — 4 tests unitaires + 2 d'intégration
**Capture** : `production/qa/evidence/heros-wide_storm-2026-11-12.png` (ultime avec Tempête élargie, caméra de jeu)

---

## Dependencies

- Depends on: story-003
- Unlocks: —

---

## Completion Notes (2026-11-12, session autonome de Claude)

- Décision : rareté **épique** (5 points d'effet), un seul exemplaire. Pour retirer l'objet : supprimer l'entrée
  `tempete_elargie` de `loot_items.json` (le code ignore un effet absent).
- L'effet `storm_blades` (5 points) n'entre pas dans le tirage des Uniques (plafond de 3 points) : les graines
  existantes donnent les mêmes Uniques.
- À regarder en jeu : lisibilité de 12 traînées turquoise avec plusieurs ennemis à l'écran.
