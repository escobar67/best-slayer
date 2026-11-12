# Story 002: Choix et relance envoyés au serveur, pause solo, file branchée

> **Epic**: Écran d'amélioration
> **Status**: Complete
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

- [x] Le serveur tire l'offre (`open_offer`), valide le choix (`request_offer_choice(slot, offer_id, index)`) et la relance (`request_reroll`) ; l'écran n'applique plus rien lui-même
- [x] Un choix envoyé deux fois n'est appliqué qu'une fois ; une relance à 0 restante est refusée et le bouton est désactivé (CA-04)
- [x] Solo : la montée de niveau ouvre l'écran et met le jeu en pause par `MatchServer.set_paused` ; après le dernier choix le jeu reprend (CA-01)
- [x] Deux montées de niveau : la seconde offre s'ouvre aussitôt avec « (2/2) » (CA-06)
- [x] Fin de partie pendant une offre : l'écran se ferme sans appliquer de choix
- [x] Relances comptées par `RerollState` dans le serveur (compteur lisible par le HUD : `server.rerolls.remaining(1)`) ; flux `loot:1` / `loot_reroll:1` inchangés (déterminisme)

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
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — offer_ledger_test.gd (4), levelup_flow_test.gd (7) ; vagues/boss/MatchServer/HUD : 103 cas verts

---

## Dependencies

- Depends on: story 001
- Unlocks: story 003, 004

---

## Completion Notes (2026-11-12, session autonome de Claude)

- `MatchServer` (ajouts ciblés) : `open_offer(slot, boss)` tire l'offre (mêmes flux `loot:<slot>` / `loot_reroll:<slot>` qu'avant : déterminisme inchangé), `request_offer_choice(slot, offer_id, index)` valide puis applique `add_item`, `request_reroll(slot, offer_id)`, signal `offer_request_resolved`, `set_paused(on)` (solo seulement, ADR-0011), `is_solo()`. Relances : `rerolls` (RerollState, par joueur) remis en place — le HUD lisait déjà `server.rerolls.remaining(1)` mais le champ avait disparu à une fusion ; `rerolls_used` reste disponible (propriété) pour la suspension et `wave_manager.gd`. Les offres ouvertes sont annulées à la fin de partie.
- `src/gameplay/items/offer_ledger.gd` : registre pur (id d'offre, joueur, objets, résolue) — un double envoi est refusé (`already_resolved`), index et joueur vérifiés.
- `levelup_ui.gd` : n'applique plus rien lui-même ; file, titre « (1/2) » (mis à jour quand une seconde offre arrive pendant la première), demande unique en vol via `levelup_model.gd`, pause par le serveur, fermeture sans choix à `match_ended`. Compatibilité gardée pour les tests existants (`_boss_offer`, `_choices`, `_pick`, `_is_unlocked`, `_opened_ms`) et `pending_count()` pour le HUD.
- Profilage temporaire du gel à l'ouverture : conservé mais coupé (`PROFILE := false`) ; le préchauffage reste.
- En solo la réponse du serveur est synchrone (même processus) ; la latence est tout de même mesurée (`model.last_latency_ms`).
- Tests : `tests/unit/upgrade/offer_ledger_test.gd` (4), `tests/integration/upgrade/levelup_flow_test.gd` (7 : pause solo et reprise, file (1/2)→(2/2), double choix appliqué une fois, dernière relance pressée deux fois, fin de partie sans choix, compteur de relances). Tests existants vagues / boss / MatchServer / HUD : 103 cas verts.
