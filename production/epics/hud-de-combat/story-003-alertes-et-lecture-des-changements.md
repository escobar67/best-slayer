# Story 003: Alertes et lecture des changements (vie basse, perte en deux temps, recharge prête, gain d'XP)

> **Epic**: HUD de combat
> **Status**: Ready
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

- [ ] Vie < seuil (30 %, données) : bord de l'écran rouge qui pulse ; rien d'opaque au centre (CA-03)
- [ ] Perte de vie en deux temps : la part perdue reste en blanc puis fond en 0,4 s (données)
- [ ] Recharge prête : petit flash de l'icône, **une seule fois** par recharge
- [ ] Gain d'XP : la barre brille brièvement
- [ ] Capture retenue (vie basse)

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
**Status**: [ ] À faire

---

## Dependencies

- Depends on: 001
- Unlocks: —
