# Story 002: Choix et relance envoyés au serveur, pause solo, file branchée

> **Epic**: Écran d'amélioration
> **Status**: In Progress
> **Layer**: Presentation
> **Type**: Integration
> **Estimate**: 3h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/ecran-d-amelioration.md` — R1, R4, R5, R6, R7, R10 ; CA-01, CA-04, CA-06 ; Edge Cases (double envoi, fin de partie)
**Requirement**: `TR-amelioration-001`, `TR-amelioration-002`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0006 (`MatchServer.request_offer_choice`) / ADR-0011 (`MatchServer.set_paused`, offres en `PROCESS_MODE_ALWAYS`)
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [ ] Le serveur tire l'offre (`open_offer`), valide le choix (`request_offer_choice(slot, offer_id, index)`) et la relance (`request_reroll`) ; l'écran n'applique plus rien lui-même
- [ ] Un choix envoyé deux fois n'est appliqué qu'une fois ; une relance à 0 restante est refusée et le bouton est désactivé (CA-04)
- [ ] Solo : la montée de niveau ouvre l'écran et met le jeu en pause par `MatchServer.set_paused` ; après le dernier choix le jeu reprend (CA-01)
- [ ] Deux montées de niveau : la seconde offre s'ouvre aussitôt avec « (2/2) » (CA-06)
- [ ] Fin de partie pendant une offre : l'écran se ferme sans appliquer de choix
- [ ] Relances comptées par `RerollState` dans le serveur (compteur lisible par le HUD : `server.rerolls.remaining(1)`) ; flux `loot:1` / `loot_reroll:1` inchangés (déterminisme)

---

## Implementation Notes

Registre pur `OfferLedger` (`src/gameplay/items/offer_ledger.gd`) côté serveur : id d'offre, objets, résolue ou non. `MatchServer` : ajouts ciblés (requêtes, `set_paused`, `rerolls`).

---

## Files

- src/gameplay/items/offer_ledger.gd (nouveau)
- src/gameplay/match/match_server.gd (ajouts ciblés)
- src/ui/levelup_ui.gd
- tests/unit/upgrade/offer_ledger_test.gd
- tests/integration/upgrade/levelup_flow_test.gd

---

## Test Evidence

**Story Type**: Integration
**Status**: [ ] Tests unitaires + intégration gdUnit4

---

## Dependencies

- Depends on: story 001
- Unlocks: story 003, 004
