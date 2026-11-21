# Multijoueur — plan de réalisation chiffré (2026-11-21)

> Statut : **proposition** (rien n'est validé sans Juan David). Document de production : il ne change ni le code ni
> les données. Il découpe en étapes chiffrées ce que décrivent `design/multijoueur/etat-des-lieux.md` (ce qui suppose
> un seul joueur, avec fichier:ligne), `design/multijoueur/technique.md` (choix réseau), ADR-0015 et ADR-0016 (Proposed),
> `design/gdd/multijoueur-pve.md` (règles de la coop) et les 10 questions de `production/daily-reports/2026-11-21.md`.
> Le PVP a son propre GDD (`design/gdd/multijoueur-pvp.md`, écrit en parallèle) : ici il n'est que la dernière étape.
>
> Version 2 (même jour) : corrigée après une relecture croisée par un `lead-programmer` indépendant (2 points
> bloquants, 6 élevés, 4 moyens, tous vérifiés dans le code puis intégrés ; détail en fin de document).

## Prochaine nuit proposée

1. **E00 — test d'or du solo** (1 nuit, aucun changement de jeu) : une partie solo de 2 minutes à graine fixe, jouée par
   un héros scripté, dont le résultat est comparé à un fichier de référence. C'est le filet de sécurité de tout J0.
2. Puis **E02a** (ordre des ticks et `submit_input`), **E02b** (emplacement et mode explicite), puis E03a.

Aucune de ces étapes n'attend une réponse de Juan David. Ce qu'il peut faire tout de suite pour débloquer la suite :
répondre à **Q0** (accepter ADR-0015 et ADR-0016, ≈ 30 min de lecture), puis **Q4, Q5 et Q1** (section 6.4).

## Comment lire ce document

- **Unités.** Une **nuit** = une session de travail de Claude (1 à 3 h), code + tests + journal. Les **heures JD** sont
  le temps de test de Juan David (lancer, jouer, regarder, répondre). Ce sont des estimations, pas des promesses : la
  section 6 ajoute une réserve.
- **Une sous-étape = une nuit = une PR** (E03a, E03b…), chacune avec « terminé quand » et la commande qui le prouve.
  Les nuits fractionnaires (0,5) se regroupent avec la sous-étape voisine.
- **Comportement actuel / décidé / proposé.** « Le code fait » = vérifié dans le dépôt le 2026-11-21. « Décidé » = écrit
  dans un GDD validé ou un ADR `Accepted`. « Proposé » = ce plan, ADR-0015/0016 et le GDD coop, en attente de réponses.
- **Questions Q1 à Q10** : celles du rapport du 2026-11-21 (section « Questions pour toi »). Q0 est ajoutée ici :
  **accepter ADR-0015 et ADR-0016** (sans quoi, selon `docs/CLAUDE.md`, aucune story réseau ne peut démarrer).
- **Règle d'or** : le solo passe par les mêmes chemins que le multijoueur (même `MatchServer`, même `submit_input`),
  la suite GdUnit4 (**1 344 tests**, verte le 2026-11-21) **et le test d'or** (E00) restent verts à chaque étape.
- **Commande de test** (dans toutes les sections « terminé quand ») : celle d'`AGENTS.md` §4, appelée plus bas
  **« la suite »** :
  `godot --headless -s -d --remote-debug tcp://127.0.0.1:0 res://addons/gdUnit4/bin/GdUnitCmdTool.gd -a res://tests --ignoreHeadlessMode`
  (sur le PC de Juan David : l'exécutable `Godot_v4.7.2-stable_win64_console.exe` de `tests/README.md`). Un dossier
  seul : remplacer `-a res://tests` par `-a res://tests/unit/net` par exemple.

### Petit lexique réseau (une phrase par mot)

| Mot | Ce que ça veut dire ici |
|---|---|
| **Hôte** | Le joueur dont le PC fait tourner la partie « officielle » (le serveur) tout en jouant. |
| **Invité** (client) | Un joueur qui se connecte à l'hôte : il envoie ses touches et affiche ce que l'hôte lui renvoie. |
| **Tick** | Un pas de simulation : 60 par seconde (ADR-0006). Chaque touche et chaque état porte son numéro de tick. |
| **Emplacement** (slot) | Le numéro du joueur dans la partie (1 à 4), donné par l'hôte. Le hasard, le portefeuille, les offres y sont rangés. |
| **RPC** | « Appel à distance » : une fonction qu'une machine demande d'exécuter sur une autre (outil intégré à Godot). |
| **ENet** | La bibliothèque réseau intégrée à Godot (UDP, gratuite). Premier transport du projet. |
| **Instantané** (snapshot) | Photo compacte de l'état du jeu (positions, PV…) envoyée par l'hôte 20 fois par seconde. |
| **Réplique** | Chez l'invité, un ennemi (ou une gemme…) qui ne pense pas : il est seulement placé là où l'hôte le dit. |
| **Interpolation** | L'invité affiche les autres entités un peu « en retard » (100 ms) en glissant entre deux instantanés : mouvement fluide. |
| **Prédiction** | L'invité fait bouger **son** héros tout de suite, sans attendre l'hôte, avec le même code que l'hôte. |
| **Réconciliation** | Quand l'instantané de l'hôte arrive, l'invité corrige son héros s'il s'est trompé, en rejouant ses dernières touches. |
| **Désynchronisation** | Deux joueurs ne voient plus la même partie (un ennemi mort chez l'un, vivant chez l'autre). Le pire bug réseau. |
| **Empreinte d'état** (hash) | Un nombre calculé chaque seconde à partir des ennemis vivants et de leurs PV ; deux empreintes différentes = désynchronisation prouvée. |
| **Ping / RTT** | Temps d'aller-retour d'un message (ex. 60 ms). |
| **Perte** | Pourcentage de messages qui n'arrivent jamais (ex. 2 % en Wi-Fi moyen). |
| **Gigue** | Variation du ping d'un message à l'autre ; le **tampon de gigue** de l'hôte attend 3 ticks pour l'absorber. |
| **NAT / CGNAT** | La box Internet cache les PC de la maison : un ami ne peut pas joindre l'hôte sans ouvrir un port. Sous CGNAT (4G, certaines offres), c'est impossible sans relais. |
| **UPnP** | Demande automatique à la box d'ouvrir un port. Marche souvent, pas toujours. |
| **Tailscale / ZeroTier** | Petit logiciel gratuit qui crée un réseau privé entre amis : contourne la box. |
| **clumsy** | Outil Windows gratuit qui ajoute du retard et des pertes à volonté : pour tester « comme sur Internet » sur un seul PC. |
| **Authentification** (poignée de main) | Premier échange : l'invité prouve qu'il a la même version du jeu ; rien d'autre n'est accepté avant. |
| **Essai** (spike) | Une nuit de code jetable pour trancher une question technique avant de s'engager. |

## 1. Vue d'ensemble : les jalons

```
J0 solo à N héros  ─►  J1 deux joueurs en réseau local  ─►  J2 coop 2-4 avec prédiction  ─►  J3 alpha entre amis
 (aucun réseau)          (ENet, sans prédiction)              (jouable sous 100 ms / 2 %)       à distance (IP / Tailscale)
                                                                                                     │
                                                         J5 PVP 2v2 entre amis  ◄──  J4 Steam  ◄─────┘
```

| Jalon | Ce qu'on construit | **« Terminé » = ce que Juan David peut faire et voir** | Nuits | h JD |
|---|---|---|---|---|
| **J0** Préparation solo à N héros, sans réseau | Le jeu sait gérer 2 à 4 héros dans **une seule** partie sur **un seul** PC : emplacements, héros local, caméra, gemmes, morts et réapparitions par héros, offres par joueur, aucune pause qui bloque les autres. Les héros 2 à 4 sont des **bots locaux** pilotés par `submit_input`. | 1) Il lance une partie solo : **rien n'a changé** (mêmes touches, même pause, même écran d'amélioration) et le test d'or le prouve. 2) Il lance la scène de test « coop locale » : il joue son héros, 1 à 3 bots tournent en rond et attaquent ; chacun ramasse ses gemmes, reçoit ses offres (indicateur « ◆ OFFRE ×N [C] »), meurt et réapparaît avec son propre délai ; Échap n'arrête pas la partie. 3) La suite est verte (≥ 1 344 + nouveaux). | 14 (+ 2,5 freins) | 6,5 (+ 2) |
| **J1** Deux joueurs en réseau local | Transport ENet derrière `NetTransport`, connexion par IP, chargement de l'arène synchronisé, authentification avant tout RPC, répliques chez l'invité, instantanés compacts + interpolation + horloge, événements fiables, offres et portefeuille de chaque invité, écran de fin chez l'invité, journal réseau avec **empreinte d'état**, harnais automatique à 2 processus, bots réseau. **Pas encore de prédiction.** | Il lance **deux fenêtres** du jeu sur son PC (ou deux PC chez lui) : « Héberger » et « Rejoindre 127.0.0.1 ». Les deux joueurs font une **tranche rapide** ensemble, voient les mêmes ennemis, coups et gemmes ; chacun choisit ses augments. Une version différente est **refusée avec un message clair**. Le héros de l'invité répond avec un retard sensible (≈ 100 à 200 ms : tampon de l'hôte + attente de l'instantané + trajet), attendu à ce stade. F3 affiche ping, perte, taille des instantanés et « empreintes identiques ». | 22 | 7 |
| **J2** Coop jouable à 2-4 avec prédiction | Essai de rejeu du mouvement, prédiction et réconciliation du héros local (4 kits), boss et événements répliqués, salon simple, HUD des alliés, équilibrage coop, mesures de l'hôte. | Sous **clumsy à 100 ms et 2 % de perte**, son héros d'invité **répond aussi vite qu'en solo** ; il joue une **partie complète** (≈ 27 min) à 2 joueurs + 2 bots réseau avec **0 divergence d'empreinte** ; il voit les PV et les offres en attente de ses alliés ; l'hôte tient 60 images/s avec 60 ennemis et 3 invités. | 19,5 | 11,5 |
| **J3** Alpha entre amis à distance | Reconnexion (60 s, secret), fin propre si l'hôte part + gains de méta gardés à chaque fin de vague, UPnP, build d'alpha multijoueur, notice testeurs, formulaire de bug enrichi, code de partie, enregistrement des entrées, les 3 derniers boss répliqués. | Il fait d'abord une **séance « connexion seule »** de 30 min avec chaque ami ; puis ils jouent ensemble **30 min** avec 0 divergence d'empreinte ; un ami qui coupe son Wi-Fi revient en moins de 60 s ; les bugs arrivent dans le formulaire avec la version (`0.1.0-b4-dNN`), « hôte ou invité » et le journal réseau. | 10,5 (dont 3 de corrections) | 11 |
| **J4** Steam | Essai GodotSteam GDExtension **v4.24** avec l'App ID de test **480**, puis (après Q8) App ID payé (100 $), `SteamTransport`, `SteamLobby`, `SteamIdentity`, invitations, relais Steam, Steam Playtest ou branche bêta. | Un ami **clique sur « Rejoindre la partie »** dans sa liste d'amis Steam, sans IP ni Tailscale ; la mise à jour du jeu arrive toute seule par Steam. | 5 (+ démarches Valve) | 6 |
| **J5** PVP 2v2 entre amis | Règles dans `design/gdd/multijoueur-pvp.md` (écrit le 2026-11-21) : mode **Débordement** recommandé, règles d'équité dans `pvp.json`. Repose sur tout ce qui précède + compensation de latence, filtrage par pertinence, 30 instantanés/s. | Deux équipes de deux amis jouent une partie de Débordement de bout en bout (voir les critères CA-P du GDD PVP). | socle 5 + mode 8 à 9 (estimation du GDD PVP, à confirmer) | ≈ 8 |

