# Epic: XP & niveaux

> **Layer**: Core
> **GDD**: design/gdd/xp-et-niveaux.md
> **Architecture Module**: Progression + XpDistributor
> **Status**: Ready
> **Stories**: 3 stories créées — voir le tableau ci-dessous

## Overview

XP & niveaux transforme les éliminations en **progression pendant la partie** : chaque ennemi vaincu lâche des **gemmes d'expérience** ; les ramasser remplit une jauge ; à chaque palier, le joueur **monte de niveau**, reçoit un **petit bonus de stats fixe** et une **offre d'objets** (GDD Objets & raretés). Le rythme vise une montée de niveau toutes les 70 à 90 secondes, soit 20 à 25 niveaux sur une partie de 30 minutes. En multijoueur, l'XP est **partagée par proximité** : les coéquipiers proches de la gemme ramassée reçoivent l'XP, ce qui récompense le jeu groupé. Le niveau et l'XP repartent de zéro à chaque partie.

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0002: Communication par signaux et services (autoloads) | chaque système émet des **signaux** typés pour ses événements ; quelques **autoloads** (services) seulement pour l'état global (GameData, Rng, Profile, Settings, Feedback, Audio) ; interdiction de… | LOW |
| ADR-0006: Simulation à tick fixe 60 Hz avec serveur qui fait autorité | simulation de gameplay à tick fixe 60 Hz (`_physics_process`), un serveur (local en solo) qui détient l'état et le hasard, des clients qui envoient leurs entrées, prédisent leur héros et… | HIGH |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-xp-001 | Gemmes d'XP ramassées par attraction ; partage par proximité décidé côté serveur (XpDistributor) | ⚠️ Partiel (ADR-0006) — précisé au niveau des stories |
| TR-xp-002 | Progression par héros (add_xp, niveau) ; signaux xp_changed et leveled_up | ⚠️ Partiel (ADR-0002) — précisé au niveau des stories |

## Untraced Requirements

- TR-xp-001 : couverture partielle, détail à fixer dans une story
- TR-xp-002 : couverture partielle, détail à fixer dans une story

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/xp-et-niveaux.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)

## Stories

| # | Story | Type | Estimate | Status |
|---|-------|------|----------|--------|
| 001 | [Courbe d'XP et gain de niveaux (calcul pur)](story-001-courbe-et-niveaux.md) | Logic | 3h | Complete |
| 002 | [Brancher XpMath et les bonus de niveau dans le héros](story-002-integration-joueur.md) | Integration | 4h | Ready |
| 003 | [Partage d'XP par proximité (XpDistributor, serveur)](story-003-partage-par-proximite.md) | Logic | 4h | Complete |
