# Architecture Traceability Index
Last Updated: 2026-11-08
Engine: Godot 4.7

## Coverage Summary
- Total requirements: 72
- Covered (ADR Accepted): 55 (76 %)
- Covered (ADR Proposed): 0 (0 %)
- Partial: 14
- Gaps: 3

## Full Matrix
| TR-ID | GDD | Couche | Exigence | ADR | Statut |
|---|---|---|---|---|---|
| TR-donnees-001 | donnees-equilibrage.md | Foundation | Toute valeur d'équilibrage vit dans assets/data/ (aucun nombre de gameplay en dur dans src/) | ADR-0001 | ✅ Couvert (ADR Accepted) |
| TR-donnees-002 | donnees-equilibrage.md | Foundation | Chaque fichier déclare schema_version ; un manifeste porte data_version et content_hash | ADR-0001 | ✅ Couvert (ADR Accepted) |
| TR-donnees-003 | donnees-equilibrage.md | Foundation | Chargement unique au démarrage avec validation ; état Prêt/Dégradé ; erreurs jamais silencieuses | ADR-0001 | ✅ Couvert (ADR Accepted) |
| TR-donnees-004 | donnees-equilibrage.md | Foundation | Données en lecture seule ; connexion refusée si data_version ou content_hash diffèrent | ADR-0001, ADR-0006 | ✅ Couvert (ADR Accepted) |
| TR-donnees-005 | donnees-equilibrage.md | Foundation | Le preset d'export inclut le filtre *.json | ADR-0001 | ✅ Couvert (ADR Accepted) |
| TR-hasard-001 | hasard-a-graine.md | Foundation | Graine maître 64 bits par partie ; flux nommés dérivés par SHA-256 (nom, emplacement) | ADR-0007 | ✅ Couvert (ADR Accepted) |
| TR-hasard-002 | hasard-a-graine.md | Foundation | Aucun hasard global dans le code de gameplay (lint) ; hasard cosmétique séparé et non semé | ADR-0007 | ✅ Couvert (ADR Accepted) |
| TR-hasard-003 | hasard-a-graine.md | Foundation | Le serveur détient seul les flux de gameplay ; les clients reçoivent les résultats | ADR-0007, ADR-0006 | ✅ Couvert (ADR Accepted) |
| TR-hasard-004 | hasard-a-graine.md | Foundation | État de chaque flux sauvegardable et restaurable (suspension, replays) | ADR-0007 | ✅ Couvert (ADR Accepted) |
| TR-hasard-005 | hasard-a-graine.md | Foundation | Code de seed partageable lisible (génération et lecture) | — | ⚠️ Partiel |
| TR-controleur-001 | controleur-du-heros.md | Foundation | Contrôleur CharacterBody3D (Jolt) dont la logique tourne à tick fixe 60 Hz | ADR-0006 | ✅ Couvert (ADR Accepted) |
| TR-controleur-002 | controleur-du-heros.md | Foundation | Touches remappables dès le MVP via la carte d'entrées ; clavier-souris complet, manette partielle | ADR-0010 | ✅ Couvert (ADR Accepted) |
| TR-controleur-003 | controleur-du-heros.md | Foundation | Serveur qui fait autorité sur le mouvement ; entrées horodatées et prédiction client | ADR-0006 | ✅ Couvert (ADR Accepted) |
| TR-controleur-004 | controleur-du-heros.md | Foundation | Télémétrie des actions (jumped, dashed, landed) émise en signaux | ADR-0002 | ✅ Couvert (ADR Accepted) |
| TR-controleur-005 | controleur-du-heros.md | Foundation | États imposés par Combat (ralenti, étourdi, recul, direction d'attaque) via une interface définie | ADR-0004 | ✅ Couvert (ADR Accepted) |
| TR-stats-001 | stats-et-modificateurs.md | Core | Un bloc de stats (StatBlock) par combattant, catalogue de stats fermé | ADR-0008, ADR-0003 | ✅ Couvert (ADR Accepted) |
| TR-stats-002 | stats-et-modificateurs.md | Core | Modificateurs en 3 couches (plat, additif, multiplicatif) avec source, durée, plafonds et planchers | ADR-0008 | ✅ Couvert (ADR Accepted) |
| TR-stats-003 | stats-et-modificateurs.md | Core | Recalcul à la modification (cache) ; signal stat_changed ; décomposition par source pour l'UI | ADR-0008 | ✅ Couvert (ADR Accepted) |
| TR-stats-004 | stats-et-modificateurs.md | Core | Le serveur tient les blocs ; les clients reçoivent les valeurs finales | ADR-0006 | ✅ Couvert (ADR Accepted) |
| TR-combat-001 | combat-et-degats.md | Core | Interface de dégâts unique (DamagePacket, Combat.apply, Hurtbox par combattant) avec ordre de résolution fixe | ADR-0004 | ✅ Couvert (ADR Accepted) |
| TR-combat-002 | combat-et-degats.md | Core | Types de dégâts et résistances ; valeurs figées au début de l'attaque | ADR-0004, ADR-0008 | ⚠️ Partiel |
| TR-combat-003 | combat-et-degats.md | Core | Phases d'attaque en ticks (préparation, active, récupération), zone balayée, une touche par cible | ADR-0004 | ✅ Couvert (ADR Accepted) |
| TR-combat-004 | combat-et-degats.md | Core | Événements de combat (hit_landed, damage_taken, killed…) écoutés par plusieurs systèmes | ADR-0002 | ✅ Couvert (ADR Accepted) |
| TR-combat-005 | combat-et-degats.md | Core | Le serveur résout zones et dégâts ; les clients jouent localement ; historique de 16 ticks (PVP) | ADR-0006 | ⚠️ Partiel |
| TR-combat-006 | combat-et-degats.md | Core | Micro-pause d'impact visuelle et locale, chevauchements prolongés, plafond glissant | ADR-0005 | ✅ Couvert (ADR Accepted) |
| TR-gestion-001 | gestion-de-partie.md | Core | Une partie = mode (données) + configuration ; phases, victoire, défaite, réapparitions selon le mode | ADR-0011 | ✅ Couvert (ADR Accepted) |
| TR-gestion-002 | gestion-de-partie.md | Core | Le serveur fait avancer les phases et décide morts, victoire et défaite (ordre du tick) | ADR-0006 | ✅ Couvert (ADR Accepted) |
| TR-gestion-003 | gestion-de-partie.md | Core | Pause : vraie pause en solo (simulation, délais, offres gelés) ; aucune pause en multijoueur | ADR-0011 | ✅ Couvert (ADR Accepted) |
| TR-gestion-004 | gestion-de-partie.md | Core | Joueur déconnecté : emplacement réservé et reconnexion possible | ADR-0006 | ✅ Couvert (ADR Accepted) |
| TR-xp-001 | xp-et-niveaux.md | Core | Gemmes d'XP ramassées par attraction ; partage par proximité décidé côté serveur (XpDistributor) | ADR-0006 | ⚠️ Partiel |
| TR-xp-002 | xp-et-niveaux.md | Core | Progression par héros (add_xp, niveau) ; signaux xp_changed et leveled_up | ADR-0002 | ⚠️ Partiel |
| TR-objets-001 | objets-et-raretes.md | Core | Catalogue d'objets et six raretés en données JSON | ADR-0001 | ✅ Couvert (ADR Accepted) |
| TR-objets-002 | objets-et-raretes.md | Core | Offres tirées dans loot:<slot> ; relances dans loot_reroll:<slot> ; Uniques dans uniques:<slot> | ADR-0007 | ✅ Couvert (ADR Accepted) |
| TR-objets-003 | objets-et-raretes.md | Core | Effets spéciaux abonnés aux événements de combat (ItemEffect), cycle de vie défini | ADR-0002 | ⚠️ Partiel |
| TR-objets-004 | objets-et-raretes.md | Core | Le serveur tire les offres, valide le choix et applique l'objet | ADR-0006 | ✅ Couvert (ADR Accepted) |
| TR-objets-005 | objets-et-raretes.md | Core | Offres en attente en multijoueur (tirées à l'ouverture, état répliqué) | ADR-0006 | ⚠️ Partiel |
| TR-heros-001 | heros-et-competences.md | Feature | HeroBase = contrôleur + composants de kit (attaque, compétence, ultime, passif) configurés par heroes/<id>.json | ADR-0003 | ✅ Couvert (ADR Accepted) |
| TR-heros-002 | heros-et-competences.md | Feature | Le serveur valide lancers, recharges et jauge ; le client prédit animation et son | ADR-0006 | ✅ Couvert (ADR Accepted) |
| TR-heros-003 | heros-et-competences.md | Feature | La Lame touche à l'aller et au retour (registre de touches remis à zéro) | ADR-0004 | ✅ Couvert (ADR Accepted) |
| TR-heros-004 | heros-et-competences.md | Feature | Les objets peuvent modifier une pièce du kit sans modifier le héros | ADR-0003 | ⚠️ Partiel |
| TR-ia-001 | ia-ennemie.md | Feature | EnemyBase commune ; attaques décrites par EnemyAttack et jouées par un AttackRunner | ADR-0003 | ✅ Couvert (ADR Accepted) |
| TR-ia-002 | ia-ennemie.md | Feature | Zone active balayée, un coup par cible, le dash traverse | ADR-0004 | ✅ Couvert (ADR Accepted) |
| TR-ia-003 | ia-ennemie.md | Feature | IA exécutée uniquement sur le serveur ; décision à 20 Hz (tous les 3 ticks) | ADR-0006 | ⚠️ Partiel |
| TR-ia-004 | ia-ennemie.md | Feature | Variations de comportement tirées dans le flux enemy_ai | ADR-0007 | ✅ Couvert (ADR Accepted) |
| TR-ia-005 | ia-ennemie.md | Feature | Cible choisie par menace parmi les héros vivants (N joueurs, sans groupe global) | ADR-0002 | ✅ Couvert (ADR Accepted) |
| TR-ia-006 | ia-ennemie.md | Feature | Budget de performance : au plus 60 ennemis vivants dans le budget d'une image | ADR-0012 | ✅ Couvert (ADR Accepted) |
| TR-vagues-001 | vagues-et-apparitions.md | Feature | WaveDirector : composition par budget de points, tirages dans waves et spawns | ADR-0007 | ✅ Couvert (ADR Accepted) |
| TR-vagues-002 | vagues-et-apparitions.md | Feature | Positionnement des apparitions en anneau sur sol libre (requêtes physiques) | — | ⚠️ Partiel |
| TR-vagues-003 | vagues-et-apparitions.md | Feature | Plafond global de 60 ennemis vivants quel que soit le nombre de joueurs | ADR-0012 | ✅ Couvert (ADR Accepted) |
| TR-boss-001 | boss-scriptes.md | Feature | BossBase hérite d'EnemyBase ; phases par seuils de PV ; jauge de déséquilibre | ADR-0003 | ✅ Couvert (ADR Accepted) |
| TR-boss-002 | boss-scriptes.md | Feature | Toutes les attaques de boss télégraphiées au moins 30 ticks | ADR-0004 | ✅ Couvert (ADR Accepted) |
| TR-boss-003 | boss-scriptes.md | Feature | Choix des boss et des attaques dans le flux boss | ADR-0007 | ✅ Couvert (ADR Accepted) |
| TR-boss-004 | boss-scriptes.md | Feature | BossAttack et BossPhase (ressources) cohérentes avec EnemyAttack et AttackRunner | ADR-0003 | ⚠️ Partiel |
| TR-profil-001 | profil-et-sauvegarde.md | Core | Trois fichiers séparés dans user:// (profile.json, settings.cfg, suspend.json) ; écriture atomique avec 3 sauvegardes de secours | ADR-0009 | ✅ Couvert (ADR Accepted) |
| TR-profil-002 | profil-et-sauvegarde.md | Core | Migrations de schéma vN→vN+1 en chaîne au chargement | ADR-0009 | ✅ Couvert (ADR Accepted) |
| TR-profil-003 | profil-et-sauvegarde.md | Core | Marqueur match_in_progress ; quitter sans suspendre = défaite enregistrée | ADR-0009 | ✅ Couvert (ADR Accepted) |
| TR-profil-004 | profil-et-sauvegarde.md | Core | Suspension solo entre deux vagues avec instantané complet (état des flux de hasard inclus) | ADR-0009, ADR-0007 | ✅ Couvert (ADR Accepted) |
| TR-profil-005 | profil-et-sauvegarde.md | Core | SettingsService (ConfigFile) : options appliquées et persistées | ADR-0009 | ✅ Couvert (ADR Accepted) |
| TR-feedback-001 | feedback-et-juice.md | Presentation | Effets visuels et locaux uniquement ; aucune écriture dans la simulation | ADR-0005 | ✅ Couvert (ADR Accepted) |
| TR-feedback-002 | feedback-et-juice.md | Presentation | Arrêts sur image cumulés au plus long avec plafond glissant (valeur à unifier avec Combat F9) | ADR-0005 | ✅ Couvert (ADR Accepted) |
| TR-feedback-003 | feedback-et-juice.md | Presentation | Valeurs d'effets dans feedback.json | ADR-0001 | ✅ Couvert (ADR Accepted) |
| TR-feedback-004 | feedback-et-juice.md | Presentation | Curseurs d'accessibilité (secousse, arrêt sur image, flashs) enregistrés dans les options | ADR-0002 | ⚠️ Partiel |
| TR-hud-001 | hud-de-combat.md | Presentation | HUD abonné aux signaux du héros local, sans lecture directe d'état | ADR-0002 | ✅ Couvert (ADR Accepted) |
| TR-hud-002 | hud-de-combat.md | Presentation | Mise à l'échelle et options d'affichage (taille 75–125 %, opacité) | — | ❌ Lacune |
| TR-amelioration-001 | ecran-d-amelioration.md | Presentation | Choix et relance envoyés comme requêtes serveur ; confirmation attendue (≤ 100 ms visée) | ADR-0006 | ✅ Couvert (ADR Accepted) |
| TR-amelioration-002 | ecran-d-amelioration.md | Presentation | Pause à l'ouverture en solo ; offre en attente sans pause en multijoueur | ADR-0011 | ✅ Couvert (ADR Accepted) |
| TR-menus-001 | menus-et-hub.md | Presentation | Remappage des touches et options accessibles partout, enregistrés dans les options | ADR-0010 | ✅ Couvert (ADR Accepted) |
| TR-menus-002 | menus-et-hub.md | Presentation | Tous les textes dans des fichiers de traduction (aucune chaîne en dur) | — | ❌ Lacune |
| TR-menus-003 | menus-et-hub.md | Presentation | Écran titre → première vague en moins de 20 s ; chargement < 5 s | ADR-0012 | ⚠️ Partiel |
| TR-sons-001 | sons-et-musique.md | Presentation | Autoload Audio : bus, priorités, limite de 48 voix et 4 instances par son | ADR-0002 | ⚠️ Partiel |
| TR-sons-002 | sons-et-musique.md | Presentation | Musique adaptative à 3 couches suivant l'intensité de la vague | — | ❌ Lacune |
| TR-sons-003 | sons-et-musique.md | Presentation | Événements audio décrits dans audio.json | ADR-0001 | ✅ Couvert (ADR Accepted) |

## Known Gaps
Aucune lacune bloquante pour Foundation/Core. Restent à traiter avant l'épopée concernée :
- TR-hud-002 (hud-de-combat.md) — Mise à l'échelle et options d'affichage (taille 75–125 %, opacité)
- TR-menus-002 (menus-et-hub.md) — Tous les textes dans des fichiers de traduction (aucune chaîne en dur)
- TR-sons-002 (sons-et-musique.md) — Musique adaptative à 3 couches suivant l'intensité de la vague

## Partiels (résolus au niveau des stories)
- TR-hasard-005 — Code de seed partageable lisible (génération et lecture) (—)
- TR-combat-002 — Types de dégâts et résistances ; valeurs figées au début de l'attaque (ADR-0004, ADR-0008)
- TR-combat-005 — Le serveur résout zones et dégâts ; les clients jouent localement ; historique de 16 ticks (PVP) (ADR-0006)
- TR-xp-001 — Gemmes d'XP ramassées par attraction ; partage par proximité décidé côté serveur (XpDistributor) (ADR-0006)
- TR-xp-002 — Progression par héros (add_xp, niveau) ; signaux xp_changed et leveled_up (ADR-0002)
- TR-objets-003 — Effets spéciaux abonnés aux événements de combat (ItemEffect), cycle de vie défini (ADR-0002)
- TR-objets-005 — Offres en attente en multijoueur (tirées à l'ouverture, état répliqué) (ADR-0006)
- TR-heros-004 — Les objets peuvent modifier une pièce du kit sans modifier le héros (ADR-0003)
- TR-ia-003 — IA exécutée uniquement sur le serveur ; décision à 20 Hz (tous les 3 ticks) (ADR-0006)
- TR-vagues-002 — Positionnement des apparitions en anneau sur sol libre (requêtes physiques) (—)
- TR-boss-004 — BossAttack et BossPhase (ressources) cohérentes avec EnemyAttack et AttackRunner (ADR-0003)
- TR-feedback-004 — Curseurs d'accessibilité (secousse, arrêt sur image, flashs) enregistrés dans les options (ADR-0002)
- TR-menus-003 — Écran titre → première vague en moins de 20 s ; chargement < 5 s (ADR-0012)
- TR-sons-001 — Autoload Audio : bus, priorités, limite de 48 voix et 4 instances par son (ADR-0002)
