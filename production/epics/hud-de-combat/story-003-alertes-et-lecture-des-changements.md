# Story 003: Alertes et lecture des changements (vie basse, perte en deux temps, recharge prête, gain d'XP)

> **Epic**: HUD de combat
> **Status**: Complete
> **Layer**: Presentation
> **Type**: UI
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/hud-de-combat.md` — Core Rules R5, R6 ; Tuning Knobs ; Game Feel ; CA-03
**Requirement**: `TR-hud-001`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0002 / ADR-0014
**ADR Decision Summary**: le HUD écoute les signaux (héros local, Vagues, Boss, MatchServer) et n'écrit jamais l'état ; interface construite en code, échelle par réglage joueur
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Vie < seuil (30 %, données) : bord de l'écran rouge qui pulse ; rien d'opaque au centre (CA-03)
- [x] Perte de vie en deux temps : la part perdue reste en blanc puis fond en 0,4 s (données)
- [x] Recharge prête : petit flash de l'icône, **une seule fois** par recharge
- [x] Gain d'XP : la barre brille brièvement
- [x] Capture retenue (vie basse)

---

## Implementation Notes

Détection « vient d'être prête » (front montant) et alpha de pulsation dans le modèle pur.

---

## Files

- src/ui/hud_alerts.gd (nouveau), src/ui/hud_ability_icon.gd, src/ui/hud.gd, src/ui/combat_hud_model.gd
- assets/data/hud.json ; tests/unit/ui/combat_hud_model_test.gd

---

## Test Evidence

**Story Type**: UI
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-11) — tests/unit/ui/combat_hud_model_test.gd, tests/integration/ui/combat_hud_test.gd (suite complète : 446 tests, 0 échec) ; capture retenue production/qa/evidence/hud-low-health-2026-11-11.png

---

## Dependencies

- Depends on: 001
- Unlocks: —

---

## Completion Notes (2026-11-11, session autonome de Claude)

- `src/ui/hud_alerts.gd` : sous 30 % de vie (seuil `low_health_threshold`), un bord rouge `#E0331F` en dégradé pulse sur les bords de l'écran seulement (période 0,9 s, opacité 0,25 – 0,6, données `hud.json`) ; le centre reste libre.
- Perte en deux temps : une traînée blanche occupe la part perdue de la barre de vie, tient 0,15 s puis fond en 0,4 s (`damage_trail_hold` / `damage_trail_fade`).
- Recharge prête : flash blanc de l'icône sur 0,3 s, déclenché sur le front montant (une seule fois par recharge).
- Gain d'XP / montée de niveau : la barre d'XP s'éclaircit 0,35 s.
- Tests : unités (seuil, traînée, pulsation, flash) et intégration (25 % → alerte + traînée qui fond ; flash unique).
- Capture : `production/qa/evidence/hud-low-health-2026-11-11.png` (22 %, barre rouge, bord rouge). La traînée blanche n'apparaît pas sur la capture : le rendu logiciel est plus lent que la fonte de 0,4 s — à regarder en jeu (se faire toucher par un Faucheur).
- Écart : pas de sons « recharge prête » / « ultime prêt » (événements audio à créer par l'équipe Sons dans `audio.json` ; le HUD expose `on_ability_ready(id)` pour les brancher). Pas de réglage « réduire les animations » : la pulsation reste lente et ne clignote pas.
