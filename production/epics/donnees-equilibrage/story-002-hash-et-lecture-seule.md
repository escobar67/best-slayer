# Story 002: Empreinte de contenu et données en lecture seule

> **Epic**: Données d'équilibrage
> **Status**: Complete
> **Layer**: Foundation
> **Type**: Logic
> **Estimate**: S (≈ 2 h)
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/donnees-equilibrage.md`
**Requirement**: `TR-donnees-002`, `TR-donnees-004`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0001: Données d'équilibrage en JSON
**ADR Decision Summary**: Fichiers JSON dans `assets/data/` avec `schema_version`, manifeste `data_manifest.json` (`data_version`, `content_hash`), chargés par le service unique `GameData` en lecture seule.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW
**Engine Notes**: Vérifier que les `.json` sont inclus dans le filtre d'export.

**Control Manifest Rules (this layer)**:
- Required: Toute valeur d'équilibrage vit dans `assets/data/` ; lire par `GameData.get_domain(name)` (lecture seule)
- Forbidden: Modifier un dictionnaire renvoyé par `GameData`
- Guardrail: GameData : chargement < 50 ms et < 2 Mo

---

## Acceptance Criteria

*From GDD `design/gdd/donnees-equilibrage.md`, scoped to this story:*

- [x] Deux copies identiques donnent le même `content_hash` ; une seule valeur différente en donne un autre (CA-03).
- [x] Un dictionnaire renvoyé par `get_domain` ne peut pas être modifié : le test de lecture seule échoue si c'est possible (CA-05).

---

## Implementation Notes

Calculer `content_hash` avec `HashingContext` (SHA-256) sur les fichiers triés par chemin. Renvoyer des dictionnaires en lecture seule (`make_read_only()`) ou des copies profondes (`duplicate_deep()`, Godot 4.5+).

---

## Out of Scope

*Handled by neighbouring stories — do not implement here:*

- Story 003 : refus de connexion.

---

## Files

- `src/core/game_data.gd`
- `tests/unit/data/game_data_hash_test.gd`

---

## QA Test Cases

N/A — no qa-lead specs at this tier (lean review mode); implement against the Acceptance Criteria above. Squelette de tests :

- **AC-1**: Deux copies identiques donnent le même `content_hash` ; une seule valeur différente en donne un autre (CA-03).
  - Given: deux jeux de données identiques puis un modifié
  - When: `content_hash` est calculé
  - Then: égal puis différent
  - Edge cases: valeurs limites du GDD
- **AC-2**: Un dictionnaire renvoyé par `get_domain` ne peut pas être modifié : le test de lecture seule échoue si c'est possible (CA-05).
  - Given: un dictionnaire de `get_domain`
  - When: un système tente de le modifier
  - Then: la modification n'atteint pas les données (copie profonde ou lecture seule)
  - Edge cases: valeurs limites du GDD

---

## Test Evidence

**Story Type**: Logic
**Required evidence**:
- Logic: `tests/unit/data/game_data_hash_test.gd` — must exist and pass

**Status**: [x] Tests écrits et passés (gdUnit4, Godot 4.7.2, 2026-11-08)

---

## Dependencies

- Depends on: `story-001-chargeur-et-validation.md`
- Unlocks: `story-003-compatibilite-et-export.md`

*Vérifié le 2026-11-08 : 47/47 tests gdUnit4 verts en headless sous Godot 4.7.2.*
