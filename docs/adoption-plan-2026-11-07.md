# Adoption Plan

> **Generated**: 2026-11-07
> **Project phase**: Concept (configuré) — prototype jouable adopté comme base du jeu
> **Engine**: Godot 4.7 (installé : 4.7.2), GDScript
> **Template version**: v1.0+ (framework 1.2.0)

Work through these steps in order. Check off each item as you complete it.
Re-run `/adopt` anytime to check remaining gaps.

---

## Step 1: Fix Blocking Gaps

Aucun écart bloquant : aucun GDD, ADR, index des systèmes ou story mal formé.

---

## Step 2: Fix High-Priority Gaps

### 2.1 Concept du jeu absent du dépôt
**Problème** : la vision et le GDD v0 vivent dans le projet Claude « Jeux Vidéos - Rogue Like »
(`vision-du-jeu.md`, `gdd-best-slayer-v0.md`) et dans `PROTOTYPE.md`, pas dans `design/gdd/game-concept.md`.
**Correctif** : `/reverse-document design src` — rédige le concept à partir du code, en reprenant les décisions des docs existants.
**Temps** : 1 session
- [x] `design/gdd/game-concept.md` créé et validé (2026-11-07)

### 2.2 Systèmes codés sans index ni GDD
**Problème** : 6 systèmes existent dans `src/` (déplacement/combat, IA ennemie, vagues, objets/XP/progression, interface, effets) sans `design/gdd/systems-index.md` ni GDD — `/create-stories` n'a rien à lire.
**Correctif** : `/map-systems`, puis `/design-system retrofit design/gdd/[système].md` pour chacun.
**Temps** : 1 session (index) + ~1 session par GDD
- [x] `design/gdd/systems-index.md` créé (2026-11-07)
- [x] GDD combat & déplacement
- [x] GDD IA ennemie
- [x] GDD vagues
- [x] GDD objets, XP & progression
- [x] GDD interface (HUD, montée de niveau)
- [x] GDD effets & feedback (« juice »)

### 2.3 Décisions techniques non documentées
**Problème** : aucune ADR. Décisions déjà prises dans le code : données d'équilibrage en JSON (`assets/data/`), communication par signaux, héritage `enemy_base.gd`, détection des coups par distance/angle (sans Area3D), hit-stop via `Engine.time_scale`.
**Correctif** : `/architecture-decision retrofit` pour chacune (ou `/reverse-document architecture src`).
**Temps** : 30 min par ADR
- [x] ADR données JSON (ADR-0001, Proposed)
- [x] ADR signaux / couplage (ADR-0002, Proposed)
- [x] ADR hiérarchie des ennemis (ADR-0003, Proposed)
- [x] ADR détection des coups (ADR-0004, Proposed)
- [x] ADR hit-stop et feedback (ADR-0005, Proposed) — + ADR-0006 réseau, ADR-0007 hasard

---

## Step 3: Bootstrap Infrastructure

### 3a. Register existing requirements (creates tr-registry.yaml)
Run `/architecture-review` — bootstraps the TR registry (actuellement vide) from the GDDs and ADRs above.
**Time**: 1 session
- [ ] tr-registry.yaml rempli

### 3b. Create control manifest
Run `/create-control-manifest`
**Time**: 30 min
- [ ] docs/architecture/control-manifest.md created

### 3c. Create sprint tracking file
Run `/sprint-plan update`
**Time**: 5 min
- [ ] production/sprint-status.yaml created

### 3d. Set authoritative project stage
À Concept il n'y a pas de gate à franchir (étape par défaut). Après 2.1 et 2.2 : `/gate-check` vers Systems Design.
**Time**: 5 min
- [ ] `project.stage` mis à jour par `/gate-check`

---

## Step 4: Medium-Priority Gaps

### 4.1 Tests absents
**Problème** : pas de dossier `tests/` ; `commands.test` vise gdUnit4, non installé (`project-coherence.sh` : DIFFERS).
**Correctif** : `/test-setup` (installe gdUnit4, `tests/unit/`, `tests/integration/`).
**Temps** : 30 min
- [x] gdUnit4 6.2.2 installé, 5 premiers tests verts (2026-11-08)

### 4.2 Bible artistique absente
**Problème** : la DA est définie (3D stylisée peinte, dark fantasy + sci-fi + post-apo, tendance LoL, ton sérieux et sarcastique) mais pas dans `design/art/art-bible.md`.
**Correctif** : `/art-bible`
**Temps** : 1 session
- [x] `design/art/art-bible.md` créé (2026-11-08, brouillon à valider)

### 4.3 Matrice de traçabilité
**Correctif** : générée par `/architecture-review` (après 3a).
- [ ] `docs/architecture/requirements-traceability.md`

### 4.4 Suivi de production
**Correctif** : `/create-epics` → `/create-stories` → `/sprint-plan` (après les GDD).
- [ ] premier sprint planifié

---

## Step 5: Optional Improvements

### 5.1 `PROTOTYPE.md` à la racine
Le code est adopté comme base du jeu : une fois 2.1 fait, fondre son contenu (hypothèse, contrôles, réglages `assets/data/`) dans le concept, puis le retirer.
**Time**: 5 min
- [ ] fait

### 5.2 Scène vide `main.tscn`
Scène d'origine inutilisée (la scène principale est `src/levels/arena/arena.tscn`). À supprimer.
**Time**: 5 min
- [ ] fait

### 5.3 Preset d'export
`commands.build` est `[TO BE CONFIGURED]` : créer un preset « Windows Desktop » dans Godot (Projet > Exporter), puis `/settings commands.build=...`.
**Time**: 15 min
- [ ] fait

---

## What to Expect from Existing Stories

Aucune story existante pour l'instant.

---

## Re-run

Run `/adopt` again after completing Step 3 to verify all blocking and high gaps
are resolved. The new run will reflect the current state of the project.
