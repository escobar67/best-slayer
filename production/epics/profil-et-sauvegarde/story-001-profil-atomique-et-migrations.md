# Story 001: Profil — création, écriture atomique, secours, migrations et lecture seule

> **Epic**: Profil & sauvegarde
> **Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — tests/unit/profile/profile_v2_test.gd, profile_save_test.gd, profile_lock_and_config_test.gd
> **Layer**: Core
> **Type**: Logic
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/profil-et-sauvegarde.md` (Core Rules 1, 3, 5, 6, 7 ; F1, F2 ; Edge Cases disque plein, deux instances, profil plus récent)
**Requirement**: `TR-profil-001`, `TR-profil-002`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0009
**ADR Decision Summary**: `profile.json` à écriture atomique (`.tmp` → relecture → rotation `.bak1..3` → renommage), lecture
`profile.json` puis `.bak1..3`, copie `profile.corrupt-<date>.json` si tout est abîmé, migrations `vN→vN+1` en chaîne,
schéma plus récent = lecture seule.
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW — FileAccess / DirAccess / JSON / Crypto. À vérifier sur le PC cible (ADR-0009) :
`DirAccess.rename` remplace-t-il une cible existante sous Windows ? (le code actuel renomme toujours vers un nom libéré).

**Control Manifest Rules (Core)** : jamais d'écriture à chaque image ; jamais écraser un profil de schéma plus récent ;
aucune puissance dans le profil.

---

## Acceptance Criteria

- [x] CA-01 — Sans fichier, `load_profile()` crée un profil avec `profile_id` (UUID v4 texte), `schema_version` courant, stats à 0.
- [x] CA-02 — Après 4 écritures, `profile.json` + `.bak1..3` existent ; `.bak3` correspond à la 1ʳᵉ écriture (compteur `save_count`).
- [x] CA-03 — `profile.json` tronqué → `.bak1` chargé ; tous abîmés → `profile.corrupt-*.json` créé, profil neuf, signal `load_notice(message)` émis avec un texte non technique.
- [x] CA-04 — Un profil v1 passe par les migrations en chaîne jusqu'au schéma courant sans perte de donnée connue ; un profil d'un schéma plus récent est ouvert en lecture seule et n'est jamais réécrit (octets identiques après `save()`).
- [x] CA-13 — Une écriture qui échoue (dossier inaccessible) laisse l'ancien profil intact et émet `save_failed(reason)`.
- [x] Un verrou `profile.lock` : une seconde instance ouvre le profil en lecture seule.
- [x] `backup_count` et `history_size` viennent de `assets/data/progression.json` (bloc `profile`), avec valeurs par défaut 3 et 20.
- [x] API ADR : `save(reason)`, `unlock(id)`, `is_unlocked(id)` ; aucune clé de puissance (objets, niveau, bonus) dans `profile.json`.

---

## Implementation Notes

- Le prototype `src/core/profile_service.gd` couvre déjà l'écriture atomique, la rotation et la lecture robuste : le
  compléter, ne pas le réécrire.
- Ajouter `const MIGRATIONS := {1: "_migrate_v1_to_v2", …}` et `SCHEMA_VERSION := 2` : la v2 ajoute `stats.damage_dealt`,
  `data_version`, et `mode` / `data_version` dans chaque entrée d'historique (F3). Une migration = une fonction pure
  testable.
- F1 : la somme de contrôle actuelle hache `JSON.stringify(data, "", true)` (clés triées) — garder ce format canonique.
- Le chemin de base (`dir`) est injecté : les tests utilisent `user://test_profile_<uuid>/` puis le nettoient.

---

## Files

- src/core/profile_service.gd (modifié)
- assets/data/progression.json (bloc `profile`)
- tests/unit/profile/profile_create_test.gd, profile_backup_rotation_test.gd, profile_recovery_test.gd,
  profile_migration_test.gd, profile_save_failure_test.gd (nouveaux)
- tests/unit/profile/profile_save_test.gd (modifié : dossier de test unique par test)

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — `tests/unit/profile/` (31 cas)

---

## Completion Notes

- Vérification 2026-11-12 de chaque critère contre `src/core/profile_service.gd` (livré le 2026-11-11, commit d54ddfc).
- Deux écarts corrigés :
  - CA-01 : `profile_id` était 8 octets hexadécimaux, pas un UUID v4 → `ProfileService.uuid_v4()` (format 8-4-4-4-12,
    bits de version 4 et de variante).
  - Verrou : sous Linux, `OS.is_process_running()` de Godot 4.7 ne voit que les processus **enfants** — une seconde
    instance n'était donc jamais détectée. Nouvelle `pid_alive(pid)` : lit `/proc/<pid>` quand `/proc` existe, sinon
    `OS.is_process_running` (Windows). Test de régression vu en échec avant correction.
- Nouveaux tests : `tests/unit/profile/profile_lock_and_config_test.gd` (UUID v4, verrou tenu / verrou périmé /
  libération, `backup_count` et `history_size` lus dans `progression.json`, plafond d'historique).
- Les fichiers de test listés dans « Files » (profile_create_test…) ont été regroupés dans `profile_v2_test.gd` et
  `profile_lock_and_config_test.gd`.
- À vérifier sur le PC Windows : un second lancement du jeu doit afficher « profil en lecture seule ».

---

## Dependencies

- Depends on: —
- Unlocks: story-002, story-003, story-004
