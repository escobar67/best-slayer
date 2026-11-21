# Multijoueur — état des lieux (2026-11-21)

> **Statut** : document de travail, rédigé par Claude pendant la tâche de nuit du 2026-11-21
> (branche `claude/2026-11-21-multijoueur-conception`). **Aucune décision nouvelle n'est prise ici** : le document
> recense ce qui est décidé, ce qui est proposé, ce que le code fait vraiment, et ce qu'il faudra préparer.
> Point de départ de la réflexion multijoueur : **PVE coop 2 à 4 joueurs d'abord, PVP par équipes ensuite**
> (priorité fixée par Juan David le 2026-11-20, `production/HANDOFF.md` > Prochaine étape).
>
> Vérification faite : **aucun code réseau n'existe**. `git grep -nE "MultiplayerPeer|ENet|rpc\(|@rpc|multiplayer\." src`
> ne trouve qu'un commentaire et la lecture de `multiplayer.is_server()` dans `src/core/rng.gd:20-31`.
> Les numéros de ligne sont ceux du commit de départ de la branche : `main` à `603e35b` (le seul commit ajouté
> depuis, `93f8c09`, ne modifie que `production/HANDOFF.md`).

## Comment lire ce document

Trois statuts sont utilisés partout :

| Statut | Sens |
|---|---|
| **Validé** | ADR au statut `Accepted`, ou règle d'un GDD marqué `verified-by: Juan David`, ou décision écrite de Juan David (HANDOFF, réponses). |
| **Proposé** | ADR au statut `Proposed`, ou GDD au statut `draft` (`verified-by: —`) : rédigé, pas encore validé. |
| **Idée / ouvert** | Question ouverte d'un GDD ou d'un ADR, sans réponse. |

Attention : un GDD « vérifié » valide le **document**. Une règle multijoueur qu'il contient est donc validée
sur le papier, même si le code ne l'applique pas encore (voir section 3).

### Petit lexique réseau (une phrase par terme)

