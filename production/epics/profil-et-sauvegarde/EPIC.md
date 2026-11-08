# Epic: Profil & sauvegarde

> **Layer**: Core
> **GDD**: design/gdd/profil-et-sauvegarde.md
> **Architecture Module**: ProfileService / SettingsService / SuspendService
> **Status**: Ready
> **Stories**: Not yet created — run `/create-stories profil-et-sauvegarde`

## Overview

Le système possède trois fichiers dans `user://` : `profile.json` (progression hors partie), `settings.cfg` (options et touches) et `suspend.json` (partie solo suspendue, au plus une). Il ne stocke **aucune puissance** : rien de ce qu'il contient ne modifie les stats d'un héros en partie. Il écoute `match_ended(stats)` de Gestion de partie pour mettre à jour les statistiques, et fournit aux menus du hub la liste des héros et cosmétiques débloqués.

## Governing ADRs

| ADR | Decision Summary | Engine Risk |
|-----|------------------|-------------|
| ADR-0007: Hasard à graine : flux nommés dérivés par SHA-256 | une graine maître par partie, des flux nommés (`arena`, `waves`, `spawns`, `enemy_ai`, `boss`, `loot:<slot>`…) dont la graine est dérivée par SHA-256, chacun avec son propre… | MEDIUM |
| ADR-0009: Sauvegarde : profil, options et suspension en fichiers séparés à écriture atomique | trois fichiers séparés dans `user://` (`profile.json`, `settings.cfg`, `suspend.json`), écriture atomique avec trois sauvegardes de secours, migrations de schéma en chaîne, marqueur de partie en… | LOW |

## GDD Requirements

| TR-ID | Requirement | ADR Coverage |
|-------|-------------|--------------|
| TR-profil-001 | Trois fichiers séparés dans user:// (profile.json, settings.cfg, suspend.json) ; écriture atomique avec 3 sauvegardes de secours | ADR-0009 ✅ |
| TR-profil-002 | Migrations de schéma vN→vN+1 en chaîne au chargement | ADR-0009 ✅ |
| TR-profil-003 | Marqueur match_in_progress ; quitter sans suspendre = défaite enregistrée | ADR-0009 ✅ |
| TR-profil-004 | Suspension solo entre deux vagues avec instantané complet (état des flux de hasard inclus) | ADR-0009, ADR-0007 ✅ |
| TR-profil-005 | SettingsService (ConfigFile) : options appliquées et persistées | ADR-0009 ✅ |

## Definition of Done

- Every story implemented, reviewed and closed with `/story-done`
- Every acceptance criterion of design/gdd/profil-et-sauvegarde.md verified
- Logic and Integration stories have passing tests in the test root
- Visual/Feel and UI stories have retained screenshots in `production/qa/evidence/`
  (a lead sign-off too for Visual/Feel)
