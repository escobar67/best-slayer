---
status: draft
date: 2026-11-08
source: docs vision-du-jeu / gdd-best-slayer-v0 §3, design/gdd/vagues-et-apparitions.md
verified-by: —
---

# Arène procédurale (16)

> **Status**: Draft — conçu en session autonome le 2026-11-08, à valider par Juan David
> **Author**: Juan David + Claude (rôle : level-designer)
> **Palier**: Vertical Slice (génération simple) ; Alpha (seed partageable complète, PVP)
> **Implements Pillar**: Pilier 5 — Rejouabilité ; Pilier 2 — hasard maîtrisable (seed)

## Summary
La forme de l'arène, les obstacles, les emplacements de coffres, de points d'intérêt et de couloirs sont **générés à partir de la graine** de la partie (flux `arena`). Même graine ⇒ même arène. La génération est **déterministe, rapide (< 200 ms) et validée** : l'arène produite est toujours jouable (connexe, sans zone morte).

## Overview
Remplace l'arène carrée fixe (60 × 60 m) par une arène de taille voisine dont le **plan** est tiré dans une famille de gabarits (anneau, croix, deux salles reliées, arène ouverte avec piliers). Le générateur travaille sur une **grille logique 2 m** : cases `sol`, `mur`, `obstacle`, puis place les marqueurs (apparition des héros, anneau d'apparition d'ennemis, coffres, points d'intérêt). Un **validateur** rejette et retire une graine dérivée (jusqu'à 8 tentatives) si les règles échouent.

## Player Fantasy
**« Je ne connais pas cette arène, mais je la lis vite. »** Chaque partie a une géographie neuve et un couloir « à moi » à exploiter.

## Detailed Design

### Core Rules
1. **Entrée** : `arena_seed = derive(master, "arena")` (ADR-0007). Aucun autre générateur aléatoire.
2. **Gabarit** : tirage pondéré d'un gabarit ; paramètres (taille, rayon de piliers, largeur de couloirs) tirés dans leurs bornes.
3. **Zone de jeu** : surface jouable entre 1 400 et 2 400 m² ; arène inscrite dans 70 × 70 m maximum (budget perf, ADR-0012).
   **Arènes fixes** (dessinées à la main, sans graine : la Cour des Astres Morts, Le Radôme 12, La Fonderie) : jusqu'à 3 000 m² pour
   jouer à 4 en coop sans se gêner (demande de Juan David du 2026-11-24 ; la Cour fait déjà 2 916 m²), mêmes règles
   4b à 4e et 7. Le Radôme 12 : piste ronde de 60 m, `assets/data/arena_radome.json`, scène de test
   `src/levels/radome/radome_test.tscn`. La Fonderie (jouable depuis le 2026-12-03) : cour carrée de 48 m, deux socles bas,
   `assets/data/arena_fonderie.json`, scène de test `src/levels/fonderie/fonderie_test.tscn`, scène de partie
   `src/levels/fonderie/fonderie_arena.tscn`.
4. **Règles de validité** : (a) toutes les cases sol sont dans **un seul composant connexe** ; (b) largeur de passage ≥ 3 m (le héros + un Tank passent) ; (c) aucun cul-de-sac profond > 6 m sans objet ; (d) au moins 12 points d'apparition d'ennemis valides en anneau 9–22 m du centre ; (e) aucune case d'obstacle à moins de 1,5 m du point d'apparition du héros.
5. **Marqueurs** : héros (1 à 4 selon coop, symétriques si PVP), coffres (2 à 5), points d'intérêt (2 à 4 pour les événements, 15), couloirs de repli, zones de danger décoratives (sans dégâts en VS).
6. **Compatibilité IA** : un graphe de navigation est produit en même temps (cellules + voisinages) ; l'IA ennemie lit ce graphe plutôt que de raycaster.
7. **Visibilité** : les obstacles hauts ne cachent pas plus de 25 % du sol vu d'une caméra à la 3e personne (hauteur max 2,5 m, ou transparents hors axe).
8. **Seed partageable** (Alpha) : le code `BS-…` contient la graine maître ; l'arène, les mutateurs, les événements en découlent. Une version du générateur est ajoutée au code (`gen_version`) pour refuser les graines d'un autre générateur.

### States and Transitions
`Graine` → `Génération` (écran de chargement) → `Validation` (ok / retirage) → `Instanciation` (scènes, collisions, navigation) → `Jeu`. En PVP, les deux équipes reçoivent la même arène avec symétrie miroir.

### Interactions with Other Systems
Hasard (2) : flux `arena`. Vagues (11) : anneau d'apparition = cases valides. IA ennemie (10) : graphe de navigation. Événements (15) : emplacements. Gestion de partie (9) : instanciation au départ. Réseau (Alpha) : graine et `gen_version` diffusées. Performance (ADR-0012).

## Formulas
**F1 — Surface jouable** : `A = Σ cases sol × 4 m²` ∈ [1 400 ; 2 400].
**F2 — Connexité** : BFS 4-voisins depuis le point d'apparition ; `cases atteintes / cases sol = 1`.
**F3 — Largeur de passage** : distance au mur le plus proche ≥ 1,5 m sur le squelette (transformée de distance).
**F4 — Retirage** : `seed_k = derive(arena_seed, "retry:" + k)` pour `k ≤ 8`.

## Edge Cases
- 8 échecs : gabarit de secours « arène ouverte » (toujours valide) ; la partie est marquée `fallback` dans l'historique.
- Taille réduite pour la tranche rapide : surface × 0,6.
- Reprise après suspension : la graine suffit à régénérer ; le `gen_version` doit correspondre sinon la partie suspendue est refusée (comme `content_hash`).
- Coop : points d'apparition héros espacés ≥ 2 m.

## Dependencies
**Amont** : Hasard (2), Données (1), Gestion de partie (9). **Aval** : Vagues (11), IA (10), Événements (15), Réseau.
Chaque carte déclare ses **portes de vague** (`gate_points`, Vagues & apparitions R9b, 2026-12-02) : au bord de la piste, sur
sol plat, à ≥ 22 m du centre ; une nouvelle arène en déclare au moins 5.

## Tuning Knobs
Familles de gabarits, bornes de surface, largeur de passage, nombre de coffres/POI, `retries` — `assets/data/arena_gen.json`.

## Visual/Audio Requirements
Kit de modules (sol, murs, piliers) à l'échelle de 2 m ; ambiances par gabarit (direction artistique, hors périmètre MVP technique).

## Game Feel
Lisibilité d'abord : jamais d'obstacle qui piège la caméra ; les passages étroits restent rares et mémorables.

## UI Requirements
Écran de chargement affichant le code de graine ; minicarte (VS ou Alpha, à décider).

## Cross-References
`design/gdd/vagues-et-apparitions.md` (F6 anneau), `design/gdd/hasard-a-graine.md`, `docs/architecture/adr-0012-budget-de-performance.md`.

## Acceptance Criteria
| ID | Critère | Preuve |
|---|---|---|
| CA-01 | Même graine ⇒ même grille et mêmes marqueurs (hachage de la grille identique). | Logique |
| CA-02 | 1 000 graines : toutes valides (connexité, largeur, apparitions) ou retirées/secours. | Logique (batch) |
| CA-03 | Génération < 200 ms sur la machine cible. | Performance |
| CA-04 | `gen_version` différent ⇒ graine refusée avec motif. | Logique |
| CA-05 | Aucune case d'obstacle sur un point d'apparition héros. | Logique |

## Implémentation (2026-11-14, tâche de nuit, à valider par Juan David)
> **Écart avec ce GDD, signalé** : ce qui suit est une **première étape** et non le générateur à gabarits décrit plus
> haut. Le plan de l'arène reste le carré de 60 × 60 m ; seul le **relief** est tiré de la graine.
- `src/levels/arena/arena_layout.gd` (logique pure) : graine du relief = `derive(master, "arena")` (ADR-0007, sans
  consommer le flux partagé) ; 2–3 estrades à degrés, 1–2 bassins peu profonds, 2 socles drapés face à face, 2–4 fûts
  de colonnes brisées ; deux terrasses fixes (est, ouest). Même graine ⇒ même disposition (CA-01, testé).
- Règles appliquées : centre plat et dégagé sur 12 m de rayon ; passages ≥ 3 m entre éléments (règle 4 b) ; pentes
  ≤ 30° (estrades, terrasses et bords de bassin se gravissent à pied par le héros et les ennemis) ; obstacles à flanc
  droit ≤ 1,1 m (sautables, longés par les ennemis) ; ≥ 12 points d'apparition libres dans l'anneau 9–22 m (règle 4 d).
- Apparitions : seulement sur un sol plat au niveau de la cour (ni bassin, ni pente) — `arena_waves.json` >
  `spawn_ground_*`. Réglages du relief : `assets/data/arena_layout.json`.
- Non fait : gabarits (anneau, croix, deux salles), validateur de connexité et retirage, `gen_version`, graphe de
  navigation, coffres et points d'intérêt placés par le générateur.

## Open Questions
1. Minicarte en VS ou en Alpha ?
2. Arène unique par partie, ou transformations en cours de partie (murs qui s'ouvrent après un boss) ?
3. Biome unique (v1) : combien de familles de décor faut-il avant de lancer la direction artistique ?
4. PVP : symétrie miroir ou rotation à 180° ?