- **Serveur qui fait autorité** : la seule machine qui décide de ce qui se passe vraiment (dégâts, morts, butin) ; les autres ne font qu'afficher et proposer.
- **Client** : la machine d'un joueur, qui envoie ses touches et affiche ce que le serveur lui renvoie.
- **Hôte (listen server)** : un joueur dont le PC fait à la fois serveur et client ; c'est le choix prévu pour la coop entre amis.
- **Pair (peer)** : un participant connecté à la partie, identifié par un numéro réseau.
- **Tick** : un pas de simulation ; le jeu en fait 60 par seconde (un tick ≈ 16,7 ms).
- **Latence** : le temps qu'un message met pour aller d'un PC à l'autre (souvent 30 à 150 ms).
- **RPC** (appel de procédure à distance) : demander à une autre machine d'exécuter une fonction, par exemple « ce joueur a choisi la carte 2 ».
- **Instantané (snapshot)** : une photo de l'état des objets (positions, PV…) que le serveur envoie régulièrement aux clients.
- **Interpolation** : afficher les autres objets un peu « en retard », en glissant entre deux instantanés, pour que le mouvement reste fluide.
- **Prédiction** : le client fait bouger son propre héros tout de suite, sans attendre le serveur, pour que les commandes restent réactives.
- **Réconciliation** : quand l'instantané du serveur arrive, le client corrige son héros s'il s'est trompé.
- **Compensation de latence** : le serveur « remonte le temps » de quelques millisecondes pour juger un coup tel que l'attaquant l'a vu.
- **Désynchronisation** : deux machines qui ne voient plus la même partie (bug à éviter à tout prix).
- **Emplacement (slot)** : le numéro de place d'un joueur dans la partie (1 à 4 en coop) ; il sert à retrouver « son » butin et « son » hasard.
- **Poignée de main (handshake)** : l'échange de début de connexion où l'on vérifie que les deux jeux ont la même version.
- **ENet / UDP** : la bibliothèque réseau intégrée à Godot et le protocole rapide (sans garantie d'arrivée) qu'elle utilise.
- **NAT / relais** : la box internet bloque souvent les connexions entrantes ; un relais (par exemple celui de Steam) fait passer le trafic par un serveur tiers.
- **Bande passante** : la quantité de données envoyée par seconde.
- **Pertinence** : le tri qui décide quels objets envoyer à quel client (on n'envoie pas un ennemi à l'autre bout de la carte).
- **Autorité** (dans le code : `Rng.is_authority()`) : vrai seulement sur la machine qui fait serveur ; elle seule a le droit de tirer le hasard et de changer l'état de la partie.

### Termes du projet

- **ADR** (Architecture Decision Record) : une fiche de décision technique dans `docs/architecture/`, avec un statut (`Proposed` = proposée, `Accepted` = validée).
- **GDD** (Game Design Document) : une fiche de règles de jeu dans `design/gdd/`, une par système.
- **Codes R / F / CA** : dans un GDD, `R6` = règle n° 6, `F3` = formule n° 3, `CA-12` = critère d'acceptation n° 12 (un test vérifiable). « Objets R6 » = règle 6 du GDD Objets & raretés.
- **N et M(N)** : N = nombre de joueurs de l'équipe ; `M(N) = 1 + 0,6 × (N − 1)` est le multiplicateur d'ennemis en coop (×1,6 à 2 joueurs, ×2,8 à 4).
- **Arrêt sur image (hit-stop)** : micro-figement de quelques millisecondes à l'impact pour faire « sentir » le coup ; ici il ne fige que l'affichage, jamais la simulation.
- **InputFrame** : le paquet des touches d'un joueur pour un tick (direction, caméra, boutons) ; c'est ce qu'un client enverra au serveur.
- **Label3D** : un texte affiché dans le monde 3D (au-dessus d'un ennemi, par exemple) ; c'est un nœud d'affichage, pas un endroit où ranger des règles de jeu.
- **Salon (lobby)** : l'écran où les joueurs se regroupent et choisissent leur héros avant de lancer la partie.

---

## 1. Ce qui est déjà décidé

### 1.1 Vision et ordre de développement — `design/gdd/game-concept.md`

| Point | Source | Statut |
|---|---|---|
| Le multijoueur est **l'accroche** du jeu (« rogue-like multijoueur easy to play, hard to master »). | Elevator Pitch, Unique Hook | Validé (`verified-by: Juan David`) |
| Ordre : **1. Solo/PVE complet (MVP) → 2. Coop PVE 2-4 joueurs → 3. PVP par équipes, en commençant par le 2v2.** | Scope Tiers ; Scope Risks : « ordre validé » | Validé |
| PVP visé de 2v2 à 5v5, avec objectifs ennemis à détruire. | Elevator Pitch | Validé (vision) ; le 5v5 n'a aucun GDD |
| Comeback : l'équipe en retard reçoit des options « puissantes mais exigeantes ». | Flow State Design | Idée (système Comeback n° 17 non conçu) |
| Trolling dirigé contre l'équipe adverse uniquement, jamais contre la sienne. | MDA, Anti-Pillars | Validé (principe) |
| Réseau intégré de Godot ; « l'architecture devra le permettre dès maintenant ». | Technical Considerations | Validé |
| **Choix d'objets en multi** : monter de niveau ne force pas le choix ; le joueur ouvre l'écran quand il veut (bouton) ou à sa mort ; en solo la pause est gardée. | Open Question 1 (réponse de l'auteur) | Validé sur le principe ; détails (jeu qui continue ? offres cumulables ?) tranchés ensuite par les GDD Objets R6 et Écran d'amélioration R1 |
| Ce qui se passe à la mort dans chaque mode, conditions de victoire, modèle économique. | Open Questions 2 à 4 | Ouvert (2 a reçu une réponse dans Gestion de partie R6-R8) |
| Le ralenti sur « esquive parfaite » est **écarté à cause du multijoueur**. | `production/HANDOFF.md`, 2026-11-15 soir | Validé (décision de Juan David) |
| Conception et recherche seulement, **pas de code réseau avant validation**. | `production/HANDOFF.md`, Prochaine étape 2026-11-21 | Validé (consigne de Juan David) |

### 1.2 ADR-0006 — Simulation à tick fixe 60 Hz, serveur qui fait autorité (`Accepted`)

`docs/architecture/adr-0006-autorite-serveur-tick-fixe.md` — **Validé.**

1. Toute la logique de gameplay tourne dans `_physics_process` à 60 Hz et compte en ticks.
2. Un nœud `MatchServer` détient l'état de partie, les flux de hasard et valide les actions (offres, compétences).
3. En solo, le serveur tourne dans le même processus (pair hors ligne `OfflineMultiplayerPeer`) : même code en solo et en multi.
4. Les clients envoient des entrées horodatées par tick, prédisent leur héros, interpolent le reste.
5. Les événements à afficher sont répliqués avec leur tick de début.
6. Connexion refusée si `data_version` ou `content_hash` diffèrent (ADR-0001).

Règles « must » : aucune logique de gameplay dans `_process` ; durées en ticks ; un client ne tire jamais de hasard et
ne valide jamais une action ; **tout code de gameplay doit fonctionner avec N héros**.
Critère de validation : prototype à 2 clients **avant l'Alpha** (pas encore fait).

### 1.3 ADR-0015 — Réseau détaillé (`Proposed`)

`docs/architecture/adr-0015-reseau-detaille.md` — **Proposé** (rédigé en session autonome le 2026-11-08, jamais validé ;
le document dit lui-même qu'il faut prototyper **avant** de le figer).

| # | Proposition | Chiffre |
|---|---|---|
| 1 | Topologie : hôte-joueur (listen server) en coop ; serveur dédié possible plus tard avec le même code ; pas de pair-à-pair. | — |
| 2 | Transport derrière l'abstraction `MultiplayerPeer` ; d'abord `ENetMultiplayerPeer` ; Steam (relais) en option, à décider avec le modèle économique. | 3 canaux : événements fiables, instantanés non fiables, entrées non fiables |
| 3 | Poignée de main : `{protocol, data_version, content_hash, gen_version, game_version}`, puis le serveur envoie graine, mode, mutateurs, héros. | — |
| 4 | Entrées : un `InputFrame` par tick, groupés par 2-3 avec redondance ; tampon de gigue. | 60 Hz, tampon 2 ticks |
| 5 | Instantanés quantifiés + interpolation ; événements discrets en RPC fiable. | 20 Hz, positions 16 bits, interpolation 100 ms |
| 6 | Prédiction du **seul** héros local ; correction douce sinon téléportation. Ennemis, boss, projectiles jamais prédits. | seuil 0,5 m |
| 7 | Dégâts décidés par le serveur ; compensation de latence. | **plafond 120 ms** (voir écart en 3.3) |
| 8 | Pertinence : tout diffuser en coop ; filtrage par distance au-delà de 60 entités ou en PVP. | rayon 45 m |
| 9 | Identifiant réseau 16 bits par entité, création par `Spawner`. | — |
| 10 | Déconnexion coop : héros passif et invulnérable, reconnexion par instantané complet ; au-delà, joueur considéré parti. | **60 s** |
| 11 | Le serveur ne croit jamais le client (vitesse, recharges, ressources, achats) ; limites de débit. | — |
| 12 | Budget réseau par client, coop à 4 et 60 ennemis. | < 40 ko/s descendant, < 6 ko/s montant |
| 13 | Compteurs de latence/perte/corrections en debug. | touche F3 |

Plan de migration proposé : 1. prototype 2 joueurs (mouvement + 1 ennemi) ; 2. `LocalInput`/`InputFrame` ; 3. poignée
de main ; 4. instantanés ; 5. prédiction ; 6. compensation et pertinence. (L'étape 2 est faite, voir section 5.)

### 1.4 ADR-0010 — Entrées et remappage (`Accepted`)

**Validé.** Toutes les actions sont des actions nommées de la carte d'entrées. Un nœud `LocalInput` (héros local
uniquement) lit le clavier/souris dans `_physics_process` et fabrique un `InputFrame` (direction, caméra, boutons,
tick). **Le contrôleur simulé ne lit jamais `Input` directement.** Seul le héros local lit le clavier ; les menus lisent
les actions `ui_*` à part. Ne jamais tester `event.device == 0` (changé en 4.7).

### 1.5 ADR-0011 — Cycle de vie de la partie (`Accepted`)

**Validé.** `MatchServer` est l'unique machine d'états de la partie (mode, phases, horloge en ticks, réapparitions,
victoire, défaite). `MatchContext` n'en est qu'une vue en lecture (`heroes()`, `living_heroes()`…).
**La pause n'existe qu'en solo** : `MatchServer.set_paused(true)` gèle tout ; en multijoueur, un menu s'affiche
par-dessus **sans pause** et les offres restent en attente. `match_ended` est émis une seule fois. Suspension
seulement en solo, entre deux vagues. Règle « must never » : aucune pause en multijoueur.

### 1.6 ADR-0005 — Feedback visuel local (`Accepted`)

**Validé.** Le « juice » (arrêt sur image, secousses, flashs) est **purement visuel et local** ; il ne modifie jamais la
simulation. L'arrêt sur image fige les animations et la caméra des nœuds concernés, **pas** `Engine.time_scale`.
Règle : ne jamais modifier `Engine.time_scale` en jeu (exception : ralenti cinématique de fin de partie, solo).
En multijoueur, chaque client joue ses propres effets ; un coéquipier qui frappe ne fait pas trembler mon écran
(GDD Feedback R9, CA-08).

### 1.7 ADR-0007 — Hasard à graine (`Accepted`)

**Validé.** Une graine maître par partie ; des flux nommés indépendants dont la graine est dérivée par SHA-256
(`arena`, `waves`, `spawns`, `enemy_ai`, `boss`, `mutators`, `events`, `combat`, `rift`, et **par emplacement**
`loot:<slot>`, `loot_reroll:<slot>`, `uniques:<slot>`, `drops:<slot>`). Interdiction du hasard global hors cosmétique.
**Seul le serveur appelle `Rng.stream`** (vérifié par `multiplayer.is_server()`). Les clients reçoivent les résultats,
jamais les graines des flux.

---

## 2. Règles multijoueur éparpillées dans les GDD

Recherche de départ : `git grep -niE "coop|multijoueur|par joueur|pvp" design/gdd` (≈ 200 lignes). `N` = nombre de
joueurs de l'équipe. Statut : **Validé** = GDD `verified-by: Juan David` ; **Proposé** = GDD `draft`.

| GDD (règle) | Règle | Chiffre | Statut |
|---|---|---|---|
| `vagues-et-apparitions.md` R13, F7 | Coop = **plus d'ennemis**, pas plus de PV : budget de vague, nombre d'Élites et plafond d'ennemis vivants multipliés par `M(N)`. | `M(N) = 1 + 0,6 × (N − 1)` → ×1,6 / ×2,2 / ×2,8 ; réglage 0,4 – 0,8 | Validé |
| `vagues-et-apparitions.md` R15, F5 | Plafond global d'ennemis vivants, quel que soit `M(N)`. | 60 | Validé |
| `xp-et-niveaux.md` F4 + `vagues-et-apparitions.md` F7 | Valeur des gemmes **divisée par `M(N)` à l'apparition** : le pool d'XP d'équipe redevient celui du solo. | `valeur = v_base × v(t) / M(N)` | Validé |
| `xp-et-niveaux.md` R3, F4 | **XP partagée par proximité** : le ramasseur reçoit tout, et chaque coéquipier **vivant** à moins de 15 m reçoit aussi **toute** la valeur (pas de division). Un isolé perd jusqu'à `1 − 1/N` de son XP. | 15 m (≈ 2 s de course) ; `share_fraction` 1,0 | Validé |
| `xp-et-niveaux.md` F5 | Gemmes attirées vers le héros **vivant le plus proche** ; fin de vague : toutes attirées. | a = 45 / v_max 32 m/s ; fin de vague a = 90 / 48 m/s | Validé |
| `xp-et-niveaux.md` Edge Cases | PVP : tuer un héros adverse lâche une gemme de valeur `coût(niveau victime) × 0,35`, +25 % si la victime a ≥ 3 niveaux de plus. | 0,35 ; +25 % | Validé (PVP) |
| `boss-scriptes.md` R10, F4 | **PV des boss en coop** multipliés. | `× (1 + 0,75 × (N − 1))` → ×1,75 (N = 2) ; ×3,25 (N = 4) | Validé |
| `boss-scriptes.md` R10 | **Déséquilibre** (jauge d'étourdissement) requis multiplié. | `× (1 + 0,5 × (N − 1))` → +50 % par joueur en plus ; CA-12 : N = 2 → 13 650 PV, seuil 150 | Validé |
| `boss-scriptes.md` R9 | Boss de mi-parcours : une offre garantie au moins épique **par héros**. | 1 par héros | Validé |
| `boss-scriptes.md` R7 | Ciblage du boss = menace de l'IA ennemie ; certaines attaques visent le héros le plus éloigné. | — | Validé |
| `mutateurs-de-partie.md` Edge Cases | `Double Boss` + coop : l'échelle coop n'est appliquée qu'une fois (par chaque boss). | — | Proposé |
| `mutateurs-de-partie.md` Open Q 4 | PVP : mêmes mutateurs pour les deux équipes. | — | Ouvert (« supposé oui ») |
| `ia-ennemie.md` R4, F1 | **Ciblage par menace** : score `s_i = d_i − 6 × h_i` (`h_i` = 1 si ce héros a frappé l'ennemi dans les 3 dernières s) ; on change de cible si `s_nouveau < s_actuel − 2` et après 2 s. Égalité → plus petit emplacement. | bonus 6 ; fenêtre 3 s ; hystérésis 2 / 2 s | Validé |
| `ia-ennemie.md` Open Q 2 | Indicateur « qui un Élite vise » en coop. | — | Ouvert |
| `objets-et-raretes.md` R5 | **Relances par joueur**, flux `loot_reroll:<slot>`. | 3 par joueur et par partie | Validé |
| `objets-et-raretes.md` R6 | **Offres en attente** : l'offre est **tirée au moment de la montée de niveau** (reproductible), mise en attente, ouverte quand le joueur veut ou à sa mort ; plusieurs s'accumulent et s'ouvrent dans l'ordre. | — | Validé |
| `objets-et-raretes.md` Edge Cases | Offre ouverte en plein combat (multi) : surimpression non bloquante, touches 1/2/3 en continuant à bouger, **pas d'invulnérabilité** (anti-abus PVP). | — | Validé |
| `ecran-d-amelioration.md` R1, R6, CA-02 | Multi : rien ne s'ouvre au level-up, compteur « Offre ×1 » ; **Tab** (`open_offer`) ouvre sans pause ; **Échap** remet en attente ; pas de refus. | Tab / Échap | Validé |
| `hud-de-combat.md` R… (haut droite, bas gauche) | Coop : portraits des alliés (vie, niveau, mort + délai) ; « Offre ×2 [Tab/clic] ». | — | Validé |
| `hasard-a-graine.md` R1, R3, R7 | Le serveur génère la graine ; **un flux de butin par emplacement** (1 à 10), indexé par emplacement **jamais par identifiant réseau** ; le serveur seul tire. | emplacements 1 – 10 | Validé (`Approved`) |
| `hasard-a-graine.md` Open Q 2 / `combat-et-degats.md` | Flux `combat` (critiques) : un seul partagé ou un par joueur `combat:<slot>` ? | — | Ouvert |
| `monnaies-et-materiaux.md` R3 | **Butin individuel** (pas de vol) ; l'or tombe en lot par joueur. | — | Proposé |
| `monnaies-et-materiaux.md` Edge Cases | Un joueur déconnecté garde son portefeuille. | 60 s | Proposé |
| `monnaies-et-materiaux.md` Open Q 2 | Matériaux rares individuels ou partagés ? | — | Ouvert |
| `gestion-de-partie.md` R6, F3 | **Mort en coop** : réapparition sans vies, délai croissant ; défaite si toute l'équipe est morte en même temps. | `T_coop(t) = min(5 + 0,5·t ; 20)` s → 7,5 s à 5 min, 20 s à 30 min | Validé |
| `gestion-de-partie.md` R7, F4 | **Mort en PVP** : délai croissant façon LoL, sans vies. | `T_pvp = min(6 + 0,6·L + 0,3·t ; 30)` s | Validé |
| `gestion-de-partie.md` R8 | À la mort on perd bonus actifs, série d'éliminations, gemmes en vol ; on garde niveau, objets, relances, offres en attente (qui s'ouvrent pendant la mort). | — | Validé |
| `gestion-de-partie.md` F6 | Point de réapparition coop : le point sûr le plus proche d'un allié vivant. | ≥ 10 m des ennemis, 6 – 12 m d'un allié | Validé |
| `gestion-de-partie.md` R11, CA-15 | **Abandon / déconnexion** : en multi, le joueur déconnecté garde son emplacement et peut revenir **tant que la partie dure** ; si tous sont absents, défaite après 60 s. | 60 s | Validé (voir écart 3.3) |
| `gestion-de-partie.md` Edge Cases, CA-14 | **Pause** : solo = vraie pause ; multi = menu par-dessus, la simulation avance. | — | Validé |
| `gestion-de-partie.md` Edge Cases | Au-delà de 40 min : PVE défaite « Temps écoulé » ; PVP mort subite. | 40 min | Validé |
| `menus-et-hub.md` R3, R… | Porte de l'Arène : Coop et PVP grisés « Bientôt » ; menu pause : solo en pause, multi continue. | — | Validé |
| `evenements-aleatoires.md` R7 | **Événements partagés** ; chaque joueur décide pour lui (Autel) ; butin de la Faille individuel. | — | Proposé |
| `evenements-aleatoires.md` R-F5 | **Faille** : un seul joueur l'ouvre pour toute l'équipe (décision serveur) ; récompense pour chaque héros vivant. | 40 or + 1 poussière + offre épique, par joueur | Proposé |
| `evenements-aleatoires.md` (Implémentation) | Note : « seul le joueur local (emplacement 1) voit l'offre » — limitation connue, à faire avec le réseau. | — | Constat |
| `boss-adaptatifs.md` R8 | **Boss adaptatifs** : compteurs d'habitudes **par héros** ; le contre vise l'habitude du héros le plus proche du boss au tirage. | — | Proposé |
| `heros-et-competences.md` (rôles) | Rôle **Soutien** : effets sur les alliés (coop). | 95 – 110 PV, vitesse 6,8 – 7,0 | Validé (catalogue de rôles), aucun héros Soutien conçu |
| `heros-et-competences.md` R… | PVP : chaque héros n'est pris qu'**une fois par équipe**. | — | Validé |
| `heros-et-competences.md` Edge Cases, CA-12 | **Marques de Rouille du Fantassin par héros** : avec 2 Fantassins, chacun n'arrache que les siennes. | — | Validé |
| `heros-et-competences.md` Edge Cases | PVP : la jauge d'ultime se remplit aussi sur les héros adverses ; marques visibles par l'adversaire. | — | Validé |
| `combat-et-degats.md` F9 | Micro-pause d'impact en multi : visuelle et locale ; le temps du serveur ne s'arrête jamais. | — | Validé |
| `combat-et-degats.md` F10 | Compensation de latence (PVP corps à corps) : 16 ticks d'historique, remontée `RTT/2 + interpolation`, **max 150 ms** ; si la cible est invulnérable au tick remonté **ou** actuel, le coup rate. | 150 ms (réglage 100 – 200) | Validé (voir écart 3.3) |
| `combat-et-degats.md` R… | Résistances des héros bornées à ±0,50 (équité PVP). | ±0,50 | Validé |
| `controleur-du-heros.md` R8 | Serveur qui fait autorité + prédiction client ; contrôleur écrit pour **N héros**. | — | Validé |
| `donnees-equilibrage.md` R6, F3 | On ne rejoint que si (`data_version`, `content_hash`) sont identiques ; messages de refus ; pas de rechargement à chaud en session réseau. | — | Validé (`Approved`) |
| `arene-procedurale.md` R5 | Marqueurs de 1 à 4 héros ; points d'apparition coop espacés ≥ 2 m ; PVP : arène en miroir. | ≥ 2 m | Proposé |
| `profil-et-sauvegarde.md` R13 | Coop et PVP : pas de suspension ; au MVP rien n'est enregistré en multi ; à l'Alpha le serveur fait foi pour rang et stats PVP. | — | Validé |
| `stats-et-modificateurs.md` Open Q 3 | Plafonds différents en PVP et PVE ? | — | Ouvert |

---

## 3. Écarts entre le code actuel et les GDD

### 3.1 Règles déjà appliquées par le code (bonne nouvelle)

| Règle | Code | Remarque |
|---|---|---|
| `M(N)` sur budget, Élites, plafond | `src/gameplay/waves/wave_composer.gd:26-28` (`coop_scale`), `:71`, `:89` ; `wave_schedule.gd:62` ; donnée `arena_waves.json` > `coop_scale_per_player` 0,6 | Testé (`tests/unit/waves/wave_compose_test.gd`, `wave_schedule_cap_test.gd`). |
| Gemmes divisées par `M(N)` | `wave_schedule.gd:71-73` (`xp_scale`), appliqué à l'apparition `wave_manager.gd:419` | N = `server.heroes().size()` (`wave_manager.gd:519-520`). |
| PV et déséquilibre des boss en coop | `boss_base.gd:65-70`, `boss_rules.gd:40-41`, `boss_stagger.gd` ; donnée `bosses.json` > `coop` (0,75 / 0,5) | Testé (`boss_schedule_test.gd:61`, `boss_stagger_test.gd:81`). N = héros inscrits (`boss_base.gd:337-340`). |
| XP partagée par proximité | `xp_gem.gd:55-68` (`_distribute`, serveur seul) + `XpMath.share_recipients` ; `progression.json` > `xp_share_distance` 15 | Testé (`tests/unit/progression/xp_distributor_test.gd`). |
| Ciblage par menace | `enemy_base.gd:323-342` + `target_selector.gd` (score, fenêtre, égalité au plus petit emplacement) ; `enemy_base.gd:464` « celui qui frappe attire » | Testé (`target_threat_test.gd`). |
| Butin et or par joueur | `loot_pickup.gd:31-48` : un tirage `drops:<slot>` et un lot **par joueur** ; `slot` porté par chaque lot | Les lots ne se mélangent pas entre joueurs (`_mergeable`, `:88-104`). |
| Portefeuilles par joueur | `match_server.gd:563-600` (`wallet(slot)`, `request_spend`, `grant`) | Validation serveur (`_transaction_refusal`). |
| Relances par joueur | `RerollState` (`match_server.gd:72`), `request_reroll(slot, …)` `:434-444` | Testé (`reroll_state_test.gd:69`). Mais l'interface n'utilise que l'emplacement 1 (3.2). |
| Offres validées par le serveur | `match_server.gd:413-444` (`open_offer`, `request_offer_choice`, `request_reroll` avec `slot`) + `OfferLedger` | Conforme ADR-0006 (« le serveur valide les choix »). |
| Offres en attente (Tab / Échap, sans pause) | `levelup_ui.gd:168-186` (Tab = `open_offer` sinon `sheet`), `:332` pause seulement en solo, `:363` Échap remet en attente ; auto-ouverture à la mort `:89-91` | Testé en mode forcé (`force_multiplayer`, `tests/integration/upgrade/levelup_pending_test.gd:66`). |
| Faille : récompense à chaque héros vivant | `rift_director.gd:129-146` (`grant(i + 1, …)` pour chaque héros vivant) | L'offre n'arrive qu'à l'emplacement 1 (3.2). |
| Pactes de l'Autel et achats du Marchand par joueur | `event_director.gd:143-146` (`slot_of`), `:195-197`, `:306-319` | — |
| Délais de réapparition coop / PVP | `match_math.gd:44-51` (`coop_respawn_seconds`, `pvp_respawn_seconds`) | **Formules codées et testées** (`match_math_test.gd:37-47`) **mais jamais appelées** (3.2). |
| Défaite d'équipe | `match_math.gd:75` (`team_wiped`, sait gérer « respawning » et « disconnected ») | La fonction est prête, mais `_on_hero_died` ne lui passe que « dead » / « alive » (`match_server.gd:275-278`) : un héros **en attente de réapparition compte comme mort**, et « disconnected » n'est jamais produit. Voir 3.2 et 4.5. |
| Point de réapparition proche des alliés | `match_server.gd:297-315` (`safe_point` passe les alliés vivants) | — |
| Pas de `Engine.time_scale` en jeu | Seules écritures : remise à 1,0 dans `hud.gd:472` et `:478` ; arrêt sur image local dans `feedback_service.gd:203-223` | ADR-0005 respecté. |
| Profil : rien n'est écrit pour une partie multi | `profile_service.gd:458-463` + `is_solo_mode` `:472` | Testé (`profile_v2_test.gd:112`). |

### 3.2 Règles que le code n'applique pas (ou applique à un seul joueur)

| Règle (GDD) | Ce que fait le code actuel | Impact |
|---|---|---|
| XP F5 : gemme attirée vers le héros **vivant le plus proche** | `xp_gem.gd:19` vise `get_first_node_in_group("player")`, mémorisé une fois au `_ready` ; seul ce héros peut aimanter et ramasser (`:39-49`). Le GDD le signale déjà (« le code actuel vise le premier héros trouvé »). | Le joueur 2 ne ramasse jamais une gemme ; il ne reçoit de l'XP que par le partage s'il est à 15 m du joueur 1. |
| Objets R6 : offre **tirée au moment de la montée de niveau** | La file d'attente est côté interface (`levelup_model.gd`) ; le tirage serveur a lieu **à l'ouverture** (`levelup_ui.gd:324-325`). En solo, c'est identique (ouverture immédiate) ; en multi, les cartes dépendent de l'inventaire au moment où le joueur appuie sur Tab. | Reproductibilité par graine non garantie en multi ; à trancher : coder le GDD ou corriger le GDD. |
| Écran R1 : chaque joueur a sa file d'offres | Le serveur ne connaît pas les offres en attente ; `offer_open` est un seul booléen d'équipe (`match_server.gd:70`) écrit par l'interface (`levelup_ui.gd:373-376`) ; l'écran ne sert que `SLOT := 1` (`levelup_ui.gd:17`) et le héros `$"../Player"` (`:47`). | Le gel du délai de réapparition (« gelé tant qu'une offre est ouverte ») vaudrait pour toute l'équipe. |
| Boss R9 : une offre épique **par héros** ; Faille et Autel : offre au joueur concerné | `wave_manager.gd:157-166` n'ouvre l'offre que si `slot == 1` ; l'offre de boss (`:633-635`) va à l'écran local unique. | Les joueurs 2 à 4 ne reçoivent ni l'offre de boss, ni celle de la Faille, ni celle du pacte. |
| Gestion R6, F3 : coop **sans vies**, délai `T_coop(t)` | `match_server.gd:263-279` : vies partagées par l'équipe, `solo_respawns` fixé par la difficulté (`difficulty_rules.gd:50-51`, `arena_waves.json` > `difficulties` : **2 en normal, 1 en difficile, 0 en cauchemar** ; la valeur 2 de `arena_waves.json:85` n'est qu'un défaut) ; délai fixe `respawn_delay` 3 s (`:86`) ; une **seule** réapparition en attente à la fois (`_respawn_hero`, `_respawn_ticks`, `:91-92`) ; la défaite d'équipe ne voit que « dead » / « alive » (`:275-278`). | Si deux héros meurent pendant la même attente, le premier est écrasé et ne réapparaît jamais. Si les vies sont épuisées, un héros qui attend sa réapparition compte comme mort pour la défaite d'équipe. |
| Hasard R3, Objets R4 : Uniques tirées dans `uniques:<emplacement>` | `item_database.gd:56` et `:58` appellent `generate_unique("uniques:1", …)` en dur ; `roll_choices` (`:33`) ne transmet pas son flux, alors que `match_server.gd:408` lui passe bien `loot:<emplacement>`. | Les Uniques des joueurs 2 à 4 sont tirées dans le flux du joueur 1 : elles décalent ses Uniques et cassent la reproduction par graine. |
| Gestion R11, CA-15 : déconnexion | Aucun état « déconnecté » côté serveur ; `abandon()` (`match_server.gd:355-356`) termine la partie **pour tout le monde** ; le menu pause l'appelle (`pause_menu.gd:108-131`). | Un joueur qui quitte ferait perdre toute l'équipe. |
| ADR-0011 : pas de pause en multi | `MatchServer.set_paused` est protégé (`match_server.gd:384-387`), mais le menu pause met `get_tree().paused = true` **sans condition** (`pause_menu.gd:66`) et le Forgeron aussi (`forge_shop.gd:130`). | En multi, Échap gèlerait la partie (au moins chez l'hôte). |
| Héros CA-12 : marques de Rouille **par héros** | Une seule étiquette `RustMarks` par ennemi, partagée (`player.gd:1971-1990`, `rust_rip` `:2006-2013`). L'état de gameplay vit dans un `Label3D` (nœud d'affichage). | Deux Fantassins s'arracheraient leurs marques ; le réseau devra répliquer un nœud d'interface. |
| Boss adaptatifs R8 : compteurs par héros | **Système non codé** : aucun compteur d'habitudes dans `src/` (seule une mention en commentaire, `combat_events.gd:3`). | Rien à adapter ; à concevoir directement pour N héros. |
| Rôle Soutien (effets sur les alliés) | Aucun héros Soutien (rôles des fiches : Rempart, Combattant, Arcaniste, Assassine — `assets/data/heroes/*.json:5`) ; aucun effet « allié » dans les kits. | Idée à concevoir pour la coop. |
| Événements R7 : chaque joueur décide pour lui | Un point d'intérêt ne retient **qu'un** héros (`event_poi.gd:91-95`, `_hero` écrasé par le dernier entré) et lit la touche Interagir au clavier local (`:98-105`). | Deux joueurs sur l'Autel : celui qui appuie peut déclencher le pacte de l'autre. |
| Feedback R9 : mon écran ne tremble pas pour un coéquipier | `Feedback.local_hero()` (`feedback_service.gd:238-243`) teste `h.has_method("is_local")`, mais `is_local` est une **variable** du héros (`player.gd:311`), pas une méthode : le test renvoie toujours le **premier** héros du groupe. | Bug latent : en multi, le « héros local » serait toujours le joueur 1. Correction S. |
| Menus R3 : Coop / PVP grisés « Bientôt » | Aucune entrée coop/PVP dans `main_menu.gd`, `hub.gd` ni `fr.po`. | Cosmétique. |
| Objets R5 : relances par joueur côté interface | `rerolls_left()` et `try_reroll()` lisent l'emplacement 1 (`match_server.gd:365-373`) ; la suspension ne sauve que l'emplacement 1 (`:73-78`, `:647-650`). | À brancher sur l'emplacement du héros local. |

### 3.3 Écarts entre documents (à trancher par Juan David avant de coder)

1. **Compensation de latence** : GDD Combat F10 = **150 ms** (16 ticks d'historique, réglage 100 – 200 ms) ;
   ADR-0015 §7 = **120 ms** (historique 250 ms). Le GDD est validé, l'ADR seulement proposé.
2. **Déconnexion** : Gestion R11 = le joueur garde son emplacement **tant que la partie dure** ; ADR-0015 §10 = héros
   passif 60 s, puis « considéré parti (défaite pour lui) » ; Monnaies = portefeuille gardé **60 s** ; Gestion CA-15 =
   si **tous** sont absents, défaite après 60 s. Trois règles différentes pour le même cas.
3. **Moment du tirage des offres en multi** : Objets R6 (au level-up) contre code (à l'ouverture), voir 3.2.
4. **Série d'éliminations** : le code tient **une** série d'équipe appliquée à tous les héros (`match_server.gd:228-258`) ;
   Gestion F5 et R8 (« perdue à la mort ») laissent entendre une série **par héros**. Non précisé.
5. **Documentation périmée** : `feedback-et-juice.md` (« Écarts avec le code actuel ») et ADR-0005 (« Current State »)
   disent encore que l'arrêt sur image passe par `Engine.time_scale` ; ce n'est plus vrai (3.1).
6. **Interfaces nommées dans les ADR qui n'existent pas sous ce nom** : `MatchServer.submit_input` (ADR-0006/0015) →
   le code a `player.submit_frame(frame)` (`player.gd:388-398`) ; `MatchContext` (ADR-0011) → les ennemis lisent
   directement le nœud `MatchServer` (`enemy_base.gd:36`, `:745-752`). Ce n'est pas bloquant, mais les ADR devront être
   mis à jour.

---

## 4. Inventaire des systèmes qui supposent un joueur unique

Gravité : **Bloquant** (la coop ne peut pas marcher sans ça) · **À adapter** (marche à moitié, faux résultat pour
les joueurs 2-4) · **Cosmétique** (affichage, confort). Effort : **S** < 1 session · **M** 1-3 sessions · **L** > 3 sessions
(sessions d'environ 2 h assistées par Claude).

Compteurs : 8 appels `get_first_node_in_group("player")` dans `src/` (+ 2 accès directs au nœud `Player`),
**18 endroits qui figent l'emplacement 1** (`match_server.gd:76`, `:366`, `:373`, `:551`, `:556`, `:624`, `:630`,
`:639` ; `levelup_ui.gd:17` ; `wave_manager.gd:159`, `:165` ; `merchant_shop.gd:53`, `:164` ; `hud_sheet.gd:136` ;
`hud_extra.gd:200` ; `wallet_bar.gd:13` ; `item_database.gd:56`, `:58`), 6 endroits qui exigent « un seul héros »
(`heroes()[0]` ou `size() == 1`), et un mode solo **déduit du nombre de héros** (`match_server.gd:379-380`).

### 4.1 Création des héros, identité et caméra

| Système | Où | Ce qui suppose un joueur | Gravité | À changer | Effort |
|---|---|---|---|---|---|
| Scène d'arène | `src/levels/arena/arena.tscn:83` (un nœud `Player` posé à la main) ; `match_settings.gd:7` (`hero` unique) ; `wave_manager.gd:134` (`get_node("Player")`) ; `levelup_ui.gd:47` (`$"../Player"`) ; autres scènes avec leur propre nœud `Player` : `src/levels/astres_morts/cour_des_astres_morts.tscn:59`, `src/levels/fonderie/fonderie_test.tscn:223` (`neon_night.gd:77` boucle déjà sur tous les héros) | Un seul héros, créé par la scène, choix de héros unique. | Bloquant | Le `MatchServer` crée N héros à partir d'une liste de joueurs `{slot, hero_id, is_local}` ; `MatchSettings` porte une liste. | M |
| Emplacement du héros | `event_director.gd:143-146`, `rift_director.gd:169-171`, `match_server.gd:390-396` (emplacement = position dans `heroes()`) ; `enemy_base.gd:742-743` (index dans la liste des **vivants**) ; le héros n'a pas de propriété `slot` | L'emplacement est déduit de l'ordre d'inscription ; il change si un héros manque, et diffère entre « tous » et « vivants ». | Bloquant | Propriété `slot` attribuée par le serveur et portée par le héros ; toutes les fonctions `slot_of` la lisent (Hasard R3 : jamais l'identifiant réseau). | S |
| Héros local et entrées | `player.gd:284-288`, `:311` (`is_local := true` par défaut) | Chaque héros créé lirait le clavier et capturerait la souris. | Bloquant | `is_local` fixé par le serveur ; les héros distants reçoivent leurs `InputFrame` par `submit_frame` (déjà prévu, `player.gd:388-398`). | S |
| Caméra | `player.gd:109` (chaque héros embarque sa `Camera3D`) ; aucune caméra n'est rendue « courante » explicitement (seul `main_menu.gd:398`) ; `_update_camera` tourne pour tous | Avec N héros, la caméra affichée dépend de l'ordre d'entrée dans l'arbre. | Bloquant | Rendre courante la seule caméra du héros local ; désactiver le bras de caméra des autres. | S |
| « Héros local » du Feedback | `feedback_service.gd:238-243` (bug `has_method("is_local")`, voir 3.2) ; `player.gd:1593-1595` s'en sert pour les sons d'objet | Toujours le premier héros. | À adapter | Lire la propriété : `bool(h.get("is_local"))`. (Ajouter une méthode `is_local()` est impossible : GDScript refuse une méthode du même nom que la variable `@export var is_local`, `player.gd:311`.) | S |
| Autorité du hasard | `rng.gd:15-18` (état en variables statiques), `:24-31` (`is_authority`) | Un processus = une partie : correct pour l'hôte et les clients. | OK | Rien ; garder `authority_override` pour les tests. | — |

### 4.2 Entrées

| Système | Où | Ce qui suppose un joueur | Gravité | À changer | Effort |
|---|---|---|---|---|---|
| Combat, mouvement, compétences | `local_input.gd:19-57` → `InputFrame` (`input_frame.gd`) → `player.gd:401-440` | Rien : c'est déjà conforme à ADR-0010. | OK | Ajouter l'envoi réseau des trames (ADR-0015 §4). | M (avec le réseau) |
| Interagir (Autel, Marchand, Faille) | `event_poi.gd:98-105` lit `interact` au clavier local dans `_unhandled_input` et appelle le directeur avec `_hero` | Action de gameplay hors `InputFrame` ; le héros visé n'est pas forcément celui qui appuie. | Bloquant | Bit `INTERACT` dans `InputFrame` (ou requête serveur `interact(slot)`), POI qui retient tous les héros présents. | S |
| Forgeron | `forge_shop.gd:106-113` (`interact` au clavier) | Idem. | À adapter | Requête serveur par emplacement. | S |
| Ouvrir l'offre (Tab) | `levelup_ui.gd:168-186` | Interface locale : correct (l'interface est locale par nature). | OK | L'action `open_offer` n'existe pas dans la carte d'entrées (repli sur `sheet`, `settings_model.gd:22`) ; à déclarer si on veut la remapper à part. | S |
| Tableau de bord | `hud_sheet.gd:98` (`Input.is_action_pressed("sheet")`) | Interface locale. | Cosmétique | Rien. | — |

### 4.3 Pause, ralentis et temps

| Système | Où | Ce qui suppose un joueur | Gravité | À changer | Effort |
|---|---|---|---|---|---|
| Mode de partie | `match_server.gd:379-380` (`is_solo()` = `_heroes.size() <= 1`), utilisé par `set_paused` (`:384-387`) et l'écran d'amélioration (`levelup_ui.gd:290-294`) | Le mode est **déduit du nombre de héros** : une coop dont un seul héros est inscrit (les autres pas encore connectés, ou partis) se comporterait comme un solo et mettrait le jeu en pause. | À adapter | Mode de partie **explicite** (`solo` / `coop` / `pvp`) fixé au démarrage par `MatchServer.start`, lu par `is_solo()`. | S |
| Menu pause | `pause_menu.gd:50-68` (`get_tree().paused = true` sans condition), `:74`, `:117`, `:131`, `:178` | Met toujours le jeu en pause. | Bloquant | Passer par `MatchServer.set_paused` (déjà protégé en multi, `match_server.gd:384-387`) ; en multi, menu par-dessus et souris libérée seulement. | S |
| Écran d'amélioration | `levelup_ui.gd:332-334` (`should_pause(_solo())`) | Déjà conditionné au solo. | OK | — | — |
| Forgeron | `forge_shop.gd:128-143` (pause directe) ; `match_server.gd:457-460` interdit le Forgeron dès qu'il y a 2 héros | La forge est **inutilisable en coop**. | Bloquant (perte de fonctionnalité) | Forge par emplacement (`RunForge` par portefeuille), sans pause en multi. | M |
| Marchand Louche | `merchant_shop.gd:52-66` (pause seulement si ≤ 1 héros ; n'ouvre que pour l'emplacement 1) | Pause correcte ; joueurs 2-4 exclus. | À adapter | Ouvrir pour l'emplacement du héros local. | S |
| `Engine.time_scale` | `hud.gd:472`, `:478` (remise à 1,0 seulement) | Aucun ralenti, aucun arrêt sur image global ; ultimes et esquives n'y touchent pas. | OK | Rien ; garder la règle ADR-0005. | — |
| Arrêt sur image | `feedback_service.gd:203-223` (fige des nœuds, plafond 120 ms/s) | Local. | OK | Vérifier en réseau qu'il ne fige que l'affichage du client. | — |
| Suspension | `wave_manager.gd:661-679`, `:711` (un seul `_player.save_state`) ; `match_server.gd:647-650` | Solo par conception (Profil R13). | OK (multi : désactivé) | Déjà refusée si `heroes().size() != 1` (`wave_manager.gd:663`). | — |
| Durées en secondes | `player.gd:418`, `:428` (`_dash_cooldown_left - delta`, `_skill_cooldown_left - delta`, etc.) | Pas un problème de « joueur unique », mais ADR-0006 demande des ticks ; à 60 Hz fixe, `delta` est constant. | À adapter (dette) | Convertir progressivement en ticks pour la prédiction/réconciliation. | M |

### 4.4 Progression, offres, économie

| Système | Où | Ce qui suppose un joueur | Gravité | À changer | Effort |
|---|---|---|---|---|---|
| Gemmes d'XP | `xp_gem.gd:19`, `:36-50` ; vitesses 45 / 32 codées en dur `:45` | Visent le premier héros ; valeurs hors données. | Bloquant | Cible = héros vivant le plus proche (XP F5), recalculée ; vitesses dans `progression.json`. | S |
| Offres d'amélioration | `levelup_ui.gd:17` (`SLOT := 1`), `:324-325` (tirage à l'ouverture) ; `match_server.gd:70` (`offer_open` d'équipe) | File d'offres dans l'interface, un seul joueur servi. | Bloquant | File d'offres **par emplacement côté serveur** (tirée au level-up, Objets R6), `offer_open` par emplacement, l'interface affiche celle du héros local. | M |
| Offres de boss, Faille, Autel | `wave_manager.gd:157-166`, `:633-635` | Seul l'emplacement 1 est servi. | Bloquant | Une offre par emplacement concerné, envoyée au client de cet emplacement. | S |
| Relances | `match_server.gd:73-78`, `:365-373` ; affichage `hud_extra.gd:200` | Lecture de l'emplacement 1. | À adapter | Paramètre `slot`. | S |
| Uniques | `item_database.gd:56`, `:58` (`generate_unique("uniques:1", …)`) ; `roll_choices` `:33` ne transmet pas le flux | Toutes les Uniques tirées dans le flux du joueur 1 (voir 3.2). | À adapter | Dériver `uniques:<emplacement>` du flux reçu par `roll_choices` (ou passer l'emplacement). | S |
| Affichage de l'or et des matériaux | `wallet_bar.gd:13` (`slot := 1` par défaut, jamais réglé), `merchant_shop.gd:164`, `hud_sheet.gd:136` (`wallet(1)`) | Montre le portefeuille du joueur 1. | Cosmétique | Emplacement du héros local. | S |
| Portefeuilles, forge, primes | `match_server.gd:551`, `:556` (`grant(1, …)`), `:624-625`, `:630` (`RunForge.new(wallet(1))`), `:639` (or gagné de l'emplacement 1) | Primes et forge du seul joueur 1. | À adapter | Boucler sur les emplacements ; une forge par emplacement. | S |
| Butin au sol | `loot_pickup.gd:31-48` (par emplacement) ; repli `:205-209` sur le premier héros | Déjà par joueur. | OK | Le repli ne sert qu'aux tests. | — |
| Faille (récompense) | `rift_director.gd:129-146` | Récompense par héros vivant : conforme. | OK | — | — |
| Héros servi par la forge | `match_server.gd:499-508`, `:538-543` (`_heroes[0]`) | Un seul héros. | À adapter | `forge_hero(slot)`. | S |

### 4.5 Mort, vies, fin de partie

| Système | Où | Ce qui suppose un joueur | Gravité | À changer | Effort |
|---|---|---|---|---|---|
| Réapparition | `match_server.gd:91-92`, `:263-293` | Une seule réapparition en attente ; vies partagées ; délai fixe 3 s. | Bloquant | Un compteur de réapparition **par héros** ; en coop, pas de vies et `T_coop(t)` (déjà codé, `match_math.gd:44-46`) ; constantes 5 / 0,5 / 20 à passer dans `arena_waves.json`. | M |
| Défaite d'équipe | `match_server.gd:275-279` + `match_math.gd:75` | `team_wiped` sait gérer « respawning » et « disconnected », mais ne reçoit que « dead » / « alive » : un héros en attente de réapparition compte comme mort, et aucun héros n'est jamais « déconnecté ». | À adapter | Produire les états `respawning` et `disconnected` par héros. | S |
| Abandon et déconnexion | `match_server.gd:355-356` ; `pause_menu.gd:108-131` | Abandon = fin de partie pour tous. | Bloquant | En multi : le joueur quitte, son emplacement est gardé (règle à trancher, 3.3 n° 2). | M |
| Fin de partie et profil | `match_server.gd:133-134` (`"arena_solo_" + mode`, `_heroes[0]`), `:329-336` (niveau et héros du joueur 1) | Le mode transmis au profil est toujours « solo ». | À adapter | Mode `arena_coop_*` (le profil ignore déjà le multi, `profile_service.gd:458-463`) ; statistiques par joueur sur l'écran de fin. | S |
| Écran de fin | `hud.gd:460-479` (un résumé) | Un seul joueur résumé. | Cosmétique | Tableau par joueur. | S |

### 4.6 Ennemis et boss

| Système | Où | Ce qui suppose un joueur | Gravité | À changer | Effort |
|---|---|---|---|---|---|
| Ciblage des ennemis | `enemy_base.gd:323-342`, `:725-743` | Déjà N héros (menace). | OK | Utiliser la propriété `slot` (4.1). | — |
| Projectiles ennemis | `projectile.gd:41` (premier héros), `:122-126` | Un orbe renvoyé prend la stat de dégâts et le crédit du **joueur 1**, même si c'est le joueur 3 qui l'a renvoyé. Le test de touche (`:110-116`) vise bien tous les héros. | À adapter | Mémoriser le héros qui renvoie l'orbe. | S |
| Pétard, ondes de choc des boss | `petard.gd:76`, `boss_base.gd:276-278` | Parcourent tous les héros. | OK | — | — |
| PV et déséquilibre des boss | `boss_base.gd:65-70`, `:337-340` | N = héros inscrits, conforme. | OK | Décider si un joueur déconnecté compte (N « connectés » ?). | — |
| Marques du Fantassin | `player.gd:1971-2013` | Une étiquette par ennemi, partagée. | À adapter | Marques indexées par héros (emplacement) ; état hors du `Label3D`. | S |
| Boss adaptatifs | — (non codé) | — | — | À concevoir pour N héros dès le départ (GDD R8). | — |

### 4.7 Présentation : HUD, musique, sons, tutoriel, hub

| Système | Où | Ce qui suppose un joueur | Gravité | À changer | Effort |
|---|---|---|---|---|---|
| HUD | `hud.gd:80`, `hud_extra.gd:47`, `hud_sheet.gd:25`, `hud_danger.gd:19` (`get_first_node_in_group("player")`) | Affiche le premier héros. | À adapter | Brancher le HUD sur le héros local ; ajouter les portraits d'alliés (GDD HUD). | S (branchement) + M (portraits) |
| Délai de réapparition affiché | `hud_extra.gd:47-49`, `:181-183` | Un seul compte à rebours. | Cosmétique | Par héros. | S |
| Musique adaptative | `music_service.gd:142-150` (PV du premier héros) | Intensité calculée sur le joueur 1. | Cosmétique | Héros local. | S |
| Sons spatialisés | `audio_service.gd:159` (auditeur = caméra courante) | Correct si la caméra courante est celle du héros local (4.1). | OK | — | — |
| Réglages de secousse | `settings_service.gd:291` (tous les héros) | Sans effet sur les héros distants (leur caméra n'est pas affichée). | OK | — | — |
| Tutoriel | `src/levels/tutorial/tutorial.gd:32-35`, `:224-234` (un héros) | Solo par nature. | Cosmétique (hors périmètre) | Rien. | — |
| Hub | `src/levels/hub/hub.gd:117` (un héros instancié) ; `:622-630` (pause) | Le hub est solo ; le « salon » d'avant-partie (lobby : écran où les joueurs se regroupent avant de lancer) n'existe pas. | À adapter (à concevoir) | Salon de coop : choix des héros par joueur, graine, lancement par l'hôte. | L |

---

## 5. Synthèse

### 5.1 Les 5 chantiers de préparation les plus importants (dans l'ordre)

Tous peuvent se faire **sans une ligne de réseau**, en testant avec plusieurs héros dans la même partie, pilotés par
`submit_frame` (déjà prévu pour « réseau, rejeu, tests », `player.gd:388`). C'est ce qui rend le futur prototype
réseau petit.

1. **Plusieurs héros dans une partie (identité, héros local, gemmes).** `MatchServer` crée N héros depuis une liste de
   joueurs ; propriété `slot` (emplacement) stable, attribuée par le serveur au lieu de `heroes.find(hero) + 1` ;
   `is_local` et caméra courante seulement pour le héros local ; HUD, écran d'amélioration, affichage du portefeuille,
   Feedback (`local_hero`, bug inclus) et musique branchés sur le héros local ; **gemmes d'XP attirées vers le héros
   vivant le plus proche** (sans quoi le joueur 2 ne ramasse rien, `xp_gem.gd:19`) ; un test d'intégration « 2 héros »
   (le second piloté par `submit_frame`). Corrige d'un coup les 8 `get_first_node_in_group("player")` et les 2 accès au
   nœud `Player`. Effort : **M**.
2. **Mort, réapparition et départ par héros.** Réapparitions indépendantes (aujourd'hui une seule à la fois), coop
   sans vies avec `T_coop(t)` (formule codée mais jamais appelée), états « en réapparition » et « déconnecté » transmis
   à `team_wiped` (aujourd'hui seulement « mort » / « vivant »), abandon d'un joueur qui ne termine pas la partie des
   autres. Prérequis : Juan David tranche la règle de déconnexion (3.3 n° 2). Effort : **M**.
3. **Offres d'amélioration et hasard par joueur côté serveur.** File d'offres par emplacement dans `MatchServer`
   (tirée au level-up, Objets R6, ou GDD corrigé), `offer_open` par emplacement, offres de boss / Faille / Autel pour
   chaque joueur concerné, relances par emplacement, **Uniques tirées dans `uniques:<emplacement>`** (aujourd'hui
   `uniques:1` en dur, `item_database.gd:56` et `:58`). Effort : **M**.
4. **Rien ne met en pause en multi, tout passe par le serveur.** Mode de partie **explicite** (`solo` / `coop` / `pvp`)
   au lieu de « 1 héros = solo » (`match_server.gd:379-380`) ; menu pause et Forgeron via `set_paused` (ils le
   contournent aujourd'hui, `pause_menu.gd:66`, `forge_shop.gd:130`) ; Forgeron utilisable en coop (une forge et un
   portefeuille par emplacement, sans pause) ; Interagir devenu une entrée (`InputFrame`) ou une requête serveur avec
   le héros demandeur ; points d'intérêt qui gèrent plusieurs héros. Effort : **M**.
5. **Petites corrections « joueur 1 » du gameplay.** Orbe renvoyé crédité au bon héros, marques de Rouille par héros,
   mode « coop » transmis au profil, constantes de `T_coop` / `T_pvp` et vitesses des gemmes dans les données.
   Chacune **S**, ensemble **M**.

Hors de ces 5 chantiers : le **salon** de coop (4.7, effort L) et les écrans de coop (portraits d'alliés, écran de fin
par joueur). Ils n'empêchent pas de tester la coop sur une seule machine et viennent avec le réseau.

Ensuite seulement : **prototype réseau à 2 joueurs** (ADR-0015, étape 1 : mouvement + 1 ennemi, latence simulée
100 ms et 2 % de perte), qui doit aussi vérifier les API réseau de Godot 4.7 (`docs/engine-reference/godot/modules/networking.md`)
avant de passer ADR-0015 en `Accepted`.

### 5.2 Ce qui est déjà bien préparé (avec ses limites)

- **Serveur à tick fixe** : `MatchServer` détient horloge en ticks, phases, kills, résultat, portefeuilles, offres
  (`match_server.gd`), et refuse les actions hors autorité (`Rng.is_authority()` partout). *Limite* : il suppose encore
  un seul héros à plusieurs endroits (section 4).
- **Hasard à graine** : flux nommés et par emplacement, refus côté client, graine des flux jamais exposée
  (`rng.gd`, ADR-0007) ; critiques tirés seulement par le serveur (`combat.gd:71`). *Limite* : les Uniques n'utilisent
  que le flux du joueur 1 (3.2).
- **Entrées séparées de la simulation** : `LocalInput` → `InputFrame` → `submit_frame` (ADR-0010 appliqué).
  *Limite* : Interagir est encore lu hors `InputFrame` (4.2).
- **Équilibrage coop déjà codé et testé** : `M(N)` (vagues, Élites, plafond, gemmes), PV et déséquilibre des boss,
  partage d'XP à 15 m, ciblage par menace. Les délais `T_coop` / `T_pvp` sont **codés et testés mais jamais appelés**
  par `MatchServer` (3.2).
- **Économie par joueur** : butin, or, portefeuilles, relances, pactes, achats, récompense de Faille, tous indexés par
  emplacement. *Limite* : l'emplacement est la position du héros dans la liste (`heroes.find(hero) + 1`,
  `event_director.gd:143-146`, `rift_director.gd:169-171`), fragile dès qu'un joueur manque ou part.
- **Feedback local** : plus aucun `Engine.time_scale` en jeu ; arrêt sur image et secousses locaux. *Limite* : le bug
  de `local_hero()` (4.1).
- **Pause et offres en attente** : `set_paused` refuse la pause en multi ; écran d'amélioration sans pause, Tab / Échap,
  auto-ouverture à la mort (testé en mode forcé). *Limite* : le menu pause et le Forgeron contournent `set_paused`
  (`pause_menu.gd:66`, `forge_shop.gd:130`), et « solo » veut dire « un seul héros inscrit ».
- **Compatibilité des données** : `data_version` et `content_hash` figés au début de partie (`match_server.gd:111-112`),
  base de la poignée de main.
- **Profil** : une partie multi n'écrit rien (testé). *Limite* : `MatchServer` annonce toujours un mode
  `arena_solo_*` (`match_server.gd:134`).

### 5.3 Décisions à demander à Juan David

1. Règle de déconnexion unique : emplacement gardé toute la partie (Gestion R11), 60 s puis départ (ADR-0015 §10),
   portefeuille gardé 60 s (Monnaies) ? (3.3 n° 2)
2. Compensation de latence : 120 ms (ADR-0015, proposé) ou 150 ms (GDD Combat F10, validé) ? Utile seulement pour le
   PVP. (3.3 n° 1)
3. Offres en multi : tirées à la montée de niveau (GDD Objets R6, reproductible par graine) ou à l'ouverture (code
   actuel, cartes qui tiennent compte de l'inventaire du moment) ? (3.3 n° 3)
4. Série d'éliminations (+1 % de dégâts par tranche de 10 kills) : une série d'équipe (code) ou une par héros ? (3.3 n° 4)
5. Forgeron en coop : chacun sa forge à tout moment de pause, ou forge partagée ?
6. Un joueur déconnecté compte-t-il dans `N` pour `M(N)` et les PV des boss ?