**Pourquoi cet ordre.** J0 sans réseau d'abord : c'est la partie la plus sûre (testable seul, sans latence) et elle
supprime les 18 endroits qui figent « joueur 1 » (`etat-des-lieux.md` §4). Le prototype réseau est déjà fait et a mesuré
que le budget tient (22,95 ko/s par invité). Le vrai risque est donc **dans le code du jeu**, pas dans ENet. J1 sans
prédiction ensuite : on vérifie que tout le monde voit la même partie avant d'ajouter la partie la plus délicate (J2),
dont la faisabilité est tranchée par un **essai d'une nuit** avant tout engagement (E18a). Steam après l'alpha : on ne
paie rien tant que la coop ne marche pas entre amis (Q8, recommandation A).

## 2. Étapes détaillées et chiffrées

Conventions : les fichiers cités existent (vérifiés le 2026-11-21) ; les **nouveaux** fichiers ont des noms provisoires
(le `lead-programmer` les fixe à l'implémentation, ADR-0016 « Key Interfaces »), rangés dans un nouveau dossier
`src/net/` pour le réseau. Les tests suivent `tests/README.md` (`[système]_[fonctionnalité]_test.gd`). Ordre des tests :
**d'abord sans réseau** (fonctions pures, codec, `SlotRegistry`, `FakeTransport`, plusieurs héros dans une même scène),
**ensuite** deux processus (harnais E10b).

**Quatre constats de code qui pèsent sur tout le plan** (vérifiés) :

1. **Deux horloges.** La simulation de chaque héros tourne dans **son propre** `player.gd::_physics_process` avec
   **son propre** compteur `_sim_tick` (`player.gd:401-402`), distinct de `MatchServer.tick` (`match_server.gd:206`).
   L'ordre d'exécution des deux `_physics_process` dépend aujourd'hui de la place des nœuds dans l'arbre (aucun
   `process_physics_priority` dans `src/`). Un héros sans entrée reçoit une trame **vide** (`_next_frame`, `:393-398`),
   alors qu'ADR-0015 §4 demande de **répéter la dernière entrée**. → E02a.
2. **Le mouvement n'est pas une fonction pure.** `hero_movement.gd` ne contient que des calculs statiques (direction,
   bornes de vitesse) ; le déplacement réel est `move_and_slide()` d'un `CharacterBody3D` sous Jolt (`player.gd:411`,
   `:473`). On ne peut pas « rejouer 10 trames » sans le moteur physique. → essai E18a avant toute prédiction.
3. **Le hasard refuse l'invité.** `Rng.stream()` fait `push_error` et renvoie `null` hors autorité (`rng.gd:77-79`) :
   tout code de gameplay exécuté chez l'invité (vagues, IA, butin, boss) plante. Il est appelé dans **18 fichiers** :
   `combat.gd`, `item_database.gd`, `drop_tables.gd`, `rift_director.gd`, `event_director.gd`, `event_rules.gd`,
   `boss_rules.gd`, `boss_attack_selector.gd`, `boss_base.gd`, `mere_crachat.gd`, `contremaitre.gd`,
   `grand_recycleur.gd`, `astrarique.gd`, `match_server.gd`, `enemy_base.gd`, `enemy_ranged.gd`, `wave_manager.gd`,
   `spawn_placer.gd`. Chacun doit être coupé en mode réplique. → E13a.
4. **La pause est éparpillée** : 27 lignes touchent `get_tree().paused` ou `Engine.time_scale` dans `src/` (liste en
   E06a). Bonne nouvelle : aucun ralenti global n'existe en jeu (le hit-stop de `feedback_service.gd:203-223` ne fige
   que l'affichage, la simulation continue) ; `hud.gd:472` et `:478` remettent `Engine.time_scale` à 1 seulement avant
   de recharger une scène depuis l'écran de fin.

### J0 — Préparation solo à N héros, sans réseau

| # | Étape | Nuits | h JD | Dépend de · question |
|---|---|---|---|---|
| E00 | Test d'or du solo | 1 | 0 | — · aucune |
| E01a / E01b | Freins de puissance : modèle d'équilibrage, puis chiffres | 0,5 + 2 | 2 | — · **Q1** pour E01b |
| E02a | Ordre des ticks, `submit_input`, dernière entrée répétée | 1 | 0 | E00 · aucune |
| E02b | Emplacement, mode explicite, nouvelle signature de `start()`, bug `local_hero` | 1 | 0,5 | E02a · aucune |
| E03a | N héros créés par le serveur, héros local, caméra | 1 | 0,5 | E02b · aucune |
| E03b | HUD, musique, portefeuille branchés sur le héros local | 1 | 0,5 | E03a · aucune |
| E03c | Gemmes, orbe renvoyé, scène « coop locale » avec bots | 1 | 0,5 | E03a · aucune |
| E04a | Une réapparition en attente par héros, défaite d'équipe | 1 | 0,5 | E03a · aucune |
| E04b | Réanimation par un allié, vies en coop | 1 | 0,5 | E04a · **Q4** |
| E05a | Offres par emplacement côté serveur, Uniques par emplacement | 1 | 0 | E03a · tirage au level-up (GDD Objets R6) |
| E05b | Touche `open_offer` (C / Souris 4 / LB) et indicateur | 1 | 1 | E05a · **Q5** |
| E05c | Bande de cartes sans pause en multi | 1 | 1 | E05b · **Q6** |
| E06a | Audit et passage de toutes les pauses par `set_paused` | 1 | 0,5 | E02b · aucune |
| E06b | Interagir dans `InputFrame`, points d'intérêt à plusieurs, forge par emplacement, abandon d'un joueur | 1 | 0,5 | E06a · forge en coop (question secondaire) |
| E07 | Corrections « joueur 1 » restantes | 1 | 0,5 | E03a · série d'éliminations (question secondaire) |
| | **Sous-total J0** | **14** (+ 2,5) | **6,5** (+ 2) | |

**E00 — Test d'or du solo** (filet de sécurité de J0 et J1)
- Pourquoi : 1 344 tests verts ne prouvent pas que **le déroulé** d'une partie solo est identique ; E02 change en plus
  la signature de `MatchServer.start()` (seul appelant : `wave_manager.gd:128`).
- Nouveaux fichiers : `src/gameplay/player/scripted_input.gd` (bot déterministe : cercle, attaques, dash ; resservira
  pour les bots d'E03c et d'E10c) ; `tests/integration/match/solo_golden_test.gd` ; référence
  `tests/fixtures/solo_golden_fantassin.json`.
- Le test : graine fixe, mutateurs « off », Fantassin piloté par `scripted_input.gd` via `submit_frame` (puis
  `submit_input` après E02a), **2 min simulées** (7 200 ticks) ; compare à la référence `MatchServer.snapshot()`
  (`:647` : tick, kills, réapparitions, relances, forge, statistiques), le nombre d'éliminations, les offres tirées (ids
  et objets), le niveau et l'XP, la position finale du héros arrondie au centimètre.
