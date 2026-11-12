# Story 003: Butin au sol ramassable, crédité au ramassage

> **Epic**: Monnaies & matériaux
> **Status**: Complete
> **Layer**: Feature
> **Type**: Visual/Feel
> **Estimate**: 3h
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/monnaies-et-materiaux.md` — règles 2, 3, 7 ; cas limite « mort pendant le ramassage » ; Visual/Audio
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Un ennemi tué lâche un lot d'Or ; un Élite lâche en plus sa ferrite et le matériau de son affixe ; un boss de mi-parcours lâche sa récompense (dont la Poussière de Faille)
- [x] Le butin est attiré vers le héros dans le rayon `pickup_radius`, comme l'XP ; en fin de vague tout le butin vient au joueur
- [x] Le gain n'est crédité qu'au ramassage, une seule fois, par `MatchServer.grant` ; un client ne crédite rien
- [x] Butin individuel : chaque objet appartient à un emplacement de joueur
- [x] Héros mort : le butin reste au sol jusqu'à la réapparition
- [x] Performance : l'Or proche se regroupe en un lot ; jamais plus de `pickup.max_on_ground` objets au sol
- [x] Couleur par ressource (or pour l'Or), formes en primitives (jeton pour l'Or, éclat cubique pour les matériaux, plus gros s'il est rare) ; son de ramassage par événements audio existants (`gem`, `card_pick`, `rarity_flash`)
- [x] Capture d'un combat avec butin au sol : `production/qa/evidence/monnaies-butin-au-sol-2026-11-12.png`

---

## Implementation Notes

`src/gameplay/economy/loot_pickup.gd` (modèle : `xp_gem.gd`). `wave_manager.gd` : deux lignes d'appel remplacent le crédit direct (`drop_for_kill`, `drop_for_boss`) et un preload. L'attraction de fin de vague écoute `MatchServer.phase_changed` (phase BREAK), sans toucher les boucles existantes. Limites connues : la ferrite et la cendre ont des teintes proches au sol ; un butin encore en vol au moment d'une suspension est perdu (il est attiré dès la fin de vague, donc la fenêtre est très courte).

---

## Files

- src/gameplay/economy/loot_pickup.gd, src/gameplay/waves/wave_manager.gd
- assets/data/currencies.json (`pickup`, `feedback`)
- tests/integration/economy/loot_pickup_test.gd, tests/integration/forge_shop_test.gd
- tools/qa/capture_monnaies.gd

---

## Test Evidence

**Story Type**: Visual/Feel
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — loot_pickup_test.gd (9) ; capture retenue et regardée. Sensation du ramassage (vitesse d'attraction, lisibilité en mouvement) à valider en jeu par Juan David.

---

## Dependencies

- Depends on: 002
- Unlocks: 004
