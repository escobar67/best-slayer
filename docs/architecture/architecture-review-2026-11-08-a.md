# Architecture Review Report
Date: 2026-11-08
Mode: full
Workflow: full
Engine: Godot 4.7 (4.7.2 installé)
GDDs Reviewed: 17 (sur 19 fichiers : systems-index et game-concept lus comme références)
ADRs Reviewed: 7

Reviewed-Content-Hash: docs/architecture/adr-0001-donnees-json.md cc15a706f6d8016102285271c2e0a6b97090414f
Reviewed-Content-Hash: docs/architecture/adr-0002-signaux-et-services.md 6d4a7ca3fc3de97a969f8241bbf3f513101e9f48
Reviewed-Content-Hash: docs/architecture/adr-0003-entites-et-composants.md 165dbc2b5be8785784cec1a895c2bd02a07e2566
Reviewed-Content-Hash: docs/architecture/adr-0004-detection-des-coups.md 3870fa54803579a7a93e6df094cedd61f1bebca9
Reviewed-Content-Hash: docs/architecture/adr-0005-feedback-visuel-local.md c63908d4e191b42b8de84720d37e5bf6d3d157c8
Reviewed-Content-Hash: docs/architecture/adr-0006-autorite-serveur-tick-fixe.md 0467f0a7e4d0f215223871aba4f28f2c49a7bcc9
Reviewed-Content-Hash: docs/architecture/adr-0007-hasard-a-graine.md 590b2091a02ae6bbabfad549e23b95b9f57cd069
Reviewed-Content-Hash: design/gdd/boss-scriptes.md 0994524feacb4606169fb865d93c2401cb43fbc0
Reviewed-Content-Hash: design/gdd/combat-et-degats.md 849dbe9ac88ec6dbac14b2c1b640d5b5a257e344
Reviewed-Content-Hash: design/gdd/controleur-du-heros.md 119950cfaba73c187f728d1008a08b3c65b69bd2
Reviewed-Content-Hash: design/gdd/donnees-equilibrage.md 1e65b84575d5855f36482c1c5986224d321046c4
Reviewed-Content-Hash: design/gdd/ecran-d-amelioration.md 4f133f0f91275be17b27aeb4296639803a141316
Reviewed-Content-Hash: design/gdd/feedback-et-juice.md cb949030315b284e5457e7c6a3a6f97261afafac
Reviewed-Content-Hash: design/gdd/game-concept.md 5edeecdfcc1f0da47ecfcbcf8ef555e2d578477b
Reviewed-Content-Hash: design/gdd/gestion-de-partie.md 593e03cc1afa1b1860a45aea8a4f331a027a8d45
Reviewed-Content-Hash: design/gdd/hasard-a-graine.md 27b58b2af00b065f43ffc8da929d8270e5bfe62d
Reviewed-Content-Hash: design/gdd/heros-et-competences.md c0ec2589ada5adfcde09aa390d7bf4c692425f18
Reviewed-Content-Hash: design/gdd/hud-de-combat.md 81280e15edfa3a7ff3eb982f155df53b735583ff
Reviewed-Content-Hash: design/gdd/ia-ennemie.md 18eb8295494f16f840ef31cb80b0d3cf97c53946
Reviewed-Content-Hash: design/gdd/menus-et-hub.md e7e63b3d29ae885652598ee5b199a9b89e100d71
Reviewed-Content-Hash: design/gdd/objets-et-raretes.md bfc986b3523d10e76bebbeeb508986ab0f47d87e
Reviewed-Content-Hash: design/gdd/profil-et-sauvegarde.md f51b0ca6ea72fb4257539c827c89849bbcd8baea
Reviewed-Content-Hash: design/gdd/sons-et-musique.md 8b4727d4521234d29ec109caa6c8bdf75b4f602b
Reviewed-Content-Hash: design/gdd/stats-et-modificateurs.md 0928633d88d31afa2566f9ff1908ab1af9f49f59
Reviewed-Content-Hash: design/gdd/systems-index.md ba4659d1330d06477513b0616349a2814422fa6e
Reviewed-Content-Hash: design/gdd/vagues-et-apparitions.md 0897a96b7c00214422f9d9c0d9f6bb2e73fa7c6a
Reviewed-Content-Hash: design/gdd/xp-et-niveaux.md c6824df2924b815f2779082201f20161eae4ecac
Reviewed-Content-Hash: docs/architecture/tr-registry.yaml 583982d742f1a8c0b4c1ed08705b3a6c8dd61b7e
review-receipts: not stamped, no such file: docs/architecture/architecture.md
Reviewed-Content-Hash: docs/engine-reference/godot/VERSION.md 7d58c66507748b1c3cb887c2f955d3c6be43ea54
Reviewed-Content-Hash: docs/engine-reference/godot/breaking-changes.md 4bc55e16796664ff88c7582c9f08e3530f7c94d4
Reviewed-Content-Hash: docs/engine-reference/godot/current-best-practices.md a45cd2c39a8ec53eaa3e924f39f93594e62085fd
Reviewed-Content-Hash: docs/engine-reference/godot/deprecated-apis.md 6a1353983e1db0d7bc0cc41a568b039495b5413c
Reviewed-Content-Hash: docs/engine-reference/godot/modules/animation.md ee51f50a46f8c63b771f62fe438947d4d84c59e3
Reviewed-Content-Hash: docs/engine-reference/godot/modules/audio.md c72af247505908a04f84a1dd3e765939efe700bd
Reviewed-Content-Hash: docs/engine-reference/godot/modules/input.md 3406b1b813858898696e510ea0accfcc7df98af8
Reviewed-Content-Hash: docs/engine-reference/godot/modules/navigation.md 7ae18ffbd2c3230cb19d610373225bfba187a472
Reviewed-Content-Hash: docs/engine-reference/godot/modules/networking.md 6606880462a2241014f77feb9610c5611e659ec6
Reviewed-Content-Hash: docs/engine-reference/godot/modules/physics.md 3b6ac8947f3f3e8c9ac9e6e0ff6cac06fdb8d805
Reviewed-Content-Hash: docs/engine-reference/godot/modules/rendering.md 2a303185bb57eed31dd1151a036784820747b211
Reviewed-Content-Hash: docs/engine-reference/godot/modules/ui.md 30ad166ab8c4e92c15aa37ed3464483b92b7845b
Reviewed-Content-Hash: project.yaml a2514f9e17be12f197d0de3e1e710b65c4c7bbea
Reviewed-Content-Hash: .claude/docs/technical-preferences.md 04fcc3b2ce272f31d966b306d98fb0b16f8e334e
review-receipts: not stamped, no such file: docs/consistency-failures.md
Reviewed-Content-Hash: .claude/skills/architecture-review/SKILL.md 1a9d28aadbcbd26b5fc6b8ed1c64d73ae82b7b73
Reviewed-Content-Hash: .claude/skills/architecture-review/references/1-load.md 9a65759ebdbb2cb1f9744775bfed18cb25e76347
Reviewed-Content-Hash: .claude/skills/architecture-review/references/2-extract-requirements.md d08ea0b0e9ab9760b0d8bfe0cd9115f0bc40f8e2
Reviewed-Content-Hash: .claude/skills/architecture-review/references/3-traceability.md bb7b6b65c5e5e5b8869fa692413aa831615dede7
Reviewed-Content-Hash: .claude/skills/architecture-review/references/4-conflicts.md 0d30f8173b23248a32523a365b606dd1ce9642ab
Reviewed-Content-Hash: .claude/skills/architecture-review/references/5-engine.md 318ecbc1361d430badaf5dd8ce4cfc6ab0dff0ca
Reviewed-Content-Hash: .claude/skills/architecture-review/references/6-document-coverage.md dcce78482ec2ce60048989b6f9d1f797dd0a9a0e
Reviewed-Content-Hash: .claude/skills/architecture-review/references/7-report.md a007fd66bdac87812dc272e4b14cd231174e979d
Reviewed-Content-Hash: .claude/skills/architecture-review/references/8-write.md bf6d8946fc7b9e19eda7f65503a5c8f593a0d2b1
Reviewed-Content-Hash: .claude/skills/architecture-review/references/9-handoff.md fd5f681f4c3517c6a2e388c6d78075d82dded22e