- Règle : identique à travers E02 à E07. Un écart **voulu** (E01b, plafond d'Uniques) se régénère **explicitement**
  (`--update-golden`, commit séparé qui dit pourquoi).
- Terminé quand : le test passe deux fois de suite, et échoue si on change une valeur de `arena_waves.json` (vu échouer).
  Commande : la suite avec `-a res://tests/integration/match`.

**E01 — Freins de puissance** (utiles en solo ; `multijoueur-pve.md`, recommandations 1 et 3 à 6)
- E01a (sans question) : mettre à jour le modèle `tests/balance/boss_ttk_test.gd` (Failles, Autels, forge, Uniques
  multiples, build optimisé). Aucune donnée changée.
- E01b (après Q1) : `stat_block.gd` lit `soft_cap` et `kind: "haste"` ; `item_database.gd::roll_choices` lit
  `max_per_match` ; données `stats.json`, `loot_items.json`, `arena_waves.json` > `rift`.
- Tests : rendement décroissant au-delà de `soft_cap` ; hâte ; 2e Unique jamais proposée ; `max_stacks` respecté ; boss
  60-90 s dans le build moyen. Le test d'or est régénéré explicitement.
- Terminé quand : suite verte, rapport chiffré avant / après, 2 parties solo de Juan David (« ressenti »).

**E02a — Ordre des ticks et `submit_input(slot, frame)`**
- Code : `match_server.gd::_physics_process` (`:203`) et `player.gd::_physics_process` (`:401`) : fixer
  `process_physics_priority` pour que `MatchServer` passe **avant** les héros ; nouveau
  `MatchServer.submit_input(slot, frame)` qui range la trame au tick serveur ; `player.gd::submit_frame` /
  `_next_frame` (`:389-398`) : file indexée par tick de `MatchServer`, **dernière entrée répétée** si elle manque ;
  `local_input.gd::build_frame` numérote au tick serveur.
- Règle : le **tampon de gigue** (3 ticks, J1) ne s'applique **ni au solo ni au héros de l'hôte** (sinon + 50 ms de
  retard sur les commandes) : leur trame est appliquée au tick même.
- Tests : `match_tick_order_test.gd` (à chaque tick, `MatchServer.tick` est incrémenté avant la simulation des héros) ;
  `submit_input_test.gd` (bon tick ; trame manquante = dernière répétée ; **délai = 0 tick en solo et pour l'hôte**) ;
  test d'or inchangé.
- Terminé quand : suite + test d'or verts. Commande : la suite.

**E02b — Emplacement, mode explicite, `start()`**
- Code : `match_server.gd` : `start()` (`:102`, reçoit le mode `solo` / `coop` / `pvp` et la liste des joueurs ; seul
  appelant `wave_manager.gd:128`), `register_hero()` (`:151`, attribue `slot`), `is_solo()` (`:379`, lit le mode au lieu
  de `_heroes.size() <= 1`), `_hero_for()` (`:390`) ; `player.gd` : propriété `slot` ; `event_director.gd::slot_of`
  (`:143`), `rift_director.gd:169-171`, `enemy_base.gd:742-743` lisent `slot` ; `feedback_service.gd::local_hero`
  (`:239-243`, bug `has_method("is_local")` → `bool(h.get("is_local"))`).
- Tests : `slot` stable si le héros 2 manque ; `is_solo()` faux en coop avec 1 héros inscrit ; `local_hero()` renvoie le
  héros local même s'il n'est pas premier (vu échouer avant la correction).
- Terminé quand : suite + test d'or verts ; une partie solo de Juan David (« rien n'a changé », 30 min).

**E03 — N héros (3 nuits, 3 PR)**
- **E03a** : `match_settings.gd` (`hero` unique → `players: [{slot, hero_id, is_local}]`) ; `arena.tscn:83` (nœud
  `Player` posé à la main) et `wave_manager.gd:134` (`get_node("Player")`) ; `levelup_ui.gd:47` (`$"../Player"`) ;
  `player.gd:284-288`, `:311` (`is_local`), `:109` (caméra : seule celle du héros local est courante).
  Terminé quand : une scène de test à 2 héros démarre, la caméra courante est celle du héros local (test d'intégration).
- **E03b** : les 8 `get_first_node_in_group("player")` (`hud.gd:80`, `hud_extra.gd:47`, `hud_sheet.gd:25`,
  `hud_danger.gd:19`…), `music_service.gd:142-150`, `wallet_bar.gd:13` branchés sur le héros local.
  Terminé quand : test « le HUD montre les PV du héros local quand il n'est pas premier » ; captures solo avant / après identiques.
- **E03c** : `xp_gem.gd:19`, `:36-50` (héros vivant le plus proche ; vitesses 45 / 32 dans `progression.json`) ;
  `enemies/projectile.gd:41`, `:122-126` (orbe renvoyé crédité au bon héros) ; scène
  `src/levels/arena/coop_local_test.tscn` (1 héros joueur + 1 à 3 bots `scripted_input.gd`).
  Terminé quand : test « chaque héros ramasse ses gemmes » ; 4 héros pendant 10 min simulées sans erreur ; capture de la
  scène dans `production/qa/evidence/` ; Juan David la lance (30 min).

**E04 — Mort et réapparition par héros**
- **E04a** (sans question : le bug « la 2e mort écrase la 1re » existe quelle que soit la règle) :
  `match_server.gd::_on_hero_died` (`:263`), `_tick_respawn` (`:282`), `_respawn_ticks` / `_respawn_hero` (`:91-92`) →
  une attente par emplacement ; `match_math.gd::team_wiped` reçoit « vivant / mort / déconnecté » (règle M2 du GDD
  coop) ; `hud_extra.gd:47-49`, `:181-183` (compte à rebours par héros).
  Tests : deux morts pendant la même attente reviennent toutes les deux ; défaite si aucun héros connecté n'est vivant ;
  `match_math_test.gd` vert. Terminé quand : suite + test d'or verts.
- **E04b** (après Q4) : `coop_respawn_seconds` enfin appelé (`min(5 + 0,5 t ; 20)`), bloc `revive` dans
  `arena_waves.json` ; nouveaux `src/gameplay/match/revive_rules.gd` (fonctions pures M3-M5) et `revive_marker.gd`
  (stèle). Tests : pause du compteur 0,5 s sous les coups, remise à zéro hors rayon, + 1,5 s par réanimation reçue,
  plafond 6 s. Terminé quand : scène coop locale, Juan David relève un bot (30 min).

**E05 — Offres par joueur (3 nuits, 3 PR)**
- **E05a** : `match_server.gd::open_offer()` (`:413`) tire **à la montée de niveau** et range dans
  `OfferLedger.open_offers(slot)` (existe déjà) ; `offer_open` (`:70`) par emplacement ; `rerolls_left()` /
  `try_reroll()` (`:365-373`) par emplacement ; `item_database.gd:56`, `:58` (`"uniques:1"` en dur → flux de
  l'emplacement) ; `wave_manager.gd:157-166`, `:633-635` (offres de boss pour chaque emplacement) ;
  `levelup_ui.gd:17` (`SLOT := 1` → emplacement du héros local), `_open_next()` (`:311-346`, ne tire plus à
  l'ouverture). Tests : AM-02 (mêmes cartes ouvertes tout de suite ou 60 s plus tard) ; les Uniques du joueur 2 ne
  décalent pas celles du joueur 1 ; en solo, `uniques:1` inchangé (test d'or vert).
- **E05b** (après Q5) : `settings_model.gd` (actions `open_offer`, `offer_prev`, `offer_next`, `offer_reroll`, déjà
  prévues par ADR-0010) ; `levelup_ui.gd::open_action()` (`:170`) ; indicateur `src/ui/offer_indicator.gd`.
  Tests : AM-08 (la touche affichée est la touche liée). Captures clavier et manette.
- **E05c** (après Q6) : mode « bande » ajouté à `levelup_ui.gd` (pas un second écran) ; `look_*` suspendu à la manette
  pendant l'offre. Tests : AM-01, AM-03 à AM-07, AM-09 ; **AM-12 (solo inchangé, CA-01)**. Captures.
- Terminé quand (E05) : scène coop locale, Juan David ouvre ses offres au clavier et à la manette (2 h en tout).

**E06 — Pause et interactions par le serveur**
- **E06a — audit** (`grep -rn "paused\|time_scale" src`, 27 lignes ; une décision par ligne) :

| Lignes | Ce qu'elles font | Décision |
|---|---|---|
| `pause_menu.gd:66` (+ `:74`, `:117`, `:131`, `:178`) | Met en pause sans condition | Passer par `MatchServer.set_paused` ; en multi, menu par-dessus sans pause. |
| `forge_shop.gd:130`, `:142` (+ tests `:112`, `:128`) | Pause directe | `set_paused` ; sans pause en multi (E06b). |
| `merchant_shop.gd` (`_paused_by_shop`, `:52-66`) | Pause si ≤ 1 héros | `set_paused` (même résultat, décidé par le mode). |
| `levelup_ui.gd:333`, `:478` | Déjà `set_paused` | Rien ; `:480` (repli direct) passe aussi par le serveur. |
| `hud.gd:472-473`, `:478-479` | Écran de fin : remet `time_scale` et la pause, puis recharge la scène ou va au hub | En multi : seul l'hôte relance ; l'invité retourne au menu ou au salon (E16b). |
| `hub.gd:62`, `:543`, `:622`, `:630`, `:682`, `:698` | Pause du hub | Rien : le hub reste solo. |
| `hub_station.gd:92`, `tutorial.gd:234`, `hud_danger.gd:25` | Lisent seulement la pause | Rien (en multi la pause est toujours fausse). |
| `main_menu.gd:73`, `fonderie_test.gd:38` | Remise à zéro | Rien. |
| Ralentis | Aucun `Engine.time_scale` en jeu ; hit-stop seulement visuel et local (`feedback_service.gd:203-223`) ; pas de ralenti de mort | Règle coop : **jamais** de ralenti global ; le hit-stop reste local chez l'invité, déclenché par l'événement « coup » (E15a). |

  Tests : `set_paused(true)` ignoré en coop ; Échap en coop n'arrête pas `MatchServer.tick`. Terminé quand : suite + test
  d'or verts.
- **E06b** : `input_frame.gd` (bit `INTERACT`), `local_input.gd` ; `event_poi.gd:91-105` (un seul `_hero`, lit le
  clavier → tous les héros présents, trame de celui qui appuie) ; `forge_shop.gd:106-113` ; `match_server.gd` :
  `can_use_forge()` (`:457`, refuse dès 2 héros), `forge_hero()` (`:500`, `_heroes[0]`), `_forge` (`:95` → une forge par
  portefeuille), `abandon()` (`:355`, ne termine plus la partie des autres) ; `merchant_shop.gd:164`.
  Tests : deux héros sur l'Autel, seul celui qui appuie déclenche son pacte ; forge utilisable par le héros 2 ;
  `INTERACT` sérialisé par `to_dict` / `from_dict`.

**E07 — Corrections « joueur 1 » restantes**
- Marques de Rouille par héros (`player.gd:1971-2013`, `rust_marks.gd`, état hors du `Label3D`) ; mode `arena_coop_*`
  transmis au profil (`match_server.gd:133-134`) ; résumé de fin par joueur (`hud.gd:460-479`, `hud_end_screen.gd`) ;
  constantes `T_coop` / `T_pvp` dans les données ; série d'éliminations (`match_server.gd:228-258`) selon la réponse.
- Tests : deux Fantassins sur le même ennemi gardent chacun leurs marques ; une partie coop n'écrit rien dans le profil
  (`tests/unit/profile/profile_v2_test.gd` vert).

### J1 — Deux joueurs en réseau local (sans prédiction)

| # | Étape | Nuits | h JD | Dépend de · question |
|---|---|---|---|---|
| E08 | ADR acceptés, budget réseau, `net.json` | 0,5 | 0,5 | — · **Q0**, décision 5 de `technique.md` |
| E09a | `SlotRegistry` | 1 | 0 | E08 · Q10 (valeur réglable) |
| E09b | `NetSession`, `OfflineTransport`, `FakeTransport` | 1 | 0 | E09a, E02b · aucune |
| E10a | ENet, connexion par IP, chargement et démarrage synchronisés, graine chez l'invité | 1,5 | 1 | E09b · aucune |
| E10b | Harnais automatique à 2 processus | 1 | 0 | E10a · aucune |
| E10c | Bots réseau | 1 | 0 | E10b, E03c · aucune |
| E11a | Poignée de main versionnée, `auth_callback` | 1 | 0,5 | E10a · aucune |
| E11b | Vérification de l'expéditeur, limites, secret de 128 bits | 1 | 0 | E11a · aucune |
| E12 | Codec d'instantanés compact | 1 | 0 | E08 · aucune |
| E13a | Audit `Rng.stream` et mode invité sans erreur | 1 | 0 | E10a · aucune |
| E13b | Ennemis en répliques (IA et physique coupées) | 2 | 0,5 | E13a, E12 · aucune |
| E13c | Projectiles, gemmes, butin en répliques | 1 | 0 | E13b · aucune |
| E13d | Héros distants : statuts, effets actifs, recharges, ultime, marques | 1 | 0,5 | E13b · aucune |
| E13e | Empreinte d'état par seconde | 0,5 | 0 | E13b · aucune |
| E14a | Essai : comment accélérer l'horloge de l'invité | 1 | 0 | E13b · aucune |
| E14b | `NetClock` et tampon de gigue | 1 | 0 | E14a · aucune |
| E15a | Événements fiables : coups, morts, tirs, impacts | 1 | 0,5 | E13b · aucune |
| E15b | Gemmes, butin, phases, offres ; sons spatialisés et effets d'objets déclenchés par événement | 1,5 | 0 | E15a · aucune |
| E16a | État par emplacement de l'invité (offres, portefeuille, inventaire) | 1,5 | 1 | E15b, E05a · aucune |
| E16b | Écran de fin chez l'invité | 0,5 | 0 | E16a · aucune |
| E17 | Journal réseau et écran F3 | 1 | 0,5 | E13e · aucune |
| | Validation J1 (deux instances, deux PC, tranche à 2, refus de version) | — | 2 | E08-E17 |
| | **Sous-total J1** | **22** | **7** | |

**E08 — Porte d'entrée.** ADR-0015 / 0016 → `Accepted` (après lecture par Juan David) ; budget d'ADR-0006
(Performance Implications, « < 64 kbit/s ») et `control-manifest.md` l. 63 mis à jour d'après la mesure (≈ 25 ko/s) ;
`architecture.md`, `tr-registry.yaml` ; nouveau `assets/data/net.json` (port, `auth_timeout_s`, `reconnect_grace_s`,
`timeout_min_ms`, `timeout_max_ms`, fréquences, `host_upload_share`, `jitter_buffer_ticks`, `interp_delay_ms`,
`time_dilation_max`, `rewind_max_ms`) déclaré dans `data_manifest.json`. Relire
`docs/engine-reference/godot/modules/networking.md` (`auth_callback`, `complete_auth`, `set_timeout`, `UPNP` en 4.7 :
« à vérifier »). Terminé quand : `net.json` chargé avec ses plages testées ; ADR au statut `Accepted`.

**E09 — Connexion testable sans réseau.**
- E09a : `src/net/slot_registry.gd` ; tests `tests/unit/net/slot_registry_accept_test.gd` (un client accepté reçoit un
  emplacement ; 4e invité refusé), `slot_registry_sender_test.gd` (expéditeur inconnu = −1, ignoré et compté),
  `slot_registry_rejoin_test.gd` (bon secret dans le délai **en ticks** = même emplacement ; mauvais secret refusé ;
  délai dépassé = parti).
- E09b : `src/net/net_session.gd`, `net_transport.gd`, `offline_transport.gd` (le solo démarre par lui, comme
  aujourd'hui `OfflineMultiplayerPeer`), `fake_transport.gd` (pair en mémoire qui sait retarder et perdre les envois
  **non fiables**) ; `main_menu.gd` et `hub.gd` lancent la partie par `NetSession`. Test `fake_transport_test.gd`.
- Terminé quand : `-a res://tests/unit/net` vert ; suite + test d'or verts.

**E10 — ENet, chargement synchronisé, harnais, bots.**
- **E10a** : `src/net/enet_transport.gd`, `direct_lobby.gd`, `input_channel.gd` (3 dernières trames par paquet, canal 2,
  mesuré à 2,6 ko/s) ; lancement par arguments (`--net=host`, `--net=join:127.0.0.1`) puis deux boutons provisoires dans
  `main_menu.gd`. **Démarrage synchronisé** (oublié de la v1) : l'hôte envoie `{graine, mode, joueurs}` ; l'invité
  appelle `Rng.begin_match(graine)` (ADR-0015 §3 : il ne tire jamais dans les flux de gameplay), charge l'arène,
  signale « prêt » ; l'hôte lance le tick 0 quand tous sont prêts ; un invité qui ne répond pas en 20 s est renvoyé au
  menu. Héros distant piloté par les trames reçues.
- **E10b — harnais automatique** (la CI est en panne et deux processus ne se testent pas dans un seul test GdUnit4) :
  `tools/net/run_two.sh` lance un hôte et un invité sans écran (comme `prototypes/reseau-2-instances/run.sh`), joue un
  scénario scripté de N secondes, et rend un verdict lu dans les journaux (connexion, empreintes identiques à partir
  d'E13e, débit). Essai, dans la même nuit, de deux `SceneMultiplayer` dans un seul processus de test (chacun sur sa
  branche de scène) : s'il marche, les tests d'intégration réseau vont dans `tests/integration/net/` ; sinon ils passent
  par `run_two.sh`. Terminé quand : `tools/net/run_two.sh connect 10` affiche « OK » et échoue si l'invité a une autre
  `data_version` (vu échouer).
- **E10c — bots réseau** (remontés de J2) : option `--bot` (le bot `scripted_input.gd` d'E00) ; `tools/net/run_bots.sh`
  (1 hôte + 3 bots). Sert dès J1 pour tester à 4 avec une seule personne.

**E11 — Sécurité de l'hôte** (bloquant avant Internet, `technique.md` §3.2 bis).
- E11a : `src/net/handshake.gd` (fonctions pures : « bonjour » dont le premier champ est la version du protocole, puis
  `data_version`, `content_hash`, `gen_version`, `version_id` de `build_info.gd`) ; `auth_callback` + `auth_timeout` ;
  aucun RPC avant `complete_auth`. Tests : `handshake_compat_test.gd` ; par le harnais : un client de version différente
  est refusé **avant** tout RPC, un RPC envoyé avant `complete_auth` n'est pas exécuté.
- E11b : chaque requête de `match_server.gd` (`request_offer_choice`, `request_reroll`, `request_spend`, forge…) reçoit un
  emplacement **vérifié** par `SlotRegistry.slot_for_sender`, jamais un identifiant de pair ;
  `allow_object_decoding = false`, `create_server(port, 3)`, `refuse_new_connections` en partie ; limites de débit
  (ADR-0015 §11) ; `src/net/host_secret_identity.gd` (`Crypto.generate_random_bytes(16)`, jamais `Rng`).

**E12 — Codec d'instantanés.** `src/net/snapshot_codec.gd`, `net_ids.gd` (identifiant réseau 16 bits). Tests
`tests/unit/net/snapshot_codec_test.gd` : aller-retour ; erreur de position ≤ 2 mm ; 4 héros + 60 ennemis + 30
projectiles < 1 200 octets ; instantané de tick ≤ au dernier appliqué **jeté** ; position hors plage bornée (piège vu
par le prototype).

**E13 — Répliques chez l'invité** (5,5 nuits, **2 PR** : E13a-b puis E13c-e)
- **E13a — audit du hasard** : les 18 fichiers qui appellent `Rng.stream` (constat 3) ; pour chacun, le chemin coupé en
  mode invité (vagues et `spawn_placer.gd` : rien n'apparaît ; IA ennemie et boss : pas de décision ; butin, événements,
  `combat.gd` : pas de tirage). Le mode invité s'appuie sur `Rng.is_authority()` (déjà testé dans 11 fichiers) plutôt
  que sur un second drapeau. Test : `client_mode_no_error_test.gd` — **arène instanciée en mode invité
  (`Rng.authority_override = 0`), 60 s simulées : 0 `push_error`**.
- **E13b — ennemis** : `enemy_base.gd` (775 l.) et les 16 fichiers de `src/gameplay/enemies/` (dont `enemy_ranged.gd`,
  `tank.gd`, `petard.gd`, `hazard.gd`, `enemy_animator.gd` qui reçoit l'état d'attaque) : IA et physique coupées,
  position et état venus de l'instantané. Nouveaux : `src/net/snapshot_sender.gd` (hôte, 20 /s, encodé **une fois**
  pour tous les invités), `snapshot_receiver.gd`, `interpolation_buffer.gd`, `replica_spawner.gd` (apparitions et
  disparitions dans l'ordre, ADR-0015 §9). Tests : `interpolation_buffer_test.gd` (position entre deux instantanés ;
  perte d'un instantané sans à-coup) ; harnais : même nombre d'ennemis vivants à chaque seconde, positions à < 5 cm.
- **E13c — projectiles, gemmes, butin** : `enemies/projectile.gd` (trajectoire calculée depuis l'événement « tir »),
  `xp_gem.gd`, `loot_pickup.gd`.
- **E13d — héros distants** (oublié de la v1) : position, animation, et l'**état qui se voit** : statuts et effets
  actifs (champ de bits), bouclier, recharges, jauge d'ultime (`ultimate_gauge.gd`), marques de Rouille (E07) ; le
  format « héros ≈ 26 octets » de `technique.md` §4 le prévoit.
- **E13e — empreinte d'état** (critère objectif de désynchronisation) : chaque seconde, hôte et invité calculent une
  empreinte des **identifiants des ennemis vivants et de leurs PV arrondis** (et du nombre de gemmes), notée dans le
  journal ; le harnais et F3 comparent. Test unitaire : deux états égaux → même empreinte ; un ennemi en plus → autre
  empreinte.
- Terminé quand : `tools/net/run_two.sh tranche 600` (10 min) : 0 `push_error`, 0 divergence d'empreinte.

**E14 — Horloge.**
- **E14a — essai** (question ouverte qui porte tout J2) : comment l'invité vit-il « 5 % plus vite » sans
  `Engine.time_scale` (écarté par ADR-0011) ? Deux pistes à mesurer : faire varier `Engine.physics_ticks_per_second`
  (ex. 57 à 63) ou garder 60 Hz et laisser `NetClock` sauter ou doubler un tick de temps en temps. Critère : la piste
  retenue ne change rien chez l'hôte ni en solo, et la simulation reste en ticks entiers.
- **E14b** : `src/net/net_clock.gd` (fonctions pures : avance `ceil((RTT/2 + gigue) / 16,7 ms) + 1` ticks, correction
  ≤ `time_dilation_max`, saut seulement au-delà d'un seuil) ; tampon de gigue de 3 ticks chez l'hôte, **pour les invités
  seulement** (E02a). Tests `net_clock_test.gd` (aucun appel à `Engine.time_scale`).

**E15 — Événements fiables groupés** (canal 0, un RPC par instantané ; `src/net/event_batch.gd`, `event_relay.gd`)
- **E15a** : coups (chiffres de dégâts), morts, tirs et impacts, depuis `Combat.events()` (`hit_landed`, `killed`) ;
  chez l'invité, `feedback_service.gd` déclenche les effets **locaux** (particules, traînées, secousses, hit-stop
  visuel, ADR-0005). Tests : codec d'un lot ; ordre conservé ; harnais : même chiffre de dégâts des deux côtés.
- **E15b** : gemmes (apparue / ramassée), butin, phases, offres (`rpc_id` vers le seul joueur concerné) ; **sons
  spatialisés** joués à la position de l'événement (`audio_service.gd`, auditeur = caméra du héros local) ; **effets
  d'objets** déclenchés chez l'hôte (effets `special` lus par `player.gd`, ex. `special_count("vampire_kill")`
  `:1478` ; explosions de `finisher_explosif`) et rejoués visuellement chez l'invité par l'événement, jamais recalculés.

**E16 — État de l'invité.**
- **E16a** : son portefeuille, son inventaire, ses offres en attente, ses relances, son niveau et son XP (valeurs
  rares : `MultiplayerSynchronizer` permis pour elles) ; `src/net/slot_state_sync.gd` ; `levelup_ui.gd::_pick`
  (`:455`), `_reroll` (`:444`), `_server()` (`:368`) envoient des requêtes ; `wallet_bar.gd`, `hud_sheet.gd:136`,
  `merchant_shop.gd:164`, `forge_shop.gd`. Harnais : l'invité monte de niveau, choisit ; l'objet apparaît chez les deux ;
  un second envoi est refusé (`already_resolved`).
- **E16b — écran de fin chez l'invité** (oublié de la v1) : `match_ended` relayé ; résumé de l'invité ; « Rejouer »
  réservé à l'hôte (retour au salon), l'invité retourne au menu (`hud.gd:472-479`).

**E17 — Journal et F3.** `src/net/net_log.gd` (ne pas nommer une méthode `log`, conflit vu par le prototype),
`src/ui/net_debug_overlay.gd` ; `user://logs/` : une ligne par seconde (ping, perte, octets par seconde, taille des
instantanés, trames répétées, empreinte, refus avec motif) ; « Signaler un bug » joint le nom du journal.

### J2 — Coop jouable à 2-4 avec prédiction

| # | Étape | Nuits | h JD | Dépend de · question |
|---|---|---|---|---|
| E18a | **Essai** : rejouer 10 trames du mouvement | 1 | 0 | J1 · aucune |
| E18b | Durées du héros en ticks | 1 | 0,5 | E18a · aucune |
| E19a | État de mouvement copiable (Fantassin) | 1,5 | 0 | E18b · aucune |
| E19b | Prédiction et réconciliation du Fantassin | 2 | 1 | E19a, E14b · aucune |
| E19c | Brèche (charge) | 1 | 0,5 | E19b · aucune |
| E19d | Sévère et Demain-9 | 1,5 | 1,5 | E19b · aucune |
| E20a | Autel, Marchand Louche, Faille répliqués | 1,5 | 0,5 | E15b, E16a · aucune |
| E20b | Boss : socle commun (phases, télégraphes, zones, œufs) | 2 | 0,5 | E15b · **Q3** (règles), équipe boss |
| E20c | Un boss complet pour l'alpha 1 (tranche rapide) | 1 | 0 | E20b · équipe boss |
| E21 | Équilibrage coop (données) | 1 | 1 | E03c · **Q2**, **Q3** |
| E22 | HUD des alliés, couleur de joueur | 2 | 1 | E13d, E16a, E04a · aucune |
| E23 | Salon simple | 2,5 | 1 | E11b, E16a · aucune |
| E25 | Performances de l'hôte, repli à 15 /s | 1,5 | 1 | E10c, E17 · aucune |
| | Validation J2 (clumsy, partie complète à 2 + 2 bots) | — | 3 | E18-E25 |
| | **Sous-total J2** | **19,5** | **11,5** | |

**E18a — Essai de rejeu** (bloquant pour la suite de J2 ; code jetable dans `prototypes/rejeu-mouvement/`)
- Question : peut-on rejouer 10 trames d'un héros pour corriger sa position ? Deux pistes, mesurées sur l'arène de
  test (obstacles bas, Fonderie) :
  1. **Rejeu physique** : un « corps fantôme » `CharacterBody3D` (mêmes formes de collision) replacé à l'état confirmé,
     puis `move_and_slide()` appelé 10 fois dans le même tick ; vérifier que Jolt l'accepte et le coût (≤ 0,3 ms visé).
  2. **Mouvement pur** : `HeroMotion.step(state, frame, dt) -> state` (sol plat, murs et obstacles bas en formes
     simples), le même code chez l'hôte et l'invité ; plus simple à tester, mais il faut qu'il reproduise
     `move_and_slide` à < 5 cm près sur l'arène réelle.
- Sortie : une page de résultats (écart de position, coût par rejeu) et **une décision**, notée dans ADR-0015 :
  piste 1, piste 2, ou **repli** « mouvement confirmé par l'hôte » pour les gestes qui résistent (R2). Si le repli
  s'applique à tout le mouvement, J2 change de nature : la réactivité de l'invité serait limitée par son ping, à
  signaler à Juan David avant de continuer.
- Estimation d'E19 selon la décision : piste 2 ou 1 sans surprise = 6 nuits (chiffrées ci-dessus) ; piste 1 avec
  ajustements = 8 nuits.

**E18b — Durées en ticks** : `player.gd:418-430` (`_dash_cooldown_left`, `_skill_cooldown_left`, `_riposte_left`,
`_ult_windup_left` en secondes × `delta`), `hero_dash.gd`, `hero_moves.gd`, `roster_kit.gd::tick(delta)`. Tests :
`tests/unit/controller/`, `tests/unit/heroes/`, `tests/integration/heroes/` verts ; mêmes entrées ⇒ mêmes ticks de
recharge ; test d'or vert. Juan David : ressenti inchangé (30 min).

**E19 — Prédiction et réconciliation** (6 nuits, 4 PR ; ADR-0015 §6 : seul le héros local est prédit, seulement son
mouvement — déplacement, saut, dash, déplacements spéciaux ; dégâts toujours décidés par l'hôte)
- **E19a** : sortir l'état de mouvement de `player.gd` (2 191 l.) dans `src/gameplay/player/hero_motion_state.gd`
  (copiable) ; `snapshot_codec.gd` porte « dernier tick d'entrée traité » par héros. Test : copier / restaurer l'état
  redonne la même position au tick suivant.
- **E19b** : `src/net/prediction.gd` (historique des entrées et des états, rejeu depuis l'état confirmé, correction
  douce sous 0,5 m, téléportation au-delà) pour le Fantassin. Tests sans réseau : rejouer 10 entrées depuis un état
  confirmé redonne la même position ; sous `FakeTransport` à 100 ms / 2 % : écart moyen < 10 cm, aucune téléportation
  en ligne droite. Juan David : ressenti sous clumsy (1 h).
- **E19c** : Brèche (charge du dash, `player.gd` `ram_input`).
- **E19d** : Sévère (`severe_crescents.gd`) et Demain-9 (`demain_kicks.gd`). Un kit qui n'est pas prêt est grisé dans
  le salon de l'alpha plutôt que de la retarder.

**E20 — Boss et événements répliqués** (chaîne critique de l'alpha ; 4 boss = 2 712 lignes dans
`src/gameplay/bosses/`)
- **Responsable** : l'**équipe boss** (`bs-team-boss`) pour E20b, E20c et E20d ; ce plan ne modifie pas ce dossier.
  **Date cible** : E20b et E20c livrés avant la fin de J2 (≈ 28 mars 2027, section 6.2) ; à confirmer au point de
  contrôle de J1, en tenant compte de la refonte des boss en cours.
- **E20a** : `event_director.gd`, `event_poi.gd`, `rift_director.gd` (récompense de chaque héros vivant,
  `:129-146`), `merchant_shop.gd`. Harnais : la Faille donne une offre à chaque héros vivant ; deux joueurs au Marchand
  achètent chacun pour soi.
- **E20b** : `boss_base.gd`, `boss_zones.gd`, `boss_egg.gd`, `boss_attack_selector.gd`, `boss_stagger.gd` en mode
  invité (pas de tirage, constat 3) ; types d'événements datés au tick (`src/net/boss_events.gd`). Harnais : un
  télégraphe apparaît chez l'invité au même tick (± 1 instantané).
- **E20c** : un boss complet pour l'alpha 1 ; la « Tranche rapide » de l'alpha 1 force ce boss (aujourd'hui
  `final_boss: "random"` dans `arena_waves.json`).
- **E20d** (en J3, avant les parties complètes de l'alpha) : les autres boss (1,5 nuit).
- Les attaques « par héros » et « de groupe » (Q3 = A) sont un autre chantier boss (E34, hors chemin critique).

**E21 — Équilibrage coop** (après Q2, Q3) : `wave_composer.gd::health_multiplier`, `insert_elites` ;
`match_server.gd::roll_drops` (`:605`) ; `arena_waves.json`, `bosses.json` > `coop`, `currencies.json`. Tests
`wave_compose_test.gd`, `boss_schedule_test.gd` mis à jour ; charge par joueur 1,0 à 1,1.

**E22 — HUD des alliés** : `hud.gd`, `hud_extra.gd`, `hud_end_screen.gd`, `combat_hud_model.gd`, `hud.json` ; nouveau
`src/ui/hud_allies.gd` (portrait, PV, état mort / délai / déconnecté, « ◆2 » offres en attente, couleur de joueur hors
rouge et vert acide, stèle au bord de l'écran). Captures à 2 et 4 joueurs dans `production/qa/evidence/` (obligatoire
pour une story UI).

**E23 — Salon simple** (dans les menus, pas dans le hub 3D) : « Héberger » (affiche l'adresse et le port), « Rejoindre »
(champ adresse), liste des joueurs, choix du héros, « Prêt », lancement par l'hôte (graine, mode, difficulté) ;
`main_menu.gd`, `match_settings.gd`, `fr.po` ; nouveau `src/ui/lobby_screen.gd`. Harnais : l'hôte lance quand tous sont
prêts ; un invité qui part libère sa place.

**E25 — Performances de l'hôte** : `/perf-profile` à 60 ennemis + 3 bots réseau (ADR-0012 : simulation 3 ms, encodage
< 0,3 ms par envoi) ; repli automatique à 15 /s si le montant dépasse `host_upload_share` × débit mesuré ; mesure
retenue dans `production/qa/`. Juan David : une partie en hôte sur son PC (1 h).

### J3 — Alpha entre amis à distance

| # | Étape | Nuits | h JD | Dépend de · question |
|---|---|---|---|---|
| E26 | Reconnexion | 2 | 1 | J2 · **Q10** |
| E27 | Départ de l'hôte, gains gardés à chaque fin de vague | 1 | 0,5 | E26 · **Q7**, décision 7 de `technique.md` |
| E28 | UPnP et messages de connexion | 1 | 0,5 | E23 · **Q9** |
| E29 | Build d'alpha multijoueur, notice, formulaire, code de partie, enregistrement des entrées | 2 | 1 | E23, E26, E27 · **Q9** |
| E20d | Les autres boss répliqués | 1,5 | 0 | E20b · équipe boss |
| E30 | Corrections après les premiers retours (réserve) | 3 | — | alpha 1 |
| | Séances « connexion seule » (30 min par ami) | — | 2 | E29 |
| | Sessions d'alpha (1 à 2 joueurs puis 2 à 4, tri des retours) | — | 6 | E29 |
| | **Sous-total J3** | **10,5** | **11** | |

**E26 — Reconnexion** : délai de grâce (60 s si Q10 = A, `net.json` > `reconnect_grace_s`), héros passif et
invulnérable, portefeuille et offres gardés ; reconnexion par (emplacement, secret) ;
`MatchServer.slot_snapshot(slot)` (`snapshot()` `:647` ne suffit pas ; base : `player.gd::save_state` `:2166`) +
image complète des entités en fiable ; écran `src/ui/reconnect_overlay.gd` ; `set_timeout` 3 000 / 8 000 ms ;
`boss_base.gd:337-340` et `wave_manager.gd:519-520` comptent N « connectés » ou « inscrits » selon Q10. Harnais : couper
l'invité 20 s puis revenir = même emplacement, mêmes objets, même offre ouverte (AM-10) ; après le délai = parti.

**E27 — Départ de l'hôte** : `match_server.gd::end_match` (`:321`), `abandon()` ; `profile_service.gd:458-472`
(aujourd'hui rien n'est écrit pour une partie multi) ; précision d'ADR-0009 / ADR-0011 (une seule écriture à
`match_ended` aujourd'hui ; le solo la garde). Harnais : l'hôte quitte → écran de fin et gains gardés chez l'invité ;
processus de l'hôte tué → gains de la dernière vague gardés.

**E28 — UPnP** : `src/net/upnp_helper.gd` (`discover()` dans un `Thread`, redirection à durée finie supprimée en
quittant, adresse privée ou CGNAT 100.64.0.0/10 → « Connexion directe impossible : utilisez Tailscale ») ; délai de
connexion de l'invité limité à 8 s avec message clair. Test : classement d'une adresse. Essai réel chez Juan David.

**E29 — Build d'alpha multijoueur** : `tools/release/build_alpha.sh` (existe ; exporte le préréglage « Windows Desktop »
d'`export_presets.cfg`, qui existe aussi) ; `alpha.json` build 4 ; `README-testeurs.txt` (section « Jouer ensemble ») ;
formulaire enrichi ; **code de partie** (graine + version) à l'écran de fin ; `src/net/input_recorder.gd` et
`tools/net/replay.sh` (≈ 3 Mo pour 20 min ; rejeu fiable sur la même machine seulement, Jolt non garanti entre
machines) ; `project.yaml` > `commands.build` (encore `[TO BE CONFIGURED]`). Terminé quand : le zip se lance sur un
second PC Windows et rejoint une partie.

### J4 — Steam

| # | Étape | Nuits | h JD | Dépend de · question |
|---|---|---|---|---|
| E31 | Essai GodotSteam GDExtension v4.24, App ID 480 | 2 | 2 | J3 · aucune |
| E32 | App ID payé, invitations, relais, Steam Playtest ou branche bêta | 3 | 4 (dont ≈ 3 de démarches Steamworks) | E31 · **Q8** |
| | **Sous-total J4** | **5** | **6** | |

- E31 : vérifier que `SteamMultiplayerPeer` est fourni par la GDExtension (sinon l'extension
  `godotsteam/MultiplayerPeer` de même version) ; **jamais** de module pré-compilé en plus ; le solo démarre **sans
  Steam** ; nouveaux `src/net/steam_transport.gd`, `steam_lobby.gd`, `steam_identity.gd` ; `git grep` : aucune classe
  GodotSteam ailleurs. Deux comptes Steam sur deux PC.
- E32 : identité = SteamID de la connexion, jamais déclarée par le client ; « Inviter un ami » dans le salon ; envoi
  des builds (SteamPipe). Délais de validation de Valve non chiffrés.

### J5 — PVP 2v2 entre amis (dernière étape, non détaillée)

Le PVP réutilise tout ce qui précède (hôte, salon, instantanés, prédiction). Ce qu'il ajoute — règles, mode 2v2,
compensation de latence (écart entre ADR-0015 « 120 ms », `technique.md` « 250 ms en coop » et GDD Combat F10
« 150 ms », décision 6 de `technique.md`), filtrage par pertinence (ADR-0015 §8), 30 instantanés/s — est décrit et
chiffré dans `design/gdd/multijoueur-pvp.md`. **Ordre de grandeur provisoire : 8 à 12 nuits et ≈ 8 h de test**, à
remplacer par le chiffrage du GDD PVP. Prérequis : J3 terminé (J4 souhaitable, pas obligatoire).

### Hors chemin critique (à placer quand on veut)

| # | Quoi | Nuits | Pourquoi plus tard |
|---|---|---|---|
| E33 | Simulateur de latence intégré (`MultiplayerPeerExtension`, ne jette que les envois non fiables) | 2 | clumsy suffit pour l'alpha ; `FakeTransport` (E09b) couvre les tests unitaires. |
| E34 | Attaques de boss « par héros » et « de groupe » (Q3 = A) | ≈ 2 par boss | Chantier de l'équipe boss, après la refonte des boss. |
| E35 | Synergies et rôles (provocation de Brèche, S2 à S5 du GDD coop) | 2-3 | Le jeu est jouable sans ; à décider avec la question « Soutien ». |
| E36 | Option « améliorations sans pause » en solo (Q6, plus tard) | 0,5 | Reprend la bande de cartes d'E05c. |

## 3. Ce qu'il faudra changer dans le code existant

### 3.1 Quatre règles pour ne rien casser en solo

1. **Un seul chemin.** Le solo n'a pas de « branche à part » : c'est une partie à **un** emplacement, mode `solo`,
   transport `OfflineTransport`. Le héros solo passe par `submit_input(1, frame)` comme un invité, **sans tampon de
   gigue** ; l'écran d'amélioration lit la file de l'emplacement 1 côté serveur. Ce qui diffère est **décidé par le
   mode** (pause, vies, délai de réapparition), jamais par le nombre de héros.
2. **Le test d'or (E00) prouve le déroulé.** Même graine + même héros scripté = même partie de 2 minutes, à chaque étape
   de J0 et J1. Les écarts voulus se régénèrent explicitement, dans un commit à part.
3. **La suite reste verte à chaque étape.** 1 344 tests (192 suites) le 2026-11-21, lancés **en local** : la CI GitHub ne
   tourne pas (constat du 2026-11-16 dans `HANDOFF.md`). Tout bug corrigé reçoit un test vu échouer avant la correction
   (`.claude/rules/test-standards.md`).
4. **Petits pas, vérifiés en jeu.** Une sous-étape = une PR ; `player.gd`, `wave_manager.gd`, `hud.gd`, `enemy_base.gd`
   sont les fichiers à conflits (`AGENTS.md` §2). Chaque étape visible a sa capture dans `production/qa/evidence/`, et
   Juan David rejoue une partie solo à la fin de J0 et de J1.

### 3.2 Synthèse par fichier ou système

Le détail des lignes est en section 2 ; ici, le risque pour le solo et la parade. Tests « gardiens » = ceux qui doivent
rester verts (en plus du test d'or).

| Fichier / système (étapes) | Ce qui change | Risque solo | Parade | Tests gardiens |
|---|---|---|---|---|
| `match_server.gd`, 726 l. (E02, E04-E07, E11, E14, E16, E26, E27) | Ordre des ticks ; mode explicite ; nouvelle signature de `start()` (seul appelant `wave_manager.gd:128`) ; `submit_input` ; réapparition, offres, forge par emplacement ; requêtes vérifiées ; `slot_snapshot` ; sauvegarde par vague. | **Élevé** | `is_solo()` lit le mode ; vies et délai de 3 s inchangés en solo ; une PR par sujet ; test d'or. | `tests/integration/match_server_test.gd`, `tests/unit/match/match_math_test.gd`, `tests/unit/items/reroll_state_test.gd`, `tests/unit/profile/profile_v2_test.gd` |
| `player.gd`, 2 191 l. (E02, E03, E07, E13d, E18, E19) | `slot` ; file de trames au tick serveur ; héros distant ; caméra du seul héros local ; marques par héros ; durées en ticks ; état de mouvement copiable. | **Élevé** | `LocalInput` gardé pour le héros local ; durées converties une à une ; essai E18a avant de toucher au mouvement ; ressenti jugé après E18b et E19b. | `tests/unit/controller/`, `tests/unit/heroes/`, `tests/integration/controller/`, `tests/integration/heroes/`, `roster_combat_test.gd`, `arena_combat_test.gd` |
| `local_input.gd`, `input_frame.gd` (E02, E06, E10) | Tick serveur ; bit `INTERACT` ; envoi réseau. | Faible | `to_dict` / `from_dict` testés. | `tests/unit/controller/` |
| `levelup_ui.gd`, `levelup_model.gd` (E05, E16) | Emplacement du héros local ; file côté serveur ; tirage au level-up ; touche ; bande en multi. | **Moyen** | Solo : même écran centré, même pause (AM-12). | `tests/integration/upgrade/` (dont `levelup_pending_test.gd`), `tests/unit/upgrade/` |
| `item_database.gd` (E01, E05) | Flux `uniques:<emplacement>` ; 1 Unique par partie. | **Moyen** | Joueur 1 = `uniques:1` (inchangé) ; plafond d'Uniques annoncé et test d'or régénéré. | `tests/unit/items/`, `tests/unit/progression/`, `tests/unit/rng/` |
| `xp_gem.gd`, `loot_pickup.gd` (E03c, E13c) | Héros le plus proche ; réplique ; vitesses en données. | Faible | Valeurs reprises (45 / 32). | `xp_distributor_test.gd`, `tests/balance/xp_pacing_test.gd` |
| `wave_manager.gd`, 753 l. (E03, E05, E13a) | N héros depuis la liste ; offres de boss par emplacement ; rien n'apparaît chez l'invité. | **Moyen** | Chemin de l'hôte = chemin solo ; suspension refusée hors solo (déjà, `:663`). | `tests/unit/waves/`, `tests/integration/waves/`, `wave_transition_test.gd` |
| Ennemis : `enemy_base.gd` + 16 fichiers, `projectile.gd` (E02, E03, E13) | Mode réplique ; `slot` lu sur le héros ; orbe crédité au bon héros. | **Moyen** | Mode réplique seulement si `Rng.is_authority()` est faux (jamais en solo) ; test « mode invité : 0 erreur ». | `tests/unit/enemies/` (dont `target_threat_test.gd`), `tests/integration/enemies/` |
| `src/core/rng.gd` (E10a, E13a) | **Rien dans le fichier**, mais ses 18 appelants doivent être coupés chez l'invité (`stream()` refuse hors autorité, `:77-79`) ; l'invité appelle `begin_match(graine)`. | Faible | `authority_override` pour les tests. | `tests/unit/rng/` |
| `src/gameplay/bosses/`, 2 712 l. (E20b-d, E26) | Mode invité ; phases et télégraphes en événements ; N connectés (Q10). | Moyen | **Confié à l'équipe boss.** | `tests/unit/bosses/`, `tests/integration/bosses/`, `fonderie_boss_test.gd` |
| Événements, Forgeron, Marchand (E02, E06, E20a) | `slot` lu sur le héros ; Interagir par `InputFrame` ; plusieurs héros par point d'intérêt ; forge par emplacement ; pause via `set_paused`. | Moyen | Pause conservée en solo (via `set_paused`). | `tests/unit/events/`, `tests/integration/events/`, `forge_shop_test.gd`, `forge_notice_test.gd`, `tests/unit/economy/` |
| Pause : `pause_menu.gd`, `forge_shop.gd`, `merchant_shop.gd`, `hud.gd` (E06a, E16b) | 27 lignes auditées, une décision chacune (tableau E06a). | Faible | Même comportement en solo. | `tests/integration/menus/`, `tests/integration/ui/` |
| HUD (E03b, E07, E22) | Héros local ; portraits d'alliés ; fin par joueur. | Faible à moyen | Captures solo avant / après. | `tests/unit/ui/`, `tests/integration/ui/` |
| `feedback_service.gd`, `music_service.gd`, `audio_service.gd` (E02b, E03b, E15) | `local_hero()` corrigé ; musique du héros local ; effets et sons déclenchés par événement chez l'invité. | Faible | Test du bug vu échouer avant. | `tests/unit/feedback/`, `tests/unit/audio/` |
| `match_settings.gd`, `main_menu.gd`, `hub.gd` (E03a, E09b, E10a, E23) | Liste de joueurs ; lancement par `NetSession` ; salon. | Faible | Le hub reste solo. | `hub_test.gd`, `tests/integration/menus/` |
| `profile_service.gd` (E07, E27) | Mode `arena_coop_*` ; gains par fin de vague en multi. | **Moyen** | Le solo garde son unique écriture à `match_ended`. | `tests/unit/profile/`, `tests/integration/profile/` |
| Données `assets/data/` (E01, E04, E08, E21) | `net.json` ; nouvelles clés ; `data_version` incrémentée. | Faible | Clé absente = comportement d'aujourd'hui. | `tests/unit/data/` |
| ADR et documents (E08, E18a, E27) | ADR-0015 / 0016 `Accepted` ; ADR-0006 et `control-manifest.md` (budget) ; ADR-0009 / 0011 (sauvegarde par vague) ; ADR-0010 (actions) ; décision de rejeu (E18a) ; `submit_frame` → `submit_input` ; GDD Gestion (F2 / R8, CA-09). | — | Chaque document modifié après la décision de Juan David. | — |

**Bilan.** Environ **45 fichiers de code existants** touchés de J0 à J3 (plus les données et les ADR), dont deux à
risque élevé (`match_server.gd`, `player.gd`) et cinq à risque moyen. Environ **40 nouveaux fichiers**, la plupart dans
`src/net/`, chacun petit et testé seul.

## 4. Risques

Probabilité et impact : **faible / moyen / élevé**, estimés pour ce projet (développeur solo, ≈ 5 h de test par semaine).

| # | Risque | Prob. | Impact | Parade |
|---|---|---|---|---|
| R1 | **Désynchronisation** : un état calculé chez l'invité diverge de l'hôte. | Élevé (au début) | Élevé | Rien de gameplay simulé chez l'invité (E13) ; audit des 18 appelants de `Rng.stream` et test « 0 erreur en mode invité » (E13a) ; **empreinte d'état chaque seconde** comparée par le harnais et F3 (E13e) ; rejeu des entrées (E29). |
| R2 | **Prédiction impossible ou trop chère** : mouvement par `move_and_slide()` sous Jolt (`player.gd:411`, `:473`), 4 kits à déplacements spéciaux. | Élevé | Élevé | **Essai E18a** (1 nuit) qui tranche entre rejeu physique, mouvement pur et repli « mouvement confirmé par l'hôte » ; E19 découpé par kit (Fantassin d'abord) ; E19 chiffré 6 nuits, 8 si rejeu physique ; un kit non prêt est grisé dans le salon. |
| R3 | **Horloge** : pas de moyen évident d'accélérer l'invité de 5 % sans `Engine.time_scale`. | Moyen | Élevé | **Essai E14a** (1 nuit) avant `NetClock` : `physics_ticks_per_second` variable ou ticks sautés / doublés. |
| R4 | **Performances de l'hôte** : rendu + 60 ennemis (plafond ADR-0012) + 3 instantanés 20 fois par seconde. | Moyen | Élevé | Mesure E25 avec 3 bots réseau (simulation 3 ms, encodage < 0,3 ms) ; instantané encodé une fois pour tous ; ordre de dégradation d'ADR-0012. L'audit du 2026-11-21 mesure 4,4 ms par image à 60 ennemis (rendu logiciel, à refaire sur le PC de Juan David). |
| R5 | **Bande passante** : ≈ 75 ko/s montants pour l'hôte à 4 joueurs ; **la connexion des testeurs est inconnue** (fibre supposée). | Moyen | Moyen | Demander le débit montant de chacun avant l'alpha ; l'hôte est celui qui a la meilleure connexion ; repli à 15 /s (≈ 57 ko/s, E25) ; alpha à 2-3 si personne n'a la fibre. |
| R6 | **NAT / CGNAT, pare-feu, SmartScreen** : un ami ne peut pas se connecter, et rien de tout ça n'a été essayé avec un vrai testeur. | Élevé | Moyen | **Séance « connexion seule » de 30 min par ami** avant la première partie (section 5.3) ; Tailscale dès l'alpha (Q9 = A), UPnP (E28) ; plan B relais noray (≈ 5-10 €/mois) ; relais Steam en J4. |
| R7 | **Triche** : l'hôte peut tout modifier ; un invité modifié peut envoyer des touches impossibles. | Faible (entre amis) | Faible en coop | Validation serveur (E11b). PVP classé : serveur dédié, hors de ce plan. |
| R8 | **Régressions solo** : le solo change de déroulé sans qu'on le voie. | Moyen | Élevé | **Test d'or E00** ; un seul chemin ; suite verte en local (CI en panne) ; partie de contrôle par Juan David à la fin de J0 et J1. |
| R9 | **Temps de Juan David** : ≈ 36 à 38 h de test jusqu'à J3, sur ≈ 5 h par semaine partagées avec le reste du jeu. | Élevé | Élevé | Bots locaux (E03c) et réseau (E10c), harnais automatique (E10b) : la plupart des tests se font sans lui ; il valide aux **points de contrôle** ; chaque rapport de nuit dit quoi tester, combien de minutes, avec quelle commande. |
| R10 | **Boss dans la chaîne critique** : E20 dépend de l'équipe boss et de la refonte des boss en cours. | Moyen | Élevé | Responsable et date nommés (E20) ; alpha 1 en tranche rapide avec **un seul boss** (E20c), les autres en J3 (E20d) ; si E20c n'est pas prêt, alpha 1 avec la tranche **sans** boss final (option de données à prévoir). |
| R11 | **Dépendance à GodotSteam** : retard sur une version de Godot, `SteamMultiplayerPeer` absent de la GDExtension. | Moyen | Moyen | Steam derrière `NetTransport` (ENet toujours disponible) ; rester en 4.7.x pendant J4 ; essai App ID 480 avant de payer (E31). |
| R12 | **Dérive du périmètre** : modes, héros Soutien, PVP, migration d'hôte avant que la coop marche. | Élevé | Élevé | Périmètre d'alpha figé (section 5) ; reste rangé « hors chemin critique » ou J5 ; migration d'hôte écartée (Q7 = A). |
| R13 | **API de Godot 4.7** différentes de la doc (`auth_callback`, `set_timeout`, `UPNP`, `MultiplayerPeerExtension`). | Faible à moyen | Moyen | `docs/engine-reference/godot/modules/networking.md` puis petit test à la première utilisation (E08, E11a, E28, E33) ; ENet, RPC et statistiques déjà confirmés en 4.7.2 par le prototype. |
| R14 | **Questions sans réponse** et **conflits** avec les autres chantiers (boss, héros 3D, interface). | Moyen | Moyen | Ordre qui commence sans question (section 6.4) ; réservation par PR brouillon (`AGENTS.md` §7) ; petites PR fusionnées vite. |

## 5. Première alpha multijoueur testable avec des amis

### 5.1 Périmètre exact

| Élément | Dans l'alpha | Exclu de l'alpha |
|---|---|---|
| **Mode** | **Coop PVE dans l'arène.** Alpha 1 : « Tranche rapide » (8 vagues + **un boss fixé**, E20c, ≈ 10-12 min). Ensuite : « Partie complète » (20 vagues, boss à 10 et 20 min, boss final avant 27 min) dès qu'E20d est livré. Difficulté **Normal** seulement. | PVP, tutoriel, hub à plusieurs, suspension de partie, mutateurs (à « off »), Difficile et Cauchemar. |
| **Joueurs** | **2 à 4** : un hôte + 1 à 3 invités ; des bots réseau peuvent compléter. | Plus de 4 ; spectateurs ; rejoindre une partie commencée (sauf reconnexion à sa place). |
| **Héros** | Les **4** héros, doublons autorisés ; un kit dont la prédiction n'est pas prête est grisé dans le salon. | Héros Soutien, synergies S2 à S5. |
| **Systèmes** | Offres en réserve (C / LB, bande de cartes), réapparition par héros (+ réanimation si Q4 = A), forge par joueur, Autel, Marchand, Faille, butin et or par joueur, HUD des alliés, reconnexion 60 s, fin propre si l'hôte quitte. | Attaques de boss « par héros » (E34), boss adaptatifs (non codés), classement. |
| **Connexion** | IP directe (UPnP tenté par l'hôte) ou **Tailscale** en secours. | Steam (J4), relais noray. |
| **Durée d'une session** | 60 à 90 min : 2 à 3 parties + 10 min de formulaire. | — |

### 5.2 Distribution

1. **Construire** : `GODOT=<chemin de Godot 4.7.2> tools/release/build_alpha.sh` (exporte « Windows Desktop » vers
   `build/BestSlayer.exe`, puis `build/alpha-0.1.0-b4.zip` avec `README-testeurs.txt`). Incrémenter `build` dans
   `assets/data/alpha.json` à chaque envoi : la poignée de main refuse deux versions différentes, donc **tout le monde
   doit avoir le même zip**.
2. **Envoyer** : zip par lien privé (Drive, Discord) au début ; ensuite **itch.io en page à accès restreint** (mot de
   passe ou clés), mises à jour par `butler`.
3. **Se connecter** (nouvelle section « Jouer ensemble » de `README-testeurs.txt`) : l'hôte clique « Héberger » et lit
   l'adresse affichée (et « Connexion directe possible / impossible ») ; les invités cliquent « Rejoindre » et tapent
   l'adresse ; si « impossible », chacun installe **Tailscale** (ou ZeroTier), rejoint le réseau privé de Juan David, et
   l'hôte donne son adresse Tailscale (100.x.y.z). Règles d'accès conseillées : un seul PC par testeur, seulement le
   port UDP du jeu.
4. **Avertissements** : SmartScreen (déjà décrit dans la notice) ; pare-feu Windows au premier « Héberger » (répondre
   « Autoriser ») ; l'hôte doit avoir la meilleure connexion.

### 5.3 Protocole de test

**Avant les amis** (Juan David seul, ≈ 2 h) : deux instances sur son PC, puis les mêmes **sous clumsy** (filtre
`udp and udp.DstPort == <port>`, *Lag* 100 ms, *Drop* 2 %), puis 1 hôte + 3 bots réseau (`tools/net/run_bots.sh`).

**Séance « connexion seule »** (30 min **avec chaque ami**, avant toute partie, en appel vocal) : télécharger le zip,
passer SmartScreen, autoriser le pare-feu, se connecter en direct puis par Tailscale si besoin, jouer 2 minutes,
envoyer un rapport de bug d'essai, et noter son débit montant (test de débit de sa box). Critère C6 noté **par ami**.

| # | Scénario | Joueurs | Conditions | Ce qu'on regarde |
|---|---|---|---|---|
| S1 | Un invité avec un **ancien** zip essaie de rejoindre. | 2 | Normal | Refus clair avec la version attendue ; aucun plantage chez l'hôte. |
| S2 | Tranche rapide complète. | 2 | Normal, puis clumsy 100 ms / 2 % | 0 divergence d'empreinte ; héros de l'invité réactif ; mêmes chiffres de dégâts. |
| S3 | Un joueur se laisse mourir au milieu d'une vague. | 2-4 | Normal | Offres ouvertes seules ; délai affiché ; réanimation (si Q4 = A) ; la partie continue. |
| S4 | Deux joueurs ouvrent leur réserve en même temps (C / LB). | 2-4 | clumsy 100 ms | Personne en pause ; chacun ses cartes ; aucune carte prise en attaquant. |
| S5 | Autel, Marchand, Forge, Faille à plusieurs. | 3-4 | Normal | Chacun ne déclenche que ses achats et pactes. |
| S6 | Boss à 4. | 4 | Normal | Télégraphes visibles à temps chez les invités ; boss qui tombe pour tous au même moment. |
| S7 | Un invité coupe son Wi-Fi 20 s, puis 90 s. | 3-4 | Normal | À 20 s : il revient à sa place, mêmes objets, même offre ; à 90 s : parti, la partie continue. |
| S8 | L'hôte quitte par le menu ; une autre fois, l'hôte ferme le jeu de force. | 2-4 | Normal | Écran de fin propre ; gains gardés (dernière fin de vague si fermeture forcée). |
| S9 | Partie complète. | 4 (ou 3 + bot) | Normal, puis clumsy 60 ms / 1 % chez un invité | 30 min, 0 divergence ; fps de l'hôte ; débit dans le journal. |

### 5.4 Recueil des bugs

- **Formulaire** : `assets/data/alpha.json` > `bug_report_url` (Google Form, déjà en place) ; le bouton « Signaler un
  bug » ajoute la version (`version_id` de `src/core/build_info.gd`, format `0.1.0-b4-dNN`). Questions à ajouter :
  « hôte ou invité ? », « combien de joueurs ? », « connexion directe ou Tailscale ? », « code de partie » (affiché à
  l'écran de fin : graine + version), « minute de la partie ».
- **Journal réseau** : `user://logs/net-<date>-<heure>.log` (ping, perte, débit, taille des instantanés, corrections de
  prédiction, empreintes, refus avec motif). Sur Windows, probablement `%APPDATA%\Godot\app_userdata\BestSlayer\logs\`
  (d'après `config/name="BestSlayer"` de `project.godot`, **à vérifier** sur le build exporté) ; la notice dit où le
  trouver et demande de le joindre.
- **Enregistrement des entrées** chez l'hôte (≈ 3 Mo pour 20 min) : joint pour la partie concernée ; Claude la rejoue
  avec la même graine (fiable sur la même machine, pas garanti entre deux machines).
- **Après chaque session** : 10 min de discussion à chaud notée par Juan David, puis tri par Claude dans `production/qa/`.

### 5.5 Critères de réussite chiffrés

| # | Critère | Seuil | Mesure |
|---|---|---|---|
| C1 | Stabilité | **0 divergence d'empreinte** et 0 plantage sur **30 min** de partie à 4 (ou 3 + bot), 2 fois de suite | Journaux de l'hôte et des invités (E13e, E17) |
| C2 | Débit descendant par invité | **< 25 ko/s** en moyenne, **< 40 ko/s** en pointe | Journal (`NetTransport.stats()`) |
| C3 | Débit montant de l'hôte | **≤ 60 %** de son débit montant mesuré (repli à 15 /s observé s'il est bridé) | Journal + test de débit de la box |
| C4 | Performances de l'hôte | **60 images/s** en moyenne avec 60 ennemis et 3 invités ; ≤ 1 % d'images au-delà de 33 ms | F3 + `/perf-profile` |
| C5 | Réactivité de l'invité, **par kit** (Fantassin, Brèche, Sévère, Demain-9) | Sous clumsy 100 ms / 2 % : écart moyen de prédiction **< 10 cm** et **< 1 téléportation par minute**, pour chaque kit | Compteurs de corrections du journal, par héros |
| C6 | Connexion, **par ami** | Connecté en **< 5 min** (direct ou Tailscale) lors de sa séance « connexion seule » ; objectif ≥ 3 amis sur 4 | Notes de séance |
| C7 | Reconnexion | Retour à sa place en **< 10 s** après le retour du réseau, dans le délai de grâce | Scénario S7 |
| C8 | Retours exploitables | **100 %** des bugs signalés portent la version et le rôle | Formulaire |
| C9 | Solo intact | Suite verte (≥ 1 344 tests), test d'or vert, partie solo de contrôle sans différence | Commande d'`AGENTS.md` + Juan David |

Si C1, C4 ou C9 échoue : pas de nouvelle session avant correction (E30). Si C6 échoue pour plusieurs amis : relais
noray (Q9 = B) ou avancer J4. Si C5 échoue pour un kit : ce héros reste grisé dans le salon.

## 6. Calendrier réaliste

### 6.1 Totaux

| Jalon | Nuits | h JD | Cumul nuits | Cumul h JD |
|---|---|---|---|---|
| J0 (sans les freins) | 14 | 6,5 | 14 | 6,5 |
| Freins de puissance E01 (solo, en parallèle) | 2,5 | 2 | 16,5 | 8,5 |
| J1 | 22 | 7 | 38,5 | 15,5 |
| J2 | 19,5 | 11,5 | 58 | 27 |
| J3 | 10,5 | 11 | **68,5** | **38** |
| J4 | 5 | 6 | 73,5 | 44 |
| J5 (provisoire, voir GDD PVP) | 8 à 12 | ≈ 8 | ≈ 82 à 86 | ≈ 52 |

- Les estimations détaillées intègrent déjà la relecture (E13 de 3 à 5,5 nuits, E19 de 4 à 6, E20 de 3 à 6 en tout,
  essais E14a et E18a, oublis : démarrage synchronisé, harnais, écran de fin de l'invité, état des héros distants,
  sons et effets d'objets). Avec une **réserve de 15 %** : **≈ 76 nuits jusqu'à J3 sans les freins (≈ 79 avec)**, et
  **≈ 41 h de test (≈ 44 avec les freins)**. Si l'essai E18a impose le rejeu physique : + 2 nuits.
- **Hypothèses de rythme** : ≈ **4 nuits par semaine** pour le multijoueur (les autres nuits vont au reste du jeu) ;
  Juan David ≈ **3 h par semaine** sur ≈ 5. Claude continue l'étape suivante pendant que Juan David valide la
  précédente ; le facteur limitant est Claude (≈ 20 semaines) plutôt que les heures de test (≈ 14 semaines), à
  condition de grouper les tests aux points de contrôle.

### 6.2 Calendrier en semaines (à partir du lundi 2026-11-23)

| Semaines | Dates (environ) | Travail | Point de contrôle de Juan David |
|---|---|---|---|
| 1 à 4 | 23 nov. – 20 déc. 2026 | **J0** : E00, E02 à E07 (+ E01a) | ≈ 20 déc. : partie solo « rien n'a changé » + scène coop locale avec bots (1 h 30) |
| 5 à 6 | 21 déc. 2026 – 3 janv. 2027 | Fêtes, rythme réduit (≈ 2 nuits / semaine) : E01b (si Q1), E08, E09a, E12 | — |
| 7 à 12 | 4 janv. – 14 févr. 2027 | **J1** : E09b à E17 | ≈ 14 févr. : deux fenêtres, tranche à deux, refus de version (2 h) ; date d'E20 confirmée avec l'équipe boss |
| 13 à 18 | 15 févr. – 28 mars 2027 | **J2** : E18a (essai, décision la 1re semaine), E18b à E25 | ≈ 28 mars : sous clumsy, partie complète à 2 + 2 bots (3 h) |
| 19 à 21 | 29 mars – 18 avr. 2027 | **J3** : E26 à E29, E20d ; séances « connexion seule » ; alpha 1 | Séances avec chaque ami (2 h), alpha 1 à 2 (2 h) |
| 22 à 23 | 19 avr. – 2 mai 2027 | Alpha à 4 (2 sessions), corrections E30 | **J3 atteint ≈ début mai 2027** (fourchette : mi-avril si l'essai E18a est favorable, début juin s'il impose le repli ou le rejeu physique) |
| 24 à 26 | mai 2027 | **J4** Steam (E31, puis E32 après Q8 ; délais de Valve en plus) | Invitation Steam entre deux PC |
| 27 et + | à partir de juin 2027 | **J5** PVP 2v2 selon `design/gdd/multijoueur-pvp.md` | Défini par le GDD PVP |

### 6.3 Chemin le plus court vers J3

**Chaîne critique** (chaque maillon attend le précédent) :
E00 → E02a → E02b → E03a → E05a → E08 (Q0) → E09a → E09b → E10a → E13a → E13b → E14a → E14b → E15a → E15b → E16a →
**E18a (essai de rejeu)** → E18b → **E19a-b (prédiction, le maillon le plus long et le plus risqué)** → E23 → E26 →
E27 → E29 → alpha 1. En parallèle mais indispensable avant l'alpha : **E20b-c (boss, équipe boss)**.

**Version « au plus court »** (ce qu'on accepte de couper pour la première alpha) :

| On garde | On réduit ou on reporte | Gain |
|---|---|---|
| E00, E02, E03, E04a, E05a, E06, toute J1, E18, E19a-b (+ les kits prêts), E20a-c, E25, E26, E27, E29, E30 | E01 (solo, après) ; E04b (délai seul) ; E05b-c (l'écran actuel marche déjà sans pause en multi, testé en mode forcé ; touche Tab provisoire) ; E07 sans la série ; E19c-d (alpha avec Fantassin seul ou + les kits prêts) ; E20d (alpha en tranches rapides seulement : 3 tranches d'affilée pour C1) ; E21 (coop un peu trop facile, assumé) ; E22 minimal (noms + PV, 1 nuit) ; E23 minimal (1,5) ; E28 (Tailscale suffit) | ≈ 14,5 nuits et ≈ 8 h |

Total : **≈ 54 nuits** (≈ 62 avec la réserve) et **≈ 30 h** de test, soit **J3 vers fin mars 2027** au même rythme.
Le prix : une alpha avec moins de héros, des cartes en plein écran, un HUD d'alliés réduit, une coop pas encore
équilibrée et pas de partie complète. Recommandation : **garder la version complète**, sauf si Juan David veut jouer
avec ses amis au plus vite ; dans ce cas, les éléments reportés passent juste après l'alpha 1.

### 6.4 Ce qui peut se faire avant les réponses aux questions

| Sans aucune réponse (dès la prochaine nuit) | Après **Q0** (accepter ADR-0015/0016, ≈ 30 min) | Doit attendre sa question |
|---|---|---|
| **E00** (test d'or) ; **E02a-b** ; **E03a-c** ; **E04a** (une attente par héros : bug réel quelle que soit Q4) ; **E05a** (offres par emplacement, tirage au level-up comme le GDD Objets R6 validé) ; **E06a** et E06b sans la forge ; **E07** sans la série ; **E01a** (modèle d'équilibrage, aucune donnée changée). Soit **≈ 12 nuits**. | **Toute J1** (E08 à E17 ; le délai de Q10 est une valeur de `net.json`, réglable ensuite), puis E18 à E19, E22, E23, E25. | **Q1** → E01b ; **Q4** → E04b ; **Q5** → E05b ; **Q6** → E05c ; **Q2, Q3** → E21, E20b (règles coop des boss) ; **Q10** → E26 ; **Q7** → E27 ; **Q9** → E28, E29 ; **Q8** → E32. Questions secondaires : forge en coop (E06b), série d'éliminations (E07). |

**Ordre conseillé des réponses** : Q0, Q4, Q5 et Q1 d'abord (elles débloquent J0) ; Q2 et Q3 avant mi-février (J2) ;
Q10, Q7 et Q9 avant avril (J3) ; Q6 et Q8 sans urgence.

## Annexe — Relecture croisée du 2026-11-21 (version 2)

Relecture par un `lead-programmer` indépendant : 13 références vérifiées exactes ; 12 constats, tous **vérifiés dans le
code puis intégrés** :

| Constat | Vérification | Où c'est corrigé |
|---|---|---|
| Prédiction non préparée (`move_and_slide` sous Jolt) | `player.gd:411`, `:473` ; `hero_movement.gd` = calculs statiques | Essai E18a ; E19 à 6-8 nuits en 4 PR ; R2 |
| `Rng.stream` refuse l'invité | `rng.gd:77-79` ; 18 fichiers appelants | Constat 3, E13a (audit + test « 0 erreur ») ; `begin_match` chez l'invité en E10a |
| E13 et E20 sous-estimés | 16 fichiers d'ennemis ; 2 712 lignes de boss | E13 = 5,5 nuits en 2 PR ; E20 = 6 nuits en tout, responsable et date ; R10 |
| Ordre des deux `_physics_process`, tampon de gigue en solo | Aucun `process_physics_priority` dans `src/` | E02a (priorité + test d'ordre + « délai = 0 en solo et pour l'hôte ») |
| Horloge de l'invité non résolue | ADR-0011 écarte `Engine.time_scale` | Essai E14a ; R3 |
| Pause plus étendue | 27 lignes (`hud.gd`, `hub.gd`, `tutorial.gd`, `hub_station.gd`…) | Tableau E06a ; constat 4 (aucun ralenti global) |
| Oublis (démarrage synchronisé, fin chez l'invité, état des héros distants, effets d'objets, sons, harnais) | — | E10a, E16b, E13d, E15b, E10b |
| Régression solo non prouvée par la suite seule | Seul appelant de `start()` : `wave_manager.gd:128` | Test d'or E00 ; règle 3.1 n° 2 |
| Dépendances | — | Bots en J1 (E10c) ; E25 dépend d'E17 ; E29 d'E23 ; E22 d'E13d |
| C1 subjectif, C5 global | — | Empreinte d'état E13e, C1 = 0 divergence ; C5 par kit |
| Connexion des amis jamais essayée, fibre supposée | — | Séance « connexion seule » par ami ; C6 par ami ; R5, R6 |
| Étapes trop grosses, tableaux trop larges | — | Sous-étapes d'une nuit avec « terminé quand » ; tableaux à 5 colonnes ; « Prochaine nuit » en tête |

La mention périmée d'`export_presets.cfg` dans `technique.md` §5 est signalée à son auteur, qui la corrige ; ce plan
ne modifie pas `technique.md`.
