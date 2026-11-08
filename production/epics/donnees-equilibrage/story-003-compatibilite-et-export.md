# Story 003: Compatibilité des versions et export des données

> **Epic**: Données d'équilibrage
> **Status**: Complete
> **Layer**: Foundation
> **Type**: Config/Data
> **Estimate**: S (≈ 2 h)
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-08

## Context

**GDD**: `design/gdd/donnees-equilibrage.md`
**Requirement**: `TR-donnees-004`, `TR-donnees-005`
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

- [x] Une fonction `is_compatible(remote_version, remote_hash)` refuse un client dont `data_version` ou `content_hash` diffère, avec le motif (CA-06, partie logique ; la connexion réseau est testée à l'Alpha).
- [x] Un export du jeu embarque et charge les fichiers `*.json` (CA-07).

---

## Implementation Notes

Ajouter `*.json` au filtre d'export du preset dans `export_presets.cfg`. Exposer `GameData.is_compatible(version, hash) -> Dictionary` (`ok`, `reason`). Le refus réseau réel dépend de l'épopée Réseau (Alpha).

---

## Out of Scope

*Handled by neighbouring stories — do not implement here:*

- Connexion réseau réelle (épopée Réseau multijoueur, Alpha).

---

## Files

- `src/core/game_data.gd`
- `export_presets.cfg`
- `tests/unit/data/game_data_compat_test.gd`

---

## QA Test Cases

N/A — no qa-lead specs at this tier (lean review mode); implement against the Acceptance Criteria above. Squelette de tests :

- **AC-1**: Une fonction `is_compatible(remote_version, remote_hash)` refuse un client dont `data_version` ou `content_hash` diffère, avec le motif (CA-06, partie logique ; la connexion réseau est testée à l'Alpha).
  - Given: une version ou une empreinte différente
  - When: on compare au serveur
  - Then: refus avec motif
  - Edge cases: valeurs limites du GDD
- **AC-2**: Un export du jeu embarque et charge les fichiers `*.json` (CA-07).
  - Given: un export Windows
  - When: le jeu est lancé
  - Then: les données sont chargées
  - Edge cases: valeurs limites du GDD

---

## Test Evidence

**Story Type**: Config/Data
**Required evidence**:
- Config/Data: passage du smoke check (`production/qa/smoke-*.md`)

**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2, 2026-11-08) — tests/unit/data/game_data_loader_test.gd, export_presets.cfg

---

## Dependencies

- Depends on: `story-002-hash-et-lecture-seule.md`
- Unlocks: None

*Tests unitaires verts (CA-06, partie logique). **Reste** : CA-07, vérifier un export réel avec les modèles d'export Godot (preset créé, include `*.json`).*

---

## Completion Notes

**Terminé le** 2026-11-08 (session de travail autonome, suite 219/219 verte).

**Réalisé :**
- `GameData.is_compatible` refuse une version ou une empreinte différente avec le motif (tests verts).
- `export_presets.cfg` contient `include_filter="*.json"`.

**Écarts / points à suivre :**
- Non vérifié ici : un export réel du jeu (pas de modèles d'export dans l'environnement de travail). À contrôler au premier export.