---

## Traceability Summary
Total requirements: 72
✅ Covered (ADR Accepted): 0 : les 7 ADR sont *Proposed*
🟡 Covered (ADR Proposed): 34
⚠️ Partial: 24
❌ Gaps: 14

## Verdict: FAIL (avis consultatif)

Raisons : (1) lacunes dans la couche Core (profil/sauvegarde, stats et modificateurs, contrat de dégâts) ;
(2) conflits ADR ↔ ADR ↔ GDD non résolus ; (3) aucun ADR *Accepted* ; (4) `architecture.md` absent
(phase 6 NOT ASSESSED) ; (5) consultation du spécialiste moteur non réalisée (agent indisponible dans la session).

## Coverage Gaps (aucun ADR)
1. ❌ TR-profil-001/002/003 (+ SettingsService partiel) : sauvegarde atomique, migrations, marqueur d'abandon.
   ADR suggéré : `/architecture-decision sauvegarde-profil-suspension` · Domaine : Persistance · Risque moteur : LOW (FileAccess, ConfigFile)
2. ❌ TR-stats-002/003 : couches de modificateurs, cache, décomposition par source.
   ADR suggéré : `/architecture-decision stats-et-modificateurs` · Domaine : Core · Risque moteur : LOW
3. ❌ TR-combat-002 (+ TR-combat-001 partiel) : contrat de dégâts, types, résistances, ordre de résolution.
   ADR suggéré : `/architecture-decision contrat-de-degats` (résout le conflit n°1) · Domaine : Core · Risque moteur : LOW
