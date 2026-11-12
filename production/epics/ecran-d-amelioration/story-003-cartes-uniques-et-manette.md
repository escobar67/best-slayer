# Story 003: Cartes : Uniques, étiquettes, comparaison, navigation manette

> **Epic**: Écran d'amélioration
> **Status**: Complete
> **Layer**: Presentation
> **Type**: UI
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/ecran-d-amelioration.md` — R2, R3, R8, R9 ; CA-05, CA-07, CA-08 ; Visual/Audio Requirements
**Requirement**: `TR-amelioration-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0014 (interface en code, thème « Cour des Astres Morts »)
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Carte : rareté (couleur + libellé + forme de cadre distincte par rareté), nom, étiquettes, effets, avant → après, « ×2 → ×3 » (R2, CA-05)
- [x] Unique : cadre propre animé (liseré qui tourne sur l'arc-en-ciel), nom généré, liste complète de ses effets (R3, CA-08)
- [x] Rareté reconnaissable sans la couleur (libellé + motif de cadre) (R9, CA-08)
- [x] Navigation clavier (←/→, Entrée) et manette (gauche/droite + A ; Y = relance) : la carte sélectionnée est choisie (CA-07)
- [x] Survol / sélection : panneau de comparaison des stats qui changent (R8)
- [x] Sons d'interface : ouverture, éclat de rareté selon la meilleure carte, survol, choix (par l'autoload Audio)
- [x] Capture `tools/qa/capture_levelup.gd` depuis la caméra de jeu

---

## Implementation Notes

Les textes et décisions viennent du modèle (story 001) ; la vue ne lit que lui et le héros.

---

## Files

- src/ui/levelup_ui.gd
- src/ui/levelup_card.gd (nouveau)
- tools/qa/capture_levelup.gd (nouveau)
- assets/data/audio.json (sons d'interface)
- tests/integration/upgrade/levelup_navigation_test.gd
- production/qa/evidence/levelup-*-2026-11-12.png

---

## Test Evidence

**Story Type**: UI
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — levelup_navigation_test.gd (5) ; captures production/qa/evidence/levelup-*-2026-11-12.png

---

## Dependencies

- Depends on: story 001, 002
- Unlocks: —

---

## Completion Notes (2026-11-12, session autonome de Claude)

- `src/ui/levelup_card.gd` (nouveau) : fabrique des cartes. Cadre dessiné par rareté (`RarityFrame`) : commun rien, rare coins, super rare coins doubles, épique coins + barres latérales, légendaire bordure pleine, Unique liseré arc-en-ciel qui tourne ; rangée de losanges « ◆◆◆◇◇◇ » + libellé = rareté lisible en niveaux de gris (capture `-gris`). Fond sombre sous le texte (la carte de verre laissait voir les ennemis). Étiquettes, effets complets d'un Unique (« • … »), lignes avant → après (Stats F1), « Nouveau » / « ×2 → ×3 ».
- `levelup_ui.gd` : navigation ←/→ et valider (clavier `ui_left/ui_right/ui_accept`, manette croix + A ; Y = relance) via `model.selected` ; survol souris = sélection ; ligne de comparaison sous les cartes (R8) ; apparition échelonnée des cartes (0,15 s) ; sons d'interface `offer_open`, `card_hover`, `rarity_flash` (épique) / `rarity_flash_high` (légendaire et Unique), `card_pick`.
- Tailles de texte exprimées dans la fenêtre de base 1152×648 (étirée ×1,67 à 1080p) : corps 13 → ~22 px, nom 17 → ~28 px (R9 : ≥ 18 px).
- `assets/data/audio.json` : 4 événements d'interface ajoutés ; ils réutilisent provisoirement `card_pick_1.wav` et `level_up_1.wav` (à remplacer par de vrais sons d'éclat de rareté).
- Captures (`tools/qa/capture_levelup.gd`, scénarios offer / rarities / queue / selected) : `production/qa/evidence/levelup-offer-2026-11-12.png`, `levelup-rarities-2026-11-12.png`, `levelup-rarities-2026-11-12-gris.png`, `levelup-queue-2026-11-12.png`, `levelup-selected-2026-11-12.png` — regardées : cartes lisibles, rareté distincte en gris, titre « (1/2) », carte 2 sélectionnée à la manette avec sa comparaison.
- Écart GDD signalé (non tranché, données de `loot_items.json`) : couleurs de rareté du GDD (super rare violet, épique rose-magenta, légendaire or, Unique arc-en-ciel) ≠ données (super rare turquoise, épique violet, légendaire orange, Unique rouge-rose `#ff3c64`, alors que le rouge est réservé au corps à corps). Le cadre de l'Unique est arc-en-ciel quelle que soit la donnée.
- Tests : `tests/integration/upgrade/levelup_navigation_test.gd` (5 : manette droite + valider choisit la 2e carte, valider absorbé pendant le verrou, avant → après et ×1 → ×2, carte Unique et tous ses effets, rang lisible sans couleur).
