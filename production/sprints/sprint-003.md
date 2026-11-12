# Sprint 3 — nuit du 2026-11-12 (session autonome)

> Ouvert le 2026-11-12 vers 1 h par la session planifiée de Claude (sprint-plan appliqué à la main, mode allégé).
> Le sprint 2 est clos (3/3 stories done). Base : `claude/2026-11-12-severe-astrale` (nouvelle DA, sons, Sévère),
> branche la plus avancée et descendante directe de `main`, fusionnée dans `main` par cette session.
> Unité de charge : heures. Capacité : une nuit entière ≈ 35 h estimées (plusieurs agents en parallèle).

## Sprint Goal
Terminer **tous les epics MVP** encore ouverts (Héros & compétences, Écran d'amélioration, Sons & musique,
Profil & sauvegarde, Menus & hub, HUD 006–007), puis faire entrer en jeu les premiers systèmes **Vertical Slice**
visibles : mutateurs de partie, événements aléatoires, monnaies & méta-progression, boss adaptatifs, tutoriel.

## Capacity
- Total : 35 h estimées · Buffer 20 % : 7 h · Disponible : 28 h

## Tasks (epics, stories détaillées dans `production/epics/<epic>/`)

### Must Have — fin du MVP
| Epic | Owner | Est. (h) | Notes |
|------|-------|----------|-------|
| Profil & sauvegarde (001–004) | Claude | 2 | Code livré le 2026-11-11 (profil v2) : vérifier, compléter, clore |
| Menus & hub (001–005) | Claude | 3 | Code livré le 2026-11-11 : vérifier, compléter, clore |
| HUD de combat 006–007 | Claude | 3 | Écrans de fin, échelle et opacité |
| Héros & compétences | Claude | 6 | Stories à créer depuis le GDD, alignement des 4 héros |
| Écran d'amélioration | Claude | 4 | Stories à créer ; `levelup_ui.gd` existant à aligner |
| Sons & musique | Claude | 4 | Stories à créer ; bus, voix, musique par couches (ADR-0013) |

### Should Have — Vertical Slice
| Système | Owner | Est. (h) |
|---------|-------|----------|
| Mutateurs de partie | Claude | 4 |
| Événements aléatoires | Claude | 4 |
| Monnaies & matériaux + Méta-progression | Claude | 5 |

### Nice to Have
| Système | Owner | Est. (h) |
|---------|-------|----------|
| Boss adaptatifs | Claude | 4 |
| Tutoriel & accessibilité (tutoriel minimal) | Claude | 3 |
| Arène procédurale | Claude | 5 |

## Risks
| Risk | Probability | Impact | Mitigation |
|------|------------|--------|------------|
| Conflits entre agents parallèles sur `player.gd`, `hud.gd`, `wave_manager.gd`, `match_server.gd` | Haute | Moyen | Vagues d'agents sur des zones de fichiers distinctes, intégration une par une, suite complète après chaque fusion |
| Pas d'écran sur le serveur : captures limitées | Moyenne | Moyen | xvfb + OpenGL si possible ; sinon story « In Review — à valider en jeu par Juan David » |
| GDD Vertical Slice en Draft | Haute | Faible | Décisions notées dans le rapport du matin |
