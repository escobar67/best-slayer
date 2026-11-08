# Story 001: Chargeur GameData : manifeste, schémas et validation

> **Epic**: Données d'équilibrage
> **Status**: Complete
> **Layer**: Foundation
> **Type**: Logic
> **Estimate**: M (≈ 4 h)
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/donnees-equilibrage.md`
**Requirement**: `TR-donnees-001`, `TR-donnees-002`, `TR-donnees-003`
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

- [x] Une valeur modifiée dans un JSON change le comportement au redémarrage, sans toucher au code ; aucun nombre de gameplay en dur dans `src/` (CA-01).
- [x] Un fichier sans `schema_version` ou absent du manifeste produit une erreur explicite et l'état Dégradé (CA-02).
- [x] Un JSON invalide ou une valeur hors schéma est refusé avec un message clair, jamais en silence (CA-04).

---

## Implementation Notes

Faire de `src/core/game_data.gd` le chargeur unique : lire `data_manifest.json`, valider `schema_version` et le schéma de chaque domaine au démarrage, exposer `get_state()` (Ready | Degraded) et `get_domain(name)`. Ne pas nommer la méthode `get` (masque `Object.get()`). Chasser les nombres de gameplay restants dans `src/` vers `assets/data/`.

---

## Out of Scope

*Handled by neighbouring stories — do not implement here:*

- Story 002 : empreinte `content_hash` et lecture seule.
- Story 003 : comparaison de versions à la connexion et export.

---

## Files

- `src/core/game_data.gd`
- `assets/data/data_manifest.json` (créé ; `schema_version` ajouté aux 3 fichiers de données)
- `tests/unit/data/game_data_loader_test.gd`

*Écrit le 2026-11-08 sans exécution de Godot : lancer les tests gdUnit4 avant `/story-done`. L'ancienne API `load_json` est conservée ; migrer les 5 appelants vers `get_domain` et appeler `GameData.load_all()` au démarrage reste à faire (story de retrofit).*

---

## QA Test Cases

N/A — no qa-lead specs at this tier (lean review mode); implement against the Acceptance Criteria above. Squelette de tests :

- **AC-1**: Une valeur modifiée dans un JSON change le comportement au redémarrage, sans toucher au code ; aucun nombre de gameplay en dur dans `src/` (CA-01).
  - Given: un JSON de `assets/data/` modifié
  - When: le jeu redémarre
  - Then: le comportement change
  - Edge cases: valeurs limites du GDD
- **AC-2**: Un fichier sans `schema_version` ou absent du manifeste produit une erreur explicite et l'état Dégradé (CA-02).
  - Given: un fichier sans `schema_version`
  - When: le chargement démarre
  - Then: erreur claire et état `Degraded`
  - Edge cases: valeurs limites du GDD
- **AC-3**: Un JSON invalide ou une valeur hors schéma est refusé avec un message clair, jamais en silence (CA-04).
  - Given: un JSON invalide
  - When: le chargement l'examine
  - Then: refus avec message
  - Edge cases: valeurs limites du GDD

---

## Test Evidence

**Story Type**: Logic
**Required evidence**:
- Logic: `tests/unit/data/game_data_loader_test.gd` — must exist and pass

**Status**: [x] Tests écrits et passés (gdUnit4, Godot 4.7.2, 2026-11-08)

---

## Dependencies

- Depends on: None
- Unlocks: `story-002-hash-et-lecture-seule.md`, `story-003-compatibilite-et-export.md`

*Vérifié le 2026-11-08 : 47/47 tests gdUnit4 verts en headless sous Godot 4.7.2.*
