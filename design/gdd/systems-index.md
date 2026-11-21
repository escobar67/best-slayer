# Systems Index: Best Slayer

> **Status**: Approved
> **Created**: 2026-11-07
> **Last Updated**: 2026-11-07
> **Source Concept**: design/gdd/game-concept.md

---

## Overview

Best Slayer est un rogue-like d'action 3D en 3e personne, « facile à prendre en main, difficile à maîtriser »,
joué en solo/PVE puis en coop et en PVP par équipes. Sa mécanique repose sur une boucle de 30 secondes
(lire un télégraphe → esquiver ou interrompre → frapper → ramasser l'XP) emboîtée dans une boucle de partie
(vagues → niveaux → choix d'objets → build), au service de quatre piliers : facile/difficile à maîtriser,
hasard maîtrisable, chaque coup doit se sentir, le skill décide. Le jeu a donc besoin de fondations solides
pour les données, le hasard et le contrôle du héros ; d'un cœur combat + stats + objets (les deux goulots
d'étranglement) ; puis de couches de contenu (ennemis, boss, mutateurs, événements, arène) et de présentation
(feedback, HUD, audio).

**Décision structurante (2026-11-07)** : le multijoueur est l'accroche du jeu ; il reste en Alpha pour
l'implémentation, mais **l'architecture réseau est préparée dès le MVP**. Chaque GDD Core et Feature doit
prévoir N joueurs et préciser qui fait autorité sur son état (serveur ou client).

**Déjà codé dans la tranche verticale (sans GDD)** : Données (1), Contrôleur (3), Combat (5), Gestion de partie
(6, partiel), XP (7), Objets (8), Héros n°1 – le Fantassin Rouillé et sa Lame boomerang (9), IA ennemie (10),
Vagues (11), Feedback (24), HUD (25), Écran d'amélioration solo (26). Leurs GDD seront écrits en mode
`retrofit` à partir du code.

Rationale par couche :
- **Fondation** — Données (1) rend l'équilibrage modifiable sans code ; Hasard à graine (2) rend possibles la
  seed partageable et la synchronisation réseau ; Contrôleur (3) porte la sensation de base (pilier 1).
- **Core** — Stats & modificateurs (4) est le propriétaire unique de tout calcul de stat, pour que objets, XP,
  mutateurs, comeback, artisanat et méta n'écrivent pas chacun dans le héros ; Combat (5) définit une interface
  de dégâts commune à tous (joueurs, ennemis, boss, structures PVP) ; Objets (8) sépare le tirage/rareté des
  effets, qui réagissent à des événements (coup porté, kill, dash).
- **Feature** — le contenu qui crée la rejouabilité (pilier 2) et la profondeur (pilier 1).
- **Présentation** — ce que le joueur sent (pilier 3).

---

## Systems Enumeration

| # | System Name | Category | Priority | Status | Design Doc | Depends On |
|---|-------------|----------|----------|--------|------------|------------|
| 1 | Données d'équilibrage | Core | MVP | Approved | design/gdd/donnees-equilibrage.md | — |
| 2 | Hasard à graine (RNG) | Core | MVP | Approved | design/gdd/hasard-a-graine.md | — |
| 3 | Contrôleur du héros | Core | MVP | Approved | design/gdd/controleur-du-heros.md | — |
| 4 | Stats & modificateurs | Core | MVP | Approved | design/gdd/stats-et-modificateurs.md | Données d'équilibrage |
| 5 | Combat & dégâts | Gameplay | MVP | Approved | design/gdd/combat-et-degats.md | Contrôleur du héros, Stats & modificateurs |
| 6 | Gestion de partie | Core | MVP | Approved | design/gdd/gestion-de-partie.md | Données d'équilibrage, Hasard à graine (RNG) |
| 7 | XP & niveaux | Progression | MVP | Approved | design/gdd/xp-et-niveaux.md | Combat & dégâts, Stats & modificateurs |
| 8 | Objets & raretés | Economy | MVP | Approved | design/gdd/objets-et-raretes.md | Stats & modificateurs, Combat & dégâts, Hasard à graine (RNG) |
| 9 | Héros & compétences | Gameplay | MVP | Approved | design/gdd/heros-et-competences.md | Contrôleur du héros, Combat & dégâts, Stats & modificateurs |
| 10 | IA ennemie | Gameplay | MVP | Approved | design/gdd/ia-ennemie.md | Combat & dégâts |
| 11 | Vagues & apparitions | Gameplay | MVP | Approved | design/gdd/vagues-et-apparitions.md | Gestion de partie, IA ennemie, Hasard à graine (RNG) |
| 12 | Boss scriptés | Gameplay | MVP | Approved | design/gdd/boss-scriptes.md | IA ennemie, Combat & dégâts, Gestion de partie |
| 13 | Boss adaptatifs | Gameplay | Vertical Slice | Draft | design/gdd/boss-adaptatifs.md | Boss scriptés, Contrôleur du héros, Héros & compétences |
| 14 | Mutateurs de partie | Gameplay | Vertical Slice | Draft | design/gdd/mutateurs-de-partie.md | Gestion de partie, Stats & modificateurs, Hasard à graine (RNG) |
| 15 | Événements aléatoires | Gameplay | Vertical Slice | Draft | design/gdd/evenements-aleatoires.md | Gestion de partie, Objets & raretés, Hasard à graine (RNG) |
| 16 | Arène procédurale | Gameplay | Vertical Slice | Draft | design/gdd/arene-procedurale.md | Gestion de partie, Hasard à graine (RNG) |
| 17 | Comeback | Gameplay | Alpha | Not Started | — | Gestion de partie, Objets & raretés, Stats & modificateurs |
| 18 | Méta-progression | Progression | Vertical Slice | Draft | design/gdd/meta-progression.md | Profil & sauvegarde |
| 19 | Artisanat d'objets | Economy | Vertical Slice | Draft | design/gdd/artisanat-d-objets.md | Objets & raretés, Monnaies & matériaux, Stats & modificateurs |
| 20 | Monnaies & matériaux | Economy | Vertical Slice | Draft | design/gdd/monnaies-et-materiaux.md | Objets & raretés |
| 21 | Profil & sauvegarde | Persistence | MVP | Approved | design/gdd/profil-et-sauvegarde.md | Données d'équilibrage |
| 22 | Réseau multijoueur | Meta | Alpha | In Design (2026-11-21) | design/gdd/multijoueur-pve.md (règles coop) ; technique : design/multijoueur/technique.md, ADR-0015/0016 (Proposed) | Contrôleur du héros, Combat & dégâts, Gestion de partie, Hasard à graine (RNG) |
| 23 | Objectifs PVP | Gameplay | Alpha | In Design (2026-11-21) | design/gdd/multijoueur-pvp.md (mode Débordement proposé) ; plan : design/multijoueur/plan-de-realisation.md | Réseau multijoueur, Gestion de partie, Combat & dégâts |
| 24 | Feedback & juice | UI | MVP | Approved | design/gdd/feedback-et-juice.md | Combat & dégâts |
| 25 | HUD de combat | UI | MVP | Approved | design/gdd/hud-de-combat.md | Combat & dégâts, XP & niveaux, Vagues & apparitions |
| 26 | Écran d'amélioration | UI | MVP | Approved | design/gdd/ecran-d-amelioration.md | Objets & raretés, XP & niveaux |
| 27 | Menus & interface du hub | UI | MVP | Approved | design/gdd/menus-et-hub.md | Gestion de partie, Profil & sauvegarde |
| 28 | Sons & musique | Audio | MVP | Approved | design/gdd/sons-et-musique.md | Combat & dégâts |
| 29 | PNJ du hub | Narrative | Vertical Slice | Draft | design/gdd/pnj-du-hub.md | Méta-progression, Menus & interface du hub |
| 30 | Emotes & trolling | Meta | Alpha | Not Started | — | Réseau multijoueur |
| 31 | Tutoriel & accessibilité | Meta | Vertical Slice | Draft | design/gdd/tutoriel-et-accessibilite.md | Contrôleur du héros, Combat & dégâts, Menus & interface du hub |
| 32 | Sessions & classement | Meta | Alpha | Not Started | — | Réseau multijoueur, Profil & sauvegarde, Gestion de partie |

Notes de périmètre (ajustements PR-SCOPE acceptés le 2026-11-07) :
- **Boss** : scriptés au MVP (12) ; l'apprentissage des habitudes du joueur arrive en tranche verticale (13).
- **Artisanat (19)** : fusion et enchantement en tranche verticale ; forge avancée et **mutation** en Alpha.
- **Arène procédurale (16)** : génération en tranche verticale ; **seed partageable** complète en Alpha.
- **Tutoriel (31)** : tutoriel minimal en tranche verticale ; options d'accessibilité complètes en Full Vision.
- **Héros (9)** : 1 héros au MVP ; les héros supplémentaires sont Full Vision.

---

## Categories

| Category | Description | Typical Systems |
|----------|-------------|-----------------|
| **Core** | Foundation systems everything depends on | Player controller, input, physics, camera, scene management, state machine |
| **Gameplay** | The systems that make the game fun | Combat, AI, stealth, movement abilities, interaction |
| **Progression** | How the player grows over time | XP/leveling, skill trees, unlocks, achievements, reputation |
| **Economy** | Resource creation and consumption | Currency, loot, crafting, shops, item database, drop tables |
| **Persistence** | Save state and continuity | Save/load, settings, cloud sync, profile management |
| **UI** | Player-facing information displays | HUD, menus, inventory screen, dialogue UI, map, notifications |
| **Audio** | Sound and music systems | Music manager, SFX bus, ambient audio, adaptive music, voice |
| **Narrative** | Story and dialogue delivery | Dialogue system, quest tracking, cutscenes, journal, lore entries |
| **Meta** | Systems outside the core game loop | Analytics, tutorials/onboarding, accessibility options, photo mode |

---

## Priority Tiers

| Tier | Definition | Target Milestone | Design Urgency |
|------|------------|------------------|----------------|
| **MVP** | Required for the core loop to function. Without these, you can't test "is this fun?" | First playable prototype | Design FIRST |
| **Vertical Slice** | Required for one complete, polished area. Demonstrates the full experience. | Vertical slice / demo | Design SECOND |
| **Alpha** | All features present in rough form. Complete mechanical scope, placeholder content OK. | Alpha milestone | Design THIRD |
| **Full Vision** | Polish, edge cases, nice-to-haves, and content-complete features. | Beta / Release | Design as needed |

Répartition : **MVP 18** · **Vertical Slice 9** · **Alpha 5** · Full Vision : extensions de systèmes existants (héros supplémentaires, accessibilité complète).

> **Producer Note — PR-SCOPE: OPTIMISTIC (2026-11-07)** : vitesse du premier jour non reproductible (intégration,
> équilibrage, quota IA, 5 h/semaine) ; aucune date fixée. Ajustements appliqués ci-dessus. Point de coupe le plus
> probable : milieu de la tranche verticale — terminer chaque système avant d'attaquer le suivant. Le MVP seul est
> une démo (itch.io), pas un produit Steam payant.

---

## Dependency Map

### Foundation Layer (no dependencies)
1. Données d'équilibrage — tout réglage vit dans `assets/data/`.
2. Hasard à graine (RNG) — un seul générateur déterministe, injecté ; indispensable à la seed et au réseau.
3. Contrôleur du héros — déplacement, saut, dash, caméra ; émet aussi les actions du joueur (télémétrie lue par les boss adaptatifs).

### Core Layer (depends on foundation)
4. Stats & modificateurs — propriétaire unique des stats ; tous les autres systèmes passent par lui.
5. Combat & dégâts — interface de dégâts commune (fonction + signaux), séparée du héros. **Goulot d'étranglement.**
6. Gestion de partie — modes, victoire/défaite, mort/réapparition ; porte la seed de la partie.
7. XP & niveaux — en multi, monter de niveau n'impose pas le choix (cf. concept).
8. Objets & raretés — tirage/rareté séparés des effets ; effets abonnés à des événements. **Goulot d'étranglement.**
21. Profil & sauvegarde — dépend seulement des données (placé ici car requis au MVP).

### Feature Layer (depends on core)
9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 22 — puis 23 Objectifs PVP et 32 Sessions & classement (dépendent de 22).
La méta-progression (18) **fournit des données** (déblocages) que les objets (8) et les héros (9) lisent — jamais l'inverse.

### Presentation Layer (depends on features)
24 Feedback & juice, 25 HUD, 26 Écran d'amélioration, 27 Menus & hub, 28 Sons & musique, 29 PNJ, 30 Emotes.

### Polish Layer (depends on everything)
31 Tutoriel & accessibilité.

> **Technical Director Note — TD-SYSTEM-BOUNDARY: CONCERNS (2026-11-07)**, à traiter dans les GDD :
> (1) système Stats & modificateurs ajouté (4) ; (2) `player.gd` (676 lignes) mélange contrôleur, combat et objets —
> le GDD Combat doit définir l'interface de dégâts commune ; (3) séparer tirage et effets dans Objets ; (4) réseau =
> contrainte transversale : 6 scripts supposent un joueur unique (`get_first_node_in_group("player")`) et un état
> statique global existe (`_unique_counter`) — chaque GDD précise N joueurs et l'autorité ; (5) service RNG à graine
> ajouté (2) ; (6) dépendances déclarées : boss adaptatifs → télémétrie du contrôleur/héros ; méta → données lues
> par objets et héros.

---

## Recommended Design Order

| Order | System | Priority | Layer | Agent(s) | Est. Effort |
|-------|--------|----------|-------|----------|-------------|
| 1 | Données d'équilibrage | MVP | Foundation | systems-designer | S |
| 2 | Hasard à graine (RNG) | MVP | Foundation | systems-designer | S |
| 3 | Contrôleur du héros | MVP | Foundation | game-designer | M |
| 4 | Stats & modificateurs | MVP | Core | systems-designer | M |
| 5 | Combat & dégâts | MVP | Core | game-designer, systems-designer | M |
| 6 | Objets & raretés | MVP | Core | systems-designer, economy-designer | M |
| 7 | XP & niveaux | MVP | Core | systems-designer | S |
| 8 | Gestion de partie | MVP | Core | game-designer | M |
| 9 | Profil & sauvegarde | MVP | Core | systems-designer | S |
| 10 | IA ennemie | MVP | Feature | game-designer, ai-programmer | M |
| 11 | Vagues & apparitions | MVP | Feature | level-designer | S |
| 12 | Héros & compétences | MVP | Feature | game-designer | M |
| 13 | Boss scriptés | MVP | Feature | game-designer, ai-programmer | M |
| 14 | Feedback & juice | MVP | Presentation | game-designer, technical-artist | S |
| 15 | HUD de combat | MVP | Presentation | ux-designer | S |
| 16 | Écran d'amélioration | MVP | Presentation | ux-designer | S |
| 17 | Menus & interface du hub | MVP | Presentation | ux-designer | M |
| 18 | Sons & musique | MVP | Presentation | sound-designer | M |
| 19 | Monnaies & matériaux | Vertical Slice | Feature | economy-designer | S |
| 20 | Artisanat d'objets | Vertical Slice | Feature | systems-designer, economy-designer | L |
| 21 | Méta-progression | Vertical Slice | Feature | systems-designer | M |
| 22 | Mutateurs de partie | Vertical Slice | Feature | game-designer | M |
| 23 | Événements aléatoires | Vertical Slice | Feature | game-designer | M |
| 24 | Arène procédurale | Vertical Slice | Feature | level-designer | L |
| 25 | Boss adaptatifs | Vertical Slice | Feature | ai-programmer, game-designer | L |
| 26 | PNJ du hub | Vertical Slice | Presentation | writer | S |
| 27 | Tutoriel & accessibilité | Vertical Slice | Polish | ux-designer, accessibility-specialist | M |
| 28 | Réseau multijoueur | Alpha | Feature | network-programmer | L |
| 29 | Comeback | Alpha | Feature | game-designer | M |
| 30 | Objectifs PVP | Alpha | Feature | level-designer, game-designer | M |
| 31 | Emotes & trolling | Alpha | Presentation | game-designer | S |
| 32 | Sessions & classement | Alpha | Feature | network-programmer, systems-designer | M |

[Effort estimates: S = 1 session, M = 2-3 sessions, L = 4+ sessions.
A "session" is one focused design conversation producing a complete GDD.]

Note : bien que le Réseau (28) soit conçu en Alpha, son **modèle d'autorité** (serveur/client, N joueurs) doit être
tranché par ADR pendant Technical Setup, avant la production du MVP.

---

## Circular Dependencies

- None found

---

## High-Risk Systems

| System | Risk Type | Risk Description | Mitigation |
|--------|-----------|-----------------|------------|
| Réseau multijoueur | Technical / Scope | Greffé tard sur un code solo, il force une réécriture ; développeur débutant | Modèle d'autorité tranché par ADR dès Technical Setup ; chaque GDD prévoit N joueurs ; prototype réseau 2 joueurs tôt |
| Combat & dégâts | Technical | Goulot ; logique aujourd'hui mêlée au héros (`player.gd`, 676 lignes) | Interface de dégâts commune définie dans le GDD, refactor avant d'ajouter du contenu |
| Objets & raretés | Design / Technical | Goulot ; Uniques procéduraux difficiles à équilibrer (surtout en PVP) | Tirage séparé des effets ; effets par événements ; `/balance-check` sur les données |
| Boss adaptatifs | Design | Problème de conception avant d'être du code | Boss scriptés au MVP ; prototype de l'adaptation en tranche verticale |
| Arène procédurale | Scope | Système L dans un tier déjà chargé | Génération simple en VS, seed partageable en Alpha |

---

## Progress Tracker

| Metric | Count |
|--------|-------|
| Total systems identified | 32 |
| Design docs started | 18 |
| Design docs reviewed | 18 |
| Design docs approved | 18 |
| MVP systems designed | 18/18 |
| Vertical Slice systems designed | 9/9 (Draft, à valider) |

---

## Next Steps

- [x] Review and approve this systems enumeration (approuvé le 2026-11-08)
- [x] Design MVP-tier systems first (use `/design-system [system-name]`, en `retrofit` pour les systèmes déjà codés)
- [ ] Run `/design-review` on each completed GDD
- [ ] Run `/gate-check technical-setup` when MVP systems are designed
- [ ] Validate the highest-risk systems with `/vertical-slice` before committing to Production
