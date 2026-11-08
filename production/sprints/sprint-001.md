# Sprint 1 — 2026-11-09 to 2026-11-22

> Revue de production PR-SPRINT : ignorée — mode lean. Plan QA : `production/qa/qa-plan-sprint-001-2026-11-09.md`.
> Unité de charge : **heures** (la colonne « Est. » est en heures ; capacité de Juan David ≈ 5 h par semaine).

## Sprint Goal
Rendre `GameData` fiable (chargement validé, empreinte de contenu, lecture seule) pour que tous les systèmes suivants lisent leurs valeurs au même endroit.

## Goal Prerequisites
| Needed to show the goal | Status |
|-------------------------|--------|
| None: the goal has nothing to run or show (logique et tests uniquement ; gdUnit4 est installé dans `addons/`) | exists |

## Capacity
- Total hours: 10 (2 semaines × 5 h)
- Buffer (20%): 2 h réservées à l'imprévu
- Available: 8 h

## Tasks

### Must Have (Critical Path)
| ID | Task | Agent/Owner | Est. (h) | Dependencies | Acceptance Criteria |
|----|------|-------------|----------|--------------|---------------------|
| 1-1 | [Chargeur GameData : manifeste, schémas et validation](../epics/donnees-equilibrage/story-001-chargeur-et-validation.md) | Juan David (+ Claude) | 4 | Aucune | CA-01, CA-02, CA-04 du GDD Données |
| 1-2 | [Empreinte de contenu et lecture seule](../epics/donnees-equilibrage/story-002-hash-et-lecture-seule.md) | Juan David (+ Claude) | 2 | 1-1 | CA-03, CA-05 |

### Should Have
| ID | Task | Agent/Owner | Est. (h) | Dependencies | Acceptance Criteria |
|----|------|-------------|----------|--------------|---------------------|
| 1-3 | [Compatibilité des versions et export](../epics/donnees-equilibrage/story-003-compatibilite-et-export.md) | Juan David (+ Claude) | 2 | 1-2 | CA-06 (partie logique), CA-07 |

### Nice to Have
| ID | Task | Agent/Owner | Est. (h) | Dependencies | Acceptance Criteria |
|----|------|-------------|----------|--------------|---------------------|
| 2-1 | [Dérivation des flux (F1) et registre](../epics/hasard-a-graine/story-001-derivation-et-registre.md) | Juan David (+ Claude) | 4 | Aucune | CA-01, CA-03, CA-13 du GDD Hasard (dépasse la capacité : seulement si les Must/Should finissent tôt) |

## Carryover from Previous Sprint
| Task | Reason | New Estimate |
|------|--------|-------------|
| Aucune (premier sprint) | — | — |

## Risks
| Risk | Probability | Impact | Mitigation |
|------|------------|--------|------------|
| Le code existant de `game_data.gd` contient des nombres de gameplay en dur ailleurs dans `src/` | Moyenne | Moyen | Lister les valeurs trouvées pendant 1-1 ; le surplus devient une story de retrofit |
| Capacité réelle inférieure à 5 h par semaine | Moyenne | Moyen | Garder 1-1 et 1-2 comme seuls Must ; 1-3 saute au sprint 2 |
| Première utilisation de gdUnit4 plus longue que prévu | Moyenne | Faible | Commencer par un test minimal de lecture du manifeste |

## Dependencies on External Factors
- Godot 4.7.2 et gdUnit4 installés sur le PC (déjà le cas).
- Le refus de connexion réel (CA-06) dépend de l'épopée Réseau (Alpha) : seule la fonction de comparaison est testée ici.

## Definition of Done for this Sprint
- [ ] All Must Have tasks completed
- [ ] All tasks pass acceptance criteria
- [x] QA plan exists (`production/qa/qa-plan-sprint-001-2026-11-09.md`)
- [ ] All Logic/Integration stories have passing unit/integration tests
- [ ] Smoke check passed (`/smoke-check sprint`)
- [ ] QA sign-off report: APPROVED or APPROVED WITH CONDITIONS (`/team-qa sprint`)
- [ ] No S1 or S2 bugs in delivered features
- [ ] Design documents updated for any deviations
- [ ] Code reviewed and merged

## Backlog Foundation prêt pour les sprints suivants
Hasard 2-1 à 2-4 (dérivation, flux et tirages, code de seed, lint) et Contrôleur 3-1 à 3-3 (mouvement et saut, dash, entrées et signaux) : 7 stories Ready (≈ 22 h, soit 4 à 5 semaines). Les epics Core, Feature et Presentation n'ont pas encore de stories (`/create-stories <epic>`).