4. ❌ TR-controleur-002, TR-menus-001 : carte d'entrées et remappage.
   ADR suggéré : `/architecture-decision entrees-et-remappage` · Domaine : Input · Risque moteur : MEDIUM (module `input.md` : changement 4.7 sur les identifiants de périphérique)
5. ❌ TR-gestion-003, TR-amelioration-002 : pause solo.
   ADR suggéré : à fusionner dans l'ADR « cycle de vie de la partie » (conflit n°2).
6. Transversal : budget de performance global (60 ennemis, 16,6 ms par tick) : `/architecture-decision budget-de-performance`.
7. Faible priorité : TR-sons-002 (musique adaptative), TR-menus-002/003 (traduction, temps de chargement), TR-hud-002 (échelle d'interface).

## Cross-ADR Conflicts

### Conflit 1 : ADR-0004 vs GDD Combat (et ADR-0002)
Type: Integration
GDD Combat : `DamagePacket`, `Combat.apply(packet, target)`, composant `Hurtbox` (équipe, invulnérabilité, profil).
ADR-0004 : `Combat.resolve(hit: HitData)`, `HitData` jamais défini. `Combat` n'est pas dans la liste fermée d'autoloads de l'ADR-0002 (« pas de nouvel autoload sans ADR »).
Impact : deux contrats incompatibles, et personne ne sait où vit `Combat` (autoload, classe statique ou composant).
Options : (1) aligner l'ADR-0004 sur le GDD et créer l'ADR « contrat de dégâts » qui fixe `Combat` ; (2) renommer dans le GDD.

### Conflit 2 : ADR-0002 vs ADR-0006 vs GDD Gestion de partie
Type: State
GDD : `Match` (mode, joueurs, graine, phase, horloge). ADR-0002 : `MatchContext` autoload (héros, ennemis, horloge, graine). ADR-0006 : `MatchServer` détient l'état de partie et les flux de hasard, et `Rng` (ADR-0007) est un autoload accessible à tous.
Impact : graine et horloge réclamées par 3 constructions ; avec un hôte coop (client et serveur dans un même processus), un autoload unique ne peut tenir deux parties ; « seul le serveur appelle Rng » n'est tenu que par convention.
Options : (1) un ADR « cycle de vie de la partie » qui désigne `MatchServer` seul propriétaire et `MatchContext` comme vue en lecture ; (2) rendre `MatchContext` non autoload (nœud de la scène de partie).

### Conflit 3 : GDD Combat F9 vs GDD Feedback F3 / ADR-0005
Type: Valeur de réglage et unités
Combat : 3/5/5 ticks, plafond de 8 ticks par fenêtre de 30 ticks (≈ 133 ms par 0,5 s). Feedback et ADR-0005 : plafond de 120 ms par seconde, `Feedback.hitstop(ms, …)`.
Impact : deux plafonds différents pour le même effet, et ticks contre millisecondes.
Options : (1) Feedback garde la propriété du plafond (données `feedback.json`) et Combat ne fournit que les durées en ticks, converties en ms à 60 Hz ; (2) l'inverse.

### Conflit 4 : ADR-0001 vs GDD Données
Type: Integration (nommage)
ADR : `GameData.get(name)`. GDD : `get_domain(nom)`, `get_state()`, `data_reloaded`. `get` risque d'entrer en collision avec `Object.get()` (à vérifier en 4.7).
Option : adopter `get_domain` dans l'ADR.

### Conflit 5 (structurel) : dépendance manquante
ADR-0004 suppose le tick fixe 60 Hz de l'ADR-0006 sans l'indiquer dans `Depends On`. `adr-dep-graph.sh` : aucun cycle, aucun `NO_DEPS_SECTION`.

## ADR Dependency Order
Foundation (aucune dépendance) : ADR-0001, ADR-0002, ADR-0007
Puis : ADR-0003 (0001, 0002) → ADR-0005 (0002) → ADR-0006 (0001, 0002, 0007) → ADR-0004 (0003 ; 0006 à déclarer)
Ordre émis par le script : adr-0001, adr-0002, adr-0007, adr-0003, adr-0005, adr-0006, adr-0004.
Dépendances non résolues : tous les ADR sont *Proposed*, donc chaque arête pointe vers un ADR non accepté :
0003→0001/0002, 0004→0003, 0005→0002, 0006→0001/0002/0007.
Chemin pour sortir : `/architecture-decision accept ADR-NNNN` (par toi, ou le directeur technique sur ta confirmation), en commençant par la Fondation.

## GDD Revision Flags
| GDD | Hypothèse | Réalité (ADR / moteur) | Action |
|---|---|---|---|
| combat-et-degats.md (F9) | Plafond de 8 ticks par 30 ticks | ADR-0005 / feedback-et-juice.md : 120 ms/s | Unifier (conflit 3) |
| donnees-equilibrage.md | `get_domain(nom)` | ADR-0001 : `get(name)` | Unifier (conflit 4) |
| 7 GDD (boss, données, gestion, hasard, menus, profil, stats) | Système « Sessions & classement (32) » | Absent de systems-index.md (31 systèmes) | Ajouter le système à l'index ou retirer les renvois |
Non appliqué : la mise à jour du statut `Needs Revision` dans systems-index.md n'a pas été demandée ; à faire sur ton accord.

## Engine Compatibility Issues
Moteur : Godot 4.7 (installé 4.7.2). ADR avec section Engine Compatibility : 7 / 7.
- API dépréciées : aucune dans les ADR (comparé à `deprecated-apis.md`).
- Versions : tous les ADR visent Godot 4.7, pas de version périmée.
- Modules cités et présents dans la référence : physics, networking, rendering, animation.
- ADR-0006 (réseau, risque HIGH) : `OfflineMultiplayerPeer` et `MultiplayerSynchronizer` ne sont pas décrits dans `modules/networking.md`, qui ne signale aucun changement en 4.7. Prototype à 2 joueurs requis avant l'Alpha.
- ADR-0004 : requêtes de forme sous Jolt non vérifiées en 4.7 ; l'ADR-0007 impose des vecteurs de test pour `RandomNumberGenerator`.
- ADR-0005 autorise `Engine.time_scale` seulement en solo hors ligne (cohérent avec Combat F9).
- Engine Specialist Findings : NOT ASSESSED : l'agent `godot-specialist` n'est pas disponible dans cette session.

## Architecture Document Coverage
NOT ASSESSED : `docs/architecture/architecture.md` n'existe pas. À créer avec `/create-architecture` après résolution des conflits.

## Required ADRs (par ordre de priorité)
1. Contrat de dégâts (Combat) : résout le conflit 1.
2. Cycle de vie de la partie (Match / MatchContext / MatchServer, pause solo) : résout le conflit 2.
3. Stats et modificateurs.
4. Sauvegarde, profil et suspension.
5. Entrées et remappage.
6. Budget de performance global.
Corrections d'ADR existants : ADR-0001 (`get_domain`), ADR-0004 (dépendance 0006, `HitData`), ADR-0005 (unités et propriété du plafond).

## Handoff : checklist avant gate-check
- ✅ `.github/workflows/tests.yml`
- ❌ `tests/unit/` contient des tests, mais `tests/integration/` est vide : `/test-setup`
- ❌ `design/accessibility-requirements.md` : `/ux-design`
- ❌ `design/ux/interaction-patterns.md` : `/ux-design`
`/gate-check` n'est donc pas proposé. Relancer `/architecture-review` après chaque nouvel ADR.

## Traceability Matrix

| TR-ID | GDD | Couche | Exigence | ADR | Statut |
|---|---|---|---|---|---|
| TR-donnees-001 | donnees-equilibrage.md | Foundation | Toute valeur d'équilibrage vit dans assets/data/ (aucun nombre de gameplay en dur dans src/) | ADR-0001 | 🟡 Couvert (ADR Proposed) |
| TR-donnees-002 | donnees-equilibrage.md | Foundation | Chaque fichier déclare schema_version ; un manifeste porte data_version et content_hash | ADR-0001 | 🟡 Couvert (ADR Proposed) |
| TR-donnees-003 | donnees-equilibrage.md | Foundation | Chargement unique au démarrage avec validation ; état Prêt/Dégradé ; erreurs jamais silencieuses | ADR-0001 | ⚠️ Partiel |
| TR-donnees-004 | donnees-equilibrage.md | Foundation | Données en lecture seule ; connexion refusée si data_version ou content_hash diffèrent | ADR-0001, ADR-0006 | 🟡 Couvert (ADR Proposed) |
| TR-donnees-005 | donnees-equilibrage.md | Foundation | Le preset d'export inclut le filtre *.json | ADR-0001 | 🟡 Couvert (ADR Proposed) |
| TR-hasard-001 | hasard-a-graine.md | Foundation | Graine maître 64 bits par partie ; flux nommés dérivés par SHA-256 (nom, emplacement) | ADR-0007 | 🟡 Couvert (ADR Proposed) |
| TR-hasard-002 | hasard-a-graine.md | Foundation | Aucun hasard global dans le code de gameplay (lint) ; hasard cosmétique séparé et non semé | ADR-0007 | 🟡 Couvert (ADR Proposed) |
| TR-hasard-003 | hasard-a-graine.md | Foundation | Le serveur détient seul les flux de gameplay ; les clients reçoivent les résultats | ADR-0007, ADR-0006 | ⚠️ Partiel |
| TR-hasard-004 | hasard-a-graine.md | Foundation | État de chaque flux sauvegardable et restaurable (suspension, replays) | ADR-0007 | 🟡 Couvert (ADR Proposed) |
| TR-hasard-005 | hasard-a-graine.md | Foundation | Code de seed partageable lisible (génération et lecture) | — | ⚠️ Partiel |
| TR-controleur-001 | controleur-du-heros.md | Foundation | Contrôleur CharacterBody3D (Jolt) dont la logique tourne à tick fixe 60 Hz | ADR-0006 | 🟡 Couvert (ADR Proposed) |
| TR-controleur-002 | controleur-du-heros.md | Foundation | Touches remappables dès le MVP via la carte d'entrées ; clavier-souris complet, manette partielle | — | ❌ Lacune |
| TR-controleur-003 | controleur-du-heros.md | Foundation | Serveur qui fait autorité sur le mouvement ; entrées horodatées et prédiction client | ADR-0006 | 🟡 Couvert (ADR Proposed) |
| TR-controleur-004 | controleur-du-heros.md | Foundation | Télémétrie des actions (jumped, dashed, landed) émise en signaux | ADR-0002 | 🟡 Couvert (ADR Proposed) |
| TR-controleur-005 | controleur-du-heros.md | Foundation | États imposés par Combat (ralenti, étourdi, recul, direction d'attaque) via une interface définie | — | ⚠️ Partiel |
| TR-stats-001 | stats-et-modificateurs.md | Core | Un bloc de stats (StatBlock) par combattant, catalogue de stats fermé | ADR-0003 | ⚠️ Partiel |
| TR-stats-002 | stats-et-modificateurs.md | Core | Modificateurs en 3 couches (plat, additif, multiplicatif) avec source, durée, plafonds et planchers | — | ❌ Lacune |
| TR-stats-003 | stats-et-modificateurs.md | Core | Recalcul à la modification (cache) ; signal stat_changed ; décomposition par source pour l'UI | — | ❌ Lacune |
| TR-stats-004 | stats-et-modificateurs.md | Core | Le serveur tient les blocs ; les clients reçoivent les valeurs finales | ADR-0006 | 🟡 Couvert (ADR Proposed) |
| TR-combat-001 | combat-et-degats.md | Core | Interface de dégâts unique (DamagePacket, Combat.apply, Hurtbox par combattant) avec ordre de résolution fixe | ADR-0004 | ⚠️ Partiel |
| TR-combat-002 | combat-et-degats.md | Core | Types de dégâts et résistances ; valeurs figées au début de l'attaque | — | ❌ Lacune |
| TR-combat-003 | combat-et-degats.md | Core | Phases d'attaque en ticks (préparation, active, récupération), zone balayée, une touche par cible | ADR-0004 | 🟡 Couvert (ADR Proposed) |
| TR-combat-004 | combat-et-degats.md | Core | Événements de combat (hit_landed, damage_taken, killed…) écoutés par plusieurs systèmes | ADR-0002 | 🟡 Couvert (ADR Proposed) |
| TR-combat-005 | combat-et-degats.md | Core | Le serveur résout zones et dégâts ; les clients jouent localement ; historique de 16 ticks (PVP) | ADR-0006 | ⚠️ Partiel |
| TR-combat-006 | combat-et-degats.md | Core | Micro-pause d'impact visuelle et locale, chevauchements prolongés, plafond glissant | ADR-0005 | ⚠️ Partiel |
| TR-gestion-001 | gestion-de-partie.md | Core | Une partie = mode (données) + configuration ; phases, victoire, défaite, réapparitions selon le mode | ADR-0006 | ⚠️ Partiel |
| TR-gestion-002 | gestion-de-partie.md | Core | Le serveur fait avancer les phases et décide morts, victoire et défaite (ordre du tick) | ADR-0006 | 🟡 Couvert (ADR Proposed) |
| TR-gestion-003 | gestion-de-partie.md | Core | Pause : vraie pause en solo (simulation, délais, offres gelés) ; aucune pause en multijoueur | — | ❌ Lacune |
| TR-gestion-004 | gestion-de-partie.md | Core | Joueur déconnecté : emplacement réservé et reconnexion possible | ADR-0006 | 🟡 Couvert (ADR Proposed) |
| TR-xp-001 | xp-et-niveaux.md | Core | Gemmes d'XP ramassées par attraction ; partage par proximité décidé côté serveur (XpDistributor) | ADR-0006 | ⚠️ Partiel |
| TR-xp-002 | xp-et-niveaux.md | Core | Progression par héros (add_xp, niveau) ; signaux xp_changed et leveled_up | ADR-0002 | ⚠️ Partiel |
| TR-objets-001 | objets-et-raretes.md | Core | Catalogue d'objets et six raretés en données JSON | ADR-0001 | 🟡 Couvert (ADR Proposed) |
| TR-objets-002 | objets-et-raretes.md | Core | Offres tirées dans loot:<slot> ; relances dans loot_reroll:<slot> ; Uniques dans uniques:<slot> | ADR-0007 | 🟡 Couvert (ADR Proposed) |
| TR-objets-003 | objets-et-raretes.md | Core | Effets spéciaux abonnés aux événements de combat (ItemEffect), cycle de vie défini | ADR-0002 | ⚠️ Partiel |
| TR-objets-004 | objets-et-raretes.md | Core | Le serveur tire les offres, valide le choix et applique l'objet | ADR-0006 | 🟡 Couvert (ADR Proposed) |
| TR-objets-005 | objets-et-raretes.md | Core | Offres en attente en multijoueur (tirées à l'ouverture, état répliqué) | ADR-0006 | ⚠️ Partiel |
| TR-heros-001 | heros-et-competences.md | Feature | HeroBase = contrôleur + composants de kit (attaque, compétence, ultime, passif) configurés par heroes/<id>.json | ADR-0003 | 🟡 Couvert (ADR Proposed) |
| TR-heros-002 | heros-et-competences.md | Feature | Le serveur valide lancers, recharges et jauge ; le client prédit animation et son | ADR-0006 | 🟡 Couvert (ADR Proposed) |
| TR-heros-003 | heros-et-competences.md | Feature | La Lame touche à l'aller et au retour (registre de touches remis à zéro) | ADR-0004 | 🟡 Couvert (ADR Proposed) |
| TR-heros-004 | heros-et-competences.md | Feature | Les objets peuvent modifier une pièce du kit sans modifier le héros | ADR-0003 | ⚠️ Partiel |
| TR-ia-001 | ia-ennemie.md | Feature | EnemyBase commune ; attaques décrites par EnemyAttack et jouées par un AttackRunner | ADR-0003 | 🟡 Couvert (ADR Proposed) |
| TR-ia-002 | ia-ennemie.md | Feature | Zone active balayée, un coup par cible, le dash traverse | ADR-0004 | 🟡 Couvert (ADR Proposed) |
| TR-ia-003 | ia-ennemie.md | Feature | IA exécutée uniquement sur le serveur ; décision à 20 Hz (tous les 3 ticks) | ADR-0006 | ⚠️ Partiel |
| TR-ia-004 | ia-ennemie.md | Feature | Variations de comportement tirées dans le flux enemy_ai | ADR-0007 | 🟡 Couvert (ADR Proposed) |
| TR-ia-005 | ia-ennemie.md | Feature | Cible choisie par menace parmi les héros vivants (N joueurs, sans groupe global) | ADR-0002 | 🟡 Couvert (ADR Proposed) |
| TR-ia-006 | ia-ennemie.md | Feature | Budget de performance : au plus 60 ennemis vivants dans le budget d'une image | ADR-0004 | ⚠️ Partiel |
| TR-vagues-001 | vagues-et-apparitions.md | Feature | WaveDirector : composition par budget de points, tirages dans waves et spawns | ADR-0007 | 🟡 Couvert (ADR Proposed) |
| TR-vagues-002 | vagues-et-apparitions.md | Feature | Positionnement des apparitions en anneau sur sol libre (requêtes physiques) | — | ⚠️ Partiel |
| TR-vagues-003 | vagues-et-apparitions.md | Feature | Plafond global de 60 ennemis vivants quel que soit le nombre de joueurs | ADR-0004 | ⚠️ Partiel |
| TR-boss-001 | boss-scriptes.md | Feature | BossBase hérite d'EnemyBase ; phases par seuils de PV ; jauge de déséquilibre | ADR-0003 | 🟡 Couvert (ADR Proposed) |
| TR-boss-002 | boss-scriptes.md | Feature | Toutes les attaques de boss télégraphiées au moins 30 ticks | ADR-0004 | 🟡 Couvert (ADR Proposed) |
| TR-boss-003 | boss-scriptes.md | Feature | Choix des boss et des attaques dans le flux boss | ADR-0007 | 🟡 Couvert (ADR Proposed) |
| TR-boss-004 | boss-scriptes.md | Feature | BossAttack et BossPhase (ressources) cohérentes avec EnemyAttack et AttackRunner | ADR-0003 | ⚠️ Partiel |
| TR-profil-001 | profil-et-sauvegarde.md | Core | Trois fichiers séparés dans user:// (profile.json, settings.cfg, suspend.json) ; écriture atomique avec 3 sauvegardes de secours | — | ❌ Lacune |
| TR-profil-002 | profil-et-sauvegarde.md | Core | Migrations de schéma vN→vN+1 en chaîne au chargement | — | ❌ Lacune |
| TR-profil-003 | profil-et-sauvegarde.md | Core | Marqueur match_in_progress ; quitter sans suspendre = défaite enregistrée | — | ❌ Lacune |
| TR-profil-004 | profil-et-sauvegarde.md | Core | Suspension solo entre deux vagues avec instantané complet (état des flux de hasard inclus) | ADR-0007 | ⚠️ Partiel |
| TR-profil-005 | profil-et-sauvegarde.md | Core | SettingsService (ConfigFile) : options appliquées et persistées | ADR-0002 | ⚠️ Partiel |
| TR-feedback-001 | feedback-et-juice.md | Presentation | Effets visuels et locaux uniquement ; aucune écriture dans la simulation | ADR-0005 | 🟡 Couvert (ADR Proposed) |
| TR-feedback-002 | feedback-et-juice.md | Presentation | Arrêts sur image cumulés au plus long avec plafond glissant (valeur à unifier avec Combat F9) | ADR-0005 | ⚠️ Partiel |
| TR-feedback-003 | feedback-et-juice.md | Presentation | Valeurs d'effets dans feedback.json | ADR-0001 | 🟡 Couvert (ADR Proposed) |
| TR-feedback-004 | feedback-et-juice.md | Presentation | Curseurs d'accessibilité (secousse, arrêt sur image, flashs) enregistrés dans les options | ADR-0002 | ⚠️ Partiel |
| TR-hud-001 | hud-de-combat.md | Presentation | HUD abonné aux signaux du héros local, sans lecture directe d'état | ADR-0002 | 🟡 Couvert (ADR Proposed) |
| TR-hud-002 | hud-de-combat.md | Presentation | Mise à l'échelle et options d'affichage (taille 75–125 %, opacité) | — | ❌ Lacune |
| TR-amelioration-001 | ecran-d-amelioration.md | Presentation | Choix et relance envoyés comme requêtes serveur ; confirmation attendue (≤ 100 ms visée) | ADR-0006 | 🟡 Couvert (ADR Proposed) |
| TR-amelioration-002 | ecran-d-amelioration.md | Presentation | Pause à l'ouverture en solo ; offre en attente sans pause en multijoueur | — | ❌ Lacune |
| TR-menus-001 | menus-et-hub.md | Presentation | Remappage des touches et options accessibles partout, enregistrés dans les options | — | ❌ Lacune |
| TR-menus-002 | menus-et-hub.md | Presentation | Tous les textes dans des fichiers de traduction (aucune chaîne en dur) | — | ❌ Lacune |
| TR-menus-003 | menus-et-hub.md | Presentation | Écran titre → première vague en moins de 20 s ; chargement < 5 s | — | ❌ Lacune |
| TR-sons-001 | sons-et-musique.md | Presentation | Autoload Audio : bus, priorités, limite de 48 voix et 4 instances par son | ADR-0002 | ⚠️ Partiel |
| TR-sons-002 | sons-et-musique.md | Presentation | Musique adaptative à 3 couches suivant l'intensité de la vague | — | ❌ Lacune |
| TR-sons-003 | sons-et-musique.md | Presentation | Événements audio décrits dans audio.json | ADR-0001 | 🟡 Couvert (ADR Proposed) |
