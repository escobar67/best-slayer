# Sprint 2 — 2026-11-10 to 2026-11-23

> Ouvert le 2026-11-10 par la session planifiée de Claude (sprint-plan appliqué à la main) : toutes les stories du
> sprint 1 sont terminées avant sa date de fin. Revue de production PR-SPRINT : ignorée (session autonome).
> Unité de charge : **heures**. Capacité : une session autonome ≈ 6 h + le temps de Juan David (≈ 5 h/semaine).

## Sprint Goal
Rendre les **offres d'objets** et l'**XP** fidèles au GDD côté serveur : relances comptées par le serveur (CA-03 Objets),
partage d'XP par proximité (CA-05 XP), puis budget de puissance des Uniques (CA-05/CA-06 Objets).

## Goal Prerequisites
| Needed to show the goal | Status |
|-------------------------|--------|
| None: logique pure + tests gdUnit4 ; la relance est déjà visible dans l'écran de niveau (touche R) | exists |

## Capacity
- Total hours: 16 (session autonome 6 h + 2 semaines × 5 h)
- Buffer (20%): 3 h
- Available: 13 h

## Tasks

### Must Have (Critical Path)
| ID | Task | Agent/Owner | Est. (h) | Dependencies | Acceptance Criteria |
|----|------|-------------|----------|--------------|---------------------|
| objets-002 | [Relances de l'offre (3 par partie)](../epics/objets-et-raretes/story-002-relances.md) | Claude | 3 | objets-001 (fait) | CA-03 du GDD Objets |
| xp-003 | [Partage d'XP par proximité](../epics/xp-et-niveaux/story-003-partage-par-proximite.md) | Claude | 4 | xp-001 (fait) | CA-05 du GDD XP (calcul serveur) |

### Should Have
| ID | Task | Agent/Owner | Est. (h) | Dependencies | Acceptance Criteria |
|----|------|-------------|----------|--------------|---------------------|
| objets-003 | [Budget de puissance et Uniques](../epics/objets-et-raretes/story-003-budget-et-unique.md) | Claude / Juan David | 5 | objets-001 | CA-05, CA-06 du GDD Objets |

### Nice to Have
| ID | Task | Agent/Owner | Est. (h) | Dependencies | Acceptance Criteria |
|----|------|-------------|----------|--------------|---------------------|
| — | `/create-stories profil-et-sauvegarde` (dernier epic Core sans stories) | Claude | 1 | — | Stories Ready |

## Carryover from Previous Sprint
| Task | Reason | New Estimate |
|------|--------|-------------|
| Contrôleur 001 / 002 / 003 (In Progress) | Hors sprint 1 ; écarts code ↔ GDD (coyote time, borne de `move_speed_mult`, durée du dash 0,16 s vs 9 ticks, un dash en l'air) **en attente d'une décision de Juan David** : changer la sensation de jeu sans lui serait trancher une décision de design | 1–2 h après décision |

## Risks
| Risk | Probability | Impact | Mitigation |
|------|------------|--------|------------|
| Le partage d'XP n'est observable qu'en multijoueur (réseau = Alpha) | Haute | Faible | Calcul pur testé ; en solo la règle ne change rien (GDD R3) |
| Le générateur d'Uniques actuel change le contenu tiré (re-seed des parties existantes) | Moyenne | Moyen | objets-003 en Should ; suspensions de partie : compatibilité vérifiée par `content_hash` |

## Dependencies on External Factors
- Réponses de Juan David sur les écarts du Contrôleur (voir rapport quotidien).

## Definition of Done for this Sprint
- [ ] All Must Have tasks completed
- [ ] All tasks pass acceptance criteria
- [ ] All Logic/Integration stories have passing unit/integration tests
- [ ] Smoke check passed
- [ ] No S1 or S2 bugs in delivered features
- [ ] Design documents updated for any deviations
- [ ] Code reviewed and merged
