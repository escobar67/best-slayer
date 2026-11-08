# ADR-0003: Entités de combat : base commune + composants + données

## Status

Accepted

> **Who may move this to `Accepted`: the user, or `technical-director` on the
> user's explicit confirmation. No other agent, and no skill on its own.**

## Date

2026-11-08

## Last Verified

2026-11-08

## Decision Makers

Juan David (auteur) + Claude (rétro-documentation, mode lean)

## Summary

Ennemis, boss et héros partagent beaucoup (PV, dégâts reçus, recul, états d'attaque) mais diffèrent par leur comportement. Décision : une base commune légère par famille (`EnemyBase`, `BossBase` qui en hérite, `HeroBase`), des **composants** pour les pièces réutilisables (santé, attaque par phases, kit du héros) et les valeurs dans les données (ADR-0001).

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Godot 4.7 (GDScript) |
| **Domain** | Core |
| **Layer** | Core |
| **Knowledge Risk** | LOW (héritage de scripts et nœuds enfants stables) |
| **References Consulted** | `docs/engine-reference/godot/current-best-practices.md` |
| **Post-Cutoff APIs Used** | Aucune |
| **Verification Required** | Aucune |

> **Note**: Godot 4.7 est postérieur à la date de connaissance du modèle (VERSION.md) : toute API citée doit être
> vérifiée dans la documentation 4.7 avant implémentation.

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-0001, ADR-0002 |
| **Enables** | ADR-0004 |
| **Blocks** | Épopées IA ennemie, Boss, Héros |
| **Ordering Note** | Rétro-documentation : le code actuel existe déjà ; les écarts sont listés dans Migration Plan. |

## Context

### Problem Statement
Le GDD IA ennemie prévoit 4 types + Élites à affixes, Boss réutilise le squelette, Héros prévoit 6 rôles avec un kit à 4 pièces.

### Current State
`enemy_base.gd` (héritage, `_setup()` / `_think()`) fonctionne pour 2 types ; `player.gd` (~676 lignes) mélange contrôleur, combat, kit, stats, objets et XP.

### Constraints
- Débutant solo : structure simple et prévisible
- Ajout fréquent de nouveaux types d'ennemis et de héros

### Requirements
- Ajouter un ennemi = une scène + un script court + une entrée de données
- Les affixes d'Élite et les objets modifient le comportement sans toucher aux types

## Decision

Ennemis : `EnemyBase` (vie, recul, états communs, ciblage, mort) avec `_choose_attack()` et `_move()` à surcharger ; les attaques sont des ressources `EnemyAttack` (préparation, active, récupération, zone, dégâts, type) jouées par un composant `AttackRunner` commun à tous. Affixes d'Élite = composants ajoutés à l'apparition. Boss : `BossBase extends EnemyBase` + phases. Héros : `HeroBase` = Contrôleur + composants `Health`, `Stats`, `AttackComponent`, `SkillComponent`, `UltimateComponent`, `PassiveComponent` configurés par `heroes/<id>.json`. `player.gd` est découpé selon ces composants.

### Architecture Diagram
```
EnemyBase ─┬─ Rouillard / Cracheur / Bastion / Pétard
           ├─ BossBase ─ Contremaître / Mère-Crachat / Grand Recycleur
           └─ [composants] AttackRunner, Health, Affix*
HeroBase = Controller + Health + Stats + Attack/Skill/Ultimate/PassiveComponent
```

### Key Interfaces
`EnemyAttack` (Resource), `AttackRunner.start(attack)`, signaux `phase_changed(state, tick)`, `died(entity, killer)` ; composants de kit avec `can_use()`, `use()`.

### Implementation Guidelines
- Un type d'ennemi ne doit pas réimplémenter la vie, le recul ou la mort (must never)
- Toute attaque doit passer par `AttackRunner` et ses phases (must)
- Les valeurs viennent des données (ADR-0001) (must)
- Profondeur d'héritage maximale : 2 niveaux sous la base (must)

## Alternatives Considered

### Alternative 1: Héritage profond
- **Description**: Une classe par variation (EliteRouillard, FastRouillard…)
- **Pros**: Familier
- **Cons**: Explosion combinatoire avec les affixes
- **Estimated Effort**: Plus élevé
- **Rejection Reason**: Les affixes se combinent mieux en composants

### Alternative 2: Tout en composants (ECS)
- **Description**: Aucune base, seulement des composants
- **Pros**: Très flexible
- **Cons**: Plus abstrait pour un débutant, beaucoup de câblage
- **Estimated Effort**: Plus élevé
- **Rejection Reason**: Trop complexe pour le besoin

## Consequences

### Positive
- Nouveaux types rapides
- Affixes et objets combinables
- `player.gd` devient lisible

### Negative
- Refactor de `player.gd` en composants

### Neutral
- Les scènes existantes gardent leurs nœuds visuels

## Risks
- Composants qui se parlent trop → passer par les signaux de la base (ADR-0002)

## GDD Requirements Addressed

| GDD System | Requirement | How This ADR Addresses It |
|------------|-------------|--------------------------|
| ia-ennemie.md | Base commune, 4 types, Élites à affixes | EnemyBase + composants d'affixes |
| boss-scriptes.md | Boss réutilise le squelette de l'IA | BossBase extends EnemyBase |
| heros-et-competences.md | Kit à 4 pièces, héros configurés par données | HeroBase + composants de kit |

## Performance Implications
- **CPU** : comparable à l'existant.
- **Memory** : quelques nœuds de plus par entité (négligeable à 60 ennemis).
- **Network** : aucun impact direct.

## Migration Plan
1. Extraire `AttackRunner` et `EnemyAttack` des scripts Rouillard/Cracheur. 2. Découper `player.gd` (contrôleur, santé, kit). 3. Ajouter Bastion et Pétard avec la nouvelle structure.

**Rollback plan** : le découpage se fait composant par composant, chaque étape testée.

## Validation Criteria
Ajouter le Pétard ne nécessite que sa scène, un script < 80 lignes et son entrée JSON ; les tests des GDD IA et Héros passent.

## Related
- ADR-0001
- ADR-0002
- ADR-0004
