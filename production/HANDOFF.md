# Journal de passation — Claude ↔ Codex

> À lire au début de chaque session, à mettre à jour à la fin. Règles : `AGENTS.md`.

## Version de référence
- Base : la version la plus avancée (4 héros Fantassin / Sévère / Brèche / Demain 9, modèles et animations, forge,
  augments, arène La Fonderie). Depuis 2026-11-11 elle vit sur `claude/fusion-2026-11-11` en attendant qu'elle
  devienne `main`.
- Ne plus travailler sur `claude/dev-2026-11-10`, `claude/dev-2026-11-10-b`, `claude/dev-2026-11-11` : ce sont
  d'anciennes lignes à un seul héros, sans modèles.

## Fait
- 2026-11-11 (Claude) : HUD de combat (bas centre, icônes, haut/coins, alerte de vie basse), chiffres de dégâts
  colorés, Tableau des records avec historique et graines, confirmation avant d'écraser une partie suspendue,
  profil v2 (migrations, verrou, secours, suspension atomique).

## En cours
- (rien)

## À reporter depuis l'ancienne ligne (Claude, 2026-11-10/11) — pas encore dans la version de référence
- Vagues : composition par budget, vagues spéciales, anneau d'apparition (`wave_composer`, `wave_schedule`, `spawn_placer`
  existent déjà comme modules mais ne sont pas branchés dans `wave_manager.gd`).
- IA ennemie : squelette à phases, télégraphes, ciblage par menace, Élites/affixes.
- Boss scriptés : jauge de déséquilibre, phases sans saut de seuil, sélection d'attaques en ticks.
- Arrêt sur image, secousse de caméra, mode photosensibilité.
- Les tests d'intégration correspondants sont rangés dans `production/port-pending/` (à remettre dans `tests/`).

## Ne pas toucher sans en parler
- `assets/models/`, `assets/animations/`, `design/art/animation-workshop/` (travail visuel et d'animation de Codex).
