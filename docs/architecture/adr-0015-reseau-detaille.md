# ADR-0015: Réseau détaillé : transport, synchronisation, prédiction et compatibilité

## Status

Accepted

> **Accepté par Juan David le 2026-11-21** (réponse en direct : « Oui, je valide » : hôte-joueur, ENet d'abord derrière
> une prise interchangeable, Steam ensuite, authentification avant tout échange, 40 ko/s au plus par invité).

> **Who may move this to `Accepted`: the user, or `technical-director` on the
> user's explicit confirmation. No other agent, and no skill on its own.**
> Rédigé le 2026-11-08 en session autonome. **Aucune ligne de réseau n'est codée** ; ce document prépare l'Alpha et fixe ce qu'il faut prototyper.

## Date

2026-11-08

## Last Verified

2026-11-08

## Decision Makers

Juan David (auteur) + Claude

## Summary

Un serveur autoritaire à 60 Hz (ADR-0006) avec hôte-joueur (listen server) en coop, clients qui envoient des `InputFrame`, serveur qui diffuse des instantanés à 20 Hz avec interpolation, prédiction + réconciliation pour le seul héros local, et une poignée de compatibilité (version des données, empreinte de contenu, version du générateur d'arène, graine). Le transport est derrière une abstraction (`MultiplayerPeer`) pour décider plus tard entre ENet direct et Steam.

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Godot 4.7 (GDScript) |
| **Domain** | Networking |
| **Layer** | Foundation (Alpha) |
| **Knowledge Risk** | HIGH (réseau haut niveau de Godot 4.x ; 4.7 post-cutoff) |
| **References Consulted** | `docs/engine-reference/godot/modules/networking.md` |
| **Post-Cutoff APIs Used** | À vérifier : `ENetMultiplayerPeer`, RPC (`@rpc`), `MultiplayerSynchronizer`/`MultiplayerSpawner` en 4.7 |
| **Verification Required** | **Prototype à 2 joueurs en local avant l'Alpha** ; mesure de bande passante ; test de latence simulée (100 ms, 2 % de perte) |

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-0002, ADR-0006, ADR-0007, ADR-0009, ADR-0010, ADR-0011 |
| **Enables** | Épopées Réseau multijoueur (22), Objectifs PVP (23), Sessions & classement (32) |
| **Blocks** | Les épopées Alpha ci-dessus |
| **Ordering Note** | Précise l'ADR-0006 (autorité, tick fixe) sans le remplacer. |

## Context

### Problem Statement
L'ADR-0006 pose l'autorité serveur mais ne dit ni comment les clients se connectent, ni quoi envoyer, à quelle fréquence, ni comment gérer la latence et la compatibilité.

### Current State
Le jeu est solo ; `Rng.is_authority()` et `MatchServer` existent (autorité locale). Pas de pair réseau. Les entrées sont lues directement (ADR-0010 : `LocalInput` non fait).

### Constraints
- Coop 2–4 d'abord, PVP 2v2/3v3/5v5 ensuite (ordre fixé par la vision)
- Joueur seul, outils gratuits ; hébergement dédié hors budget → **hôte-joueur** par défaut
- 60 ennemis vivants (ADR-0012) : le trafic doit rester raisonnable

### Requirements
- Même graine + mêmes entrées ⇒ même simulation (ADR-0007)
- Refus propre d'un client incompatible, avec motif
- Reprise après déconnexion courte en coop

## Decision

1. **Topologie** : serveur autoritaire ; en coop, l'**hôte** exécute `MatchServer` et joue (listen server). Serveur dédié headless possible plus tard (même code, sans audio/UI). Pas de pair-à-pair sans autorité.
2. **Transport** : `MultiplayerPeer` abstrait ; premier choix `ENetMultiplayerPeer` (UDP, canaux : 0 fiable ordonné pour les événements, 1 non fiable pour les instantanés, 2 non fiable pour les entrées). Steam (relais) reste une option via un autre pair, décidée avec le choix du modèle économique.
3. **Poignée de main** : le client envoie `{protocol, data_version, content_hash, gen_version, game_version}` ; le serveur répond `ok` ou `refus + motif` (réutilise `GameData.is_compatible`, ADR-0001). Puis le serveur envoie `{master_seed, mode, mutateurs, héros}` ; le client appelle `Rng.begin_match(seed)` mais **n'utilise jamais** les flux de gameplay (ADR-0007) ; les flux cosmétiques sont locaux.
4. **Entrées** : à chaque tick de simulation (60 Hz), le client envoie un `InputFrame {tick, mouvement, caméra, boutons}` ; groupés par 2–3 trames par paquet avec les trames non acquittées (redondance contre la perte). Le serveur applique l'entrée au tick correspondant (tampon de gigue de 2 ticks), ou répète la dernière entrée si manquante.
5. **Instantanés** : le serveur diffuse à **20 Hz** l'état des entités pertinentes : position/vitesse/orientation (quantifiées 16 bits), PV, état d'animation/attaque, phase. Les clients **interpolent** entre deux instantanés (délai d'interpolation 100 ms) ; les événements discrets (mort, ramassage, offre d'objet, phase) passent en RPC fiable avec identifiant de tick.
6. **Prédiction** : le client prédit uniquement son héros (mouvement, dash, saut) avec les mêmes fonctions pures que le serveur, puis **réconcilie** à chaque instantané (correction douce si l'erreur < 0,5 m, téléportation sinon). Les ennemis, boss et projectiles ne sont jamais prédits.
7. **Dégâts et compensation** : les dégâts sont décidés par le serveur (`Combat.apply`, ADR-0004). Compensation de latence limitée : le serveur évalue les attaques du héros sur la position des cibles **rembobinée de la latence du client, plafonnée à 120 ms**. L'effet visuel local est immédiat (ADR-0005), les chiffres de dégâts confirmés par le serveur.
8. **Pertinence** : en PVE coop, tout est diffusé (l'arène est petite) ; au-delà de 60 entités ou en PVP, filtrage par distance (rayon 45 m) avec priorités (héros > boss > projectiles > ennemis > gemmes).
9. **Entités** : identifiant réseau 16 bits attribué par le serveur ; les clients instancient par `Spawner` à partir d'un type + paramètres ; toute entité spawnée sur le serveur est répliquée dans l'ordre.
10. **Déconnexion** : la partie coop continue ; le héros reste contrôlé par l'IA passive/invulnérable 60 s ; reconnexion avec la même identité et resynchronisation par instantané complet (`MatchServer.snapshot`, ADR-0011) ; au-delà, le joueur est considéré parti (défaite pour lui, ADR-0009).
11. **Confiance** : le serveur ne croit jamais le client (vitesse, cooldowns, dégâts, ressources, achats) ; validation de chaque entrée (vitesse maximale, fréquence des actions) ; limites de débit par client.
12. **Budget de bande passante** : cible < 40 ko/s descendants et < 6 ko/s montants par client en coop à 4 joueurs et 60 ennemis (à confirmer par le prototype).
13. **Mesures** : compteurs de latence, perte, taille des instantanés et corrections de prédiction, exposés en debug (`F3`).

### Architecture Diagram
```
Client: LocalInput -> InputFrame(tick) --canal 2--> Serveur (MatchServer, tick 60 Hz)
Serveur: simulation -> instantané 20 Hz --canal 1--> Clients (interpolation 100 ms)
Serveur: événements discrets --canal 0 (fiable)--> Clients
Client local: prédiction du héros <-> réconciliation à chaque instantané
```

### Key Interfaces
`NetSession.host(port)`, `NetSession.join(addr)`, `NetSession.on_handshake(info) -> {ok, reason}` ; `MatchServer.submit_input(peer, frame)` ; `SnapshotCodec.encode(entities, tick)` / `decode` ; `Prediction.reconcile(local_state, server_state)`.

### Implementation Guidelines
- Le serveur ne fait jamais confiance à une valeur du client (must never)
- Les fonctions de mouvement du héros sont pures et partagées client/serveur (must)
- Tout RPC porte un tick ou un identifiant de séquence (must)
- Aucun flux de gameplay (`Rng.stream`) n'avance côté client (must never)
- Les paquets d'instantané restent sous la MTU (≈ 1 200 octets) ou sont fragmentés par le codec (should)

## Alternatives Considered

### Alternative 1: Lockstep déterministe
- **Pros**: Très peu de bande passante
- **Cons**: Exige un déterminisme parfait des flottants et de la physique Jolt entre machines ; fragile avec 60 ennemis
- **Rejection Reason**: Non fiable avec la physique du moteur

### Alternative 2: Serveur dédié obligatoire
- **Pros**: Autorité propre, pas d'avantage à l'hôte
- **Cons**: Coût d'hébergement, hors budget pour un développeur seul
- **Rejection Reason**: Hôte-joueur d'abord ; dédié reste compatible

### Alternative 3: `MultiplayerSynchronizer` partout
- **Pros**: Peu de code
- **Cons**: Moins de contrôle du budget et de la quantification
- **Rejection Reason**: Utilisable pour l'inventaire/PV non critiques ; la boucle de mouvement garde son codec

## Consequences

### Positive
- Cohérent avec ADR-0006/0007/0011 ; la simulation reste testable sans réseau
- Compatibilité vérifiée avant de jouer

### Negative
- Prédiction/réconciliation : travail non trivial ; l'hôte a un avantage de latence

### Neutral
- Le solo n'est pas modifié (le serveur local est l'autorité)

## Risks
- API réseau 4.7 modifiée → prototype à 2 joueurs **avant** de figer l'ADR.
- NAT/pare-feu pour l'hôte-joueur → relais Steam ou redirection de port (décision modèle économique).
- Triche de l'hôte (il est le serveur) → acceptable en coop entre amis ; le PVP classé exigera un serveur dédié.

## GDD Requirements Addressed

| GDD System | Requirement | How This ADR Addresses It |
|------------|-------------|--------------------------|
| donnees-equilibrage.md | CA-06 refus d'un client de version différente | Poignée de main + `is_compatible` |
| gestion-de-partie.md | Reprise, déconnexion | Point 10 |
| controleur-du-heros.md | R8 entrées horodatées, serveur autoritaire | Points 4 et 6 |
| arene-procedurale.md | Même graine ⇒ même arène | `gen_version` dans la poignée de main |

## Performance Implications
- **CPU** : encodage d'instantanés < 0,3 ms par tick d'envoi (cible).
- **Memory** : historique de positions 250 ms par entité pour la compensation.
- **Network** : < 40 ko/s descendants, < 6 ko/s montants par client (cible).

## Migration Plan
1. Prototype à 2 joueurs en local (mouvement + 1 ennemi) pour vérifier l'API 4.7. 2. Extraire `LocalInput`/`InputFrame` (ADR-0010). 3. Poignée de main + graine. 4. Instantanés + interpolation. 5. Prédiction du héros. 6. Compensation de latence et filtrage de pertinence.

**Rollback plan** : le solo reste le chemin par défaut ; le réseau est une option de lancement.

## Validation Criteria
Prototype : 2 clients locaux jouent une tranche rapide avec 100 ms de latence simulée sans désynchronisation visible ; un client de version différente est refusé avec motif ; la bande passante respecte le budget.

## Précisions du 2026-11-21 (Horloge et compensation) — acceptées avec l'ADR le 2026-11-21

> Ajoutées après la relecture croisée de la conception multijoueur (`design/multijoueur/technique.md` §3.2 ter).
> Elles complètent les points 4 et 7 ci-dessus ; la sécurité de l'hôte, la reconnexion et le transport sont dans
> ADR-0016. Tant que cet ADR est `Proposed`, ces précisions le sont aussi.

**Horloge** (absente du point 4) : chaque client vit en avance sur l'hôte pour que son entrée du tick N arrive avant
que l'hôte calcule le tick N.
- Décalage client/hôte estimé par moyenne glissante (tick des instantanés + RTT mesuré).
- Avance = `ceil((RTT/2 + gigue) / 16,7 ms) + 1` ticks.
- Correction douce : horloge du client accélérée ou ralentie de `time_dilation_max` (5 %) au plus, sans saut sauf
  écart énorme (après une coupure). Jamais par `Engine.time_scale` (ADR-0011, alternative 2).
- Tampon de gigue de l'hôte : `jitter_buffer_ticks`, **3 par défaut** (les 2 du point 4 sont trop courts en Wi-Fi).
- Délai d'interpolation : `interp_delay_ms` = 2 périodes d'instantané (100 ms à 20 /s, ≈ 133 ms au repli à 15 /s).
- Toutes ces valeurs dans `assets/data/net.json`.

**Compensation** (corrige le point 7) : un plafond de 120 ms est plus court que le retard d'affichage du client lui-même
(`interp_delay_ms` 100 + tampon ≈ 50 + RTT/2), et contredit l'historique de 250 ms du même point. Proposé :
rembobinage = `RTT/2 + interp_delay_ms + jitter_buffer_ticks × 16,7 ms`, plafonné par `net.json` > `rewind_max_ms`,
**250 ms en coop PVE** (= l'historique). **Écart signalé** : le GDD `combat-et-degats.md` F10 fixe 150 ms au plus pour le
PVP au corps à corps, valeur de design maintenue jusqu'à décision de Juan David (décision 6 de `technique.md`).

> **Corrigé le 2026-12-16** (juge extérieur du lot 10, P1-1) : la formule ci-dessus est trop courte de RTT/2. L'invité
> voit le monde avec le retard du trajet descendant (RTT/2) plus l'interpolation, et son entrée met encore RTT/2 à
> monter, plus le tampon d'entrées de l'hôte. Le bon recul est `RTT + délai d'interpolation + tampon d'entrées`
> (`prediction_buffer_target` ticks pour un héros prédit, et non `jitter_buffer_ticks`). Voir « Précisions du
> 2026-12-16 » plus bas. Le rembobinage de la coop PVE n'est toujours pas branché : rien à corriger dans le code coop.

## Précisions du 2026-11-22 (Réplication E12-E17) — constatées à l'implémentation

- **Horloge d'affichage (E14a, essai du 2026-11-22)** : aucune accélération ni ralenti pour l'interpolation. La moyenne
  glissante du décalage suit un hôte 5 % plus rapide ou plus lent avec moins de 3 ticks d'écart et ne recule jamais
  (`tests/unit/net/net_clock_test.gd`). `time_dilation_max` reste réservé à l'avance des entrées (prédiction, J2).
- **Ordre de simulation chez un HÔTE EN LIGNE** : les boss y passent en fin de tick (priorité de physique 1000, entre
  deux portes de `HostReplicator`), après MatchServer, les héros, les ennemis et les projectiles. Ce créneau sert à
  reconnaître ce qu'un boss pose dans l'arène (marques au sol, accessoires, zones) sans toucher au code des boss. Effet
  de jeu accepté : dans un tick, un boss réagit aux positions de CE tick. Conséquence : **une même graine ne donne plus
  exactement la même partie en solo (ou coop locale) et en ligne** dès qu'un boss est là ; une partie en ligne reste
  déterministe pour elle-même (même ordre à chaque tick). Le solo, la coop locale et le test d'or ne changent pas. Ce qu'un boss pose hors de sa physique (`call_deferred`, tween, minuteur) n'est pas répliqué et se
  compte (`net_stats.decor_outside`, écran F3 et journal).
- **Effets visuels** : jamais un nœud répliqué (point ADR-0005). Les nœuds de `Fx` sont dans le groupe `fx` et ignorés ;
  un anneau posé par un boss est rejoué chez l'invité par ses paramètres (`E_FX`).

## Précisions du 2026-11-22 (Prédiction, J2 : E18a, E18b, E19) — décidées par l'essai E18a

> Elles précisent le point 6 (« mêmes fonctions pures que le serveur ») et le point 4 (« répète la dernière entrée »).
> Essai et mesures : `prototypes/rejeu-mouvement/README.md`.

- **Décision E18a : piste 1, rejeu PHYSIQUE des vitesses enregistrées.** Le héros prédit note, à chaque tick, la vitesse
  donnée à `move_and_slide` et la position obtenue. À un accusé qui s'écarte de plus d'1 cm, un corps fantôme (mêmes
  formes, calque 0) repart de la position confirmée et rejoue les ticks non confirmés.
  - Mesuré sous Jolt : 160 µs pour 10 rejeux, 0,4 mm d'écart moyen.
  - Le rejeu complet de l'état du contrôleur n'est pas plus exact. Le mouvement pur (piste 2) dépasse 5 cm contre les
    caisses basses et les piliers.
  - Aucun « état de mouvement copiable » n'est sorti de `player.gd`. E19a se réduit à l'historique de
    `src/net/prediction.gd`.
- **Repli limité au recul** : un recul est décidé chez l'hôte, et l'invité ne peut pas le prévoir. Il est rejoué par un
  modèle pur (décélération de 30 m/s², gravité, aucune entrée), puis le héros est étourdi le temps restant. Aucun geste
  ne passe en « mouvement confirmé par l'hôte ».
- **Accusé par invité** (`Prediction.encode_ack`, 34 o, avec chaque instantané) :
  - le dernier tick d'entrée de l'invité appliqué ;
  - la position et la vitesse du héros, son étourdissement et son contact avec le sol ;
  - son coup de combo et la recharge du dash ;
  - la profondeur du tampon d'entrées et les trames manquées.

  L'invité recale le coup du combo et la recharge du dash quand ils différaient. Sinon, un coup décalé chez l'hôte
  changeait le coup final de toute la série.
- **Correction** :
  - Sous 1 cm, l'écart est seulement reporté sur la position.
  - Jusqu'à 0,5 m, il est gommé à l'image : le corps et la caméra rejoignent le héros en quelques ticks.
  - Au-delà, le héros est posé tel quel. C'est une correction visible, comptée.
  - Pendant un recul, l'écart est gommé jusqu'à 3 m.
  - Le départ de partie et une réapparition sont des alignements, pas des erreurs.
- **Point 4 corrigé pour un invité prédit** : sans trame à un tick, son héros **attend** chez l'hôte (pas de pas
  simulé). Il ne répète pas la dernière trame. Ainsi, une trame en retard ne fait jamais dévier la trajectoire.
  - Au-delà de `prediction_hold_max_ticks` (6) ticks de suite, il répète comme avant.
  - Son tampon garde jusqu'à `prediction_jitter_buffer_ticks` (8) trames avant d'en fusionner.
- **Horloge** : l'invité vise `prediction_buffer_target` (2) trames d'avance dans le tampon de l'hôte.
  - Il fait 0, 1 ou 2 pas par image physique, avec une dilatation d'au plus ±5 %.
  - `Engine.time_scale` n'est jamais touché.
  - Une trame manquée n'accélère plus l'invité : quand le héros attend, elle ne coûte rien. Forcer l'accélération
    remplissait le tampon jusqu'aux fusions.
- **Exactitude** : l'invité simule la trame telle que l'hôte la lira (direction sur 8 bits, `InputChannel.as_received`).
  L'hôte reçoit aussi les stats de mouvement et de rythme du héros (`Prediction.MOTION_STATS`).
  - **Écart corrigé au passage** : un héros piloté par des trames orientait ses attaques, ruées et plongées sur un pivot
    immobile. L'hôte frappait donc dans la mauvaise direction pour un invité, depuis J1. Le pivot suit désormais le lacet
    de la trame.
- **Héros prédits** : `net.json > prediction_heroes` = `["fantassin"]`. La charge de Brèche (E19c), Sévère et Demain-9
  (E19d) restent placés par l'hôte, comme en J1.
- **Mesure** : `tools/net/run_two.sh predict 60` (ping + 100 ms, 2 % de perte dans chaque sens).
  - Deux passes, 1 137 et 1 142 accusés.
  - Écart moyen de 0,31 et 0,43 cm, max 41 cm.
  - 0 correction visible.
  - Toutes les empreintes identiques (58 et 55).

## Précisions du 2026-11-22 (Prédiction, J2 suite : rafales, E19c, E19d) — constatées au harnais

> Elles complètent la section précédente. Les valeurs entre parenthèses remplacent celles qu'elle donnait.

- **Pertes en rafales** : le Wi-Fi perd plusieurs paquets de suite. Le harnais les simule avec `--net-burst`
  (`src/net/loss_model.gd`, Gilbert-Elliott : rafales de 3 à 8 messages, 2 % de perte en moyenne).
  - **Paquet d'entrées v2** : 9 trames par paquet (au lieu de 3), qui couvrent une rafale de 8.
    - Trames de 6 octets : ticks implicites, lacet sur 16 bits.
    - Un paquet fait 59 o, environ 4,4 ko/s montants mesurés (budget du point 12 : < 6 ko/s).
  - **Chez l'hôte** (`NetSession.host_inputs`) :
    - le héros d'un invité prédit attend jusqu'à 10 ticks (au lieu de 6) ;
    - après une rafale, il joue deux trames par tick tant que plus de 4 attendent (rattrapage, même trajectoire) ;
    - son tampon garde 20 trames (au lieu de 8) avant d'en fusionner.
- **ENet ne jette plus nos paquets non fiables** (`throttle_configure`, décélération 0, `net.json > enet_throttle_*`).
  Après un pic de ping (début de partie, image longue), son étranglement par défaut jetait jusqu'aux trois quarts des
  entrées de l'invité pendant plusieurs secondes : 8 trames appliquées sur 32.
- **Quatre héros prédits** (`prediction_heroes`) :
  - **Compétence et ultime** partent tout de suite chez l'invité : mouvement, visuels, recharge. C'est une
    **prédiction** : l'hôte décide des effets (`Combat.apply` refuse sans autorité). L'invité ne rejoue pas l'annonce
    `E_HERO` de ses propres gestes.
  - **L'accusé grandit à 38 o** : recharge de la compétence (16 bits), blocage restant (récupération d'une percée ou
    d'un piqué ratés, ruée de Brèche, préparation de l'ultime de Sévère et de Brèche) et préparation de l'ultime.
  - **Recalages** :
    - un blocage plus long chez l'hôte est rejoué au modèle « héros qui freine » ;
    - un ultime lancé chez l'hôte seul part en retard chez l'invité, avec la préparation qui reste ;
    - un élan vertical de l'hôte (bond, rebond) est rejoué en chute libre jusqu'au sol ;
    - le combo se recale à la fin du coup en cours, jamais au milieu (ses phases sont choisies à son départ).
  - **Pas d'un kit hors glissement** (Aller-retour de Demain-9, `move_and_collide`) : il est noté et rejoué.
  - **Contact prédit** : les répliques n'ont pas de collision. Le piqué qui rebondit et la percée qui touche testent la
    réplique prolongée de sa vitesse × 0,18 s. L'hôte décide du vrai contact.
- **Écart corrigé depuis E13d** : chez l'invité, la jauge d'ultime restait à 254/255 quand l'hôte était plein. Un pas
  de quantification comparé à lui-même ne passait pas. Elle se met maintenant à jour dès un demi-pas.
- **Mesure** : `tools/net/run_two.sh predict 60` pour chaque héros (`--guest-hero=`), sous pertes uniformes et en
  rafales (`--burst`).
  - 0 correction visible dans chaque passe retenue.
  - Écart moyen de 0 à 0,22 cm.
  - Empreintes toutes identiques.

## Précisions du 2026-11-22 (Alpha entre amis, J3 : E22, E23, E26, E27, E28) — constatées à l'implémentation

- **Protocole 2** (`Handshake.PROTOCOL_VERSION`) : salon complet, événement `E_TEAM`, reconnexion. Un invité d'une
  autre version est refusé avec le motif « protocol ».
- **Salon (E23)** :
  - L'invité envoie son héros et « prêt » (`_rpc_lobby_choice`, vérifié par l'hôte).
  - L'hôte diffuse joueurs, prêts, mode et difficulté (`_rpc_lobby`).
  - Un même héros peut être pris par plusieurs joueurs (GDD Multijoueur PVE, règle 1).
  - « Lancer » attend que tous les invités soient prêts.
- **Portraits des alliés (E22)** : `E_TEAM` = [[emplacement, niveau, offres en attente]…], envoyé quand la liste change.
  Vie et à terre viennent déjà des répliques et de `E_DOWNS`.
- **Reconnexion (E26)** :
  - **L'invité coupé garde son arène.** Il réessaie toutes les `reconnect_retry_s` (2 s) avec (emplacement, secret de
    128 bits), jusqu'à la fin du délai de grâce.
  - **L'hôte rouvre les connexions** (`refuse_new_connections` faux) seulement tant qu'un emplacement attend son
    joueur. Il n'admet qu'un retour avec le bon secret dans le délai (`SlotRegistry.try_rejoin`). Tout autre bonjour
    reçoit « in_progress », un mauvais secret « bad_rejoin ».
  - **Au retour**, l'hôte envoie l'image complète des entités (`HostReplicator.full_image` : une création par entité
    avec son état actuel, l'état de la partie, `E_DOWNS`, `E_TEAM`), puis l'état du joueur et ses offres en attente.
    L'invité reconstruit ses répliques, et son héros prédit se recale au premier accusé.
  - Harnais : `tools/net/run_two.sh reconnect 40` (coupure de 6 s) : même emplacement, empreintes identiques avant et
    après.
- **Ouverture du port (E28)** : `src/net/upnp_helper.gd`.
  - `UPNP.discover` s'exécute dans un fil. La redirection est finie (`upnp_lease_s`) et supprimée en quittant.
  - Une adresse externe CGNAT (100.64.0.0/10) ou privée (deux box) n'ouvre rien : le salon conseille Tailscale /
    ZeroTier.
  - Jamais pour un bot, un test ou un transport autre qu'ENet.
  - Délai de connexion de l'invité : 8 s, avec un message clair.
- **Chargement de l'arène sans écran** (`src/core/load_policy.gd`) : jamais en arrière-plan avec le rendu factice.
  Son `RID_Owner` n'est pas protégé entre fils : un chargement en fil pendant la construction du décor donnait
  « Initializing already initialized RID », puis un plantage (signal 11 dans `arena_cour.gd`).

## Précisions du 2026-11-22 (soir) — fin de la coop

- **Protocole 3** : bonjour avec `rejoin_cold`, refus `rejoin_busy`, RPC `_rpc_marks`, « go » avec les mutateurs (et, pour un retour après
  redémarrage, `resume` et l'état du héros). Un invité en protocole 2 est refusé (« protocol »).
- **Retour après un redémarrage du jeu de l'invité** (point 10 étendu ; `src/net/rejoin_ticket.gd`) :
  - Pendant la partie, l'invité écrit toutes les 5 s un billet `user://net/rejoin.json` (adresse normalisée,
    emplacement, secret en hexadécimal, dernier signe de vie, data_version, identifiant de partie du profil). Il est
    effacé à toute fin normale (`leave`), sauf un essai de retour qui n'a pas atteint l'hôte.
  - Relancé, `join` lit le billet ; s'il vaut pour cette adresse (dernier signe de vie de moins de
    `reconnect_grace_s`), le bonjour porte emplacement, secret et `rejoin_cold`.
  - L'hôte admet ce retour comme une reconnexion (`try_rejoin`), puis envoie les réglages de la partie (`_rpc_setup`
    avec `rejoin`). Le héros reste absent : immobile (trames nulles) et invulnérable. Au « prêt », l'hôte envoie « go »
    (`resume`, `save_state` du héros), puis la reprise habituelle (image complète, état du joueur, offres). Sans
    « prêt » dans 2 × `ready_timeout_s`, le joueur quitte la partie (« start_timeout »).
  - Ancienne liaison encore ouverte chez l'hôte (coupure pas encore vue, 15 s au plus avec `timeout_max_ms`) :
    **jamais d'expulsion sur la seule foi du secret** (un secret intercepté, ou deux jeux sur un même profil, ferait
    perdre sa place à un joueur présent ; relecture du 2026-11-22). L'hôte refuse alors les connexions
    (« Ta place t'attend encore », code `rejoin_wait` côté invité) ou, s'il en accepte déjà, répond `rejoin_busy`
    quand le secret est bon. Dans les deux cas l'invité garde son billet et réessaie.
  - Fenêtre du billet chez l'invité : `reconnect_grace_s` + `timeout_max_ms` + `rejoin_ticket_period_s` depuis le
    dernier signe de vie (`RejoinTicket.window_s`) ; l'hôte reste juge. Billet écrit par fichier temporaire renommé,
    seulement par l'instance qui tient le verrou du profil.
  - Fin de partie pendant le rechargement : la partie notée reprend dans le profil et compte avec le résultat de
    l'hôte. « go » de reprise : l'attente de l'image complète a son échéance (2 × `ready_timeout_s`).
  - État du héros repris : objets (512 au plus), PV, jauge ; le niveau arrive par l'état du joueur, comme pour un
    invité qui n'a jamais quitté.
  - Gains de méta : `ProfileService` ne compte pas au lancement une partie en réseau notée tant qu'un billet frais
    existe (`rejoin_pending`) ; le retour reprend la même partie (`resume_multi`), comptée une seule fois à la fin.
- **Mutateurs chez l'invité** : `MatchServer.adopt_mutators` (invité seulement) pose les mutateurs de l'hôte (bandeau,
  Nuit Néon, fiche du héros) sans brancher leurs crochets de jeu.
- **Marques de Rouille d'un invité Fantassin** (`src/net/mark_mirror.gd`) : l'hôte envoie à chaque invité Fantassin les
  changements de SES marques au rythme des instantanés, en message fiable (paquet plat [id, posées, plafond, seuil]) ;
  l'invité les recopie sur ses répliques (`rust_marks.gd > mirror` : pas de décompte local).

## Précisions du 2026-11-22 (nuit) — retours du premier test entre amis

- **Protocole 4** : `E_STATUS` porte trois entiers de plus (secondes avant la vague suivante, −1 hors pause ; emplacements
  que la pause attend, en bits ; surplus de pause à plusieurs en secondes). Nouvelles demandes fiables de l'invité
  `offer_shown` et `forge_shown` (`{on: bool}`), appliquées par l'hôte à l'emplacement de l'expéditeur, comme les autres
  demandes (débit borné). Un poste en protocole 3 est refusé (« protocol »).
- **Pause à plusieurs** (GDD Multijoueur PVE, règle commune 8, F14) : l'hôte décide seul de la fin de la pause
  (`WaveManager.break_held`) à partir des écrans ouverts que lui disent les postes. Un invité coupé n'est jamais attendu :
  ses écrans sont remis fermés à la coupure. L'horloge de rythme (`MatchServer.pace_clock`) est dérivée du tick et du
  surplus de pause ; le tick, lui, ne change pas (simulation, instantanés, compensation de latence).
- **Retour au salon après la partie** (« Rejouer ensemble », règle commune 9) : sur une victoire ou une défaite, la
  session ne se ferme plus. Transitions nouvelles RUNNING → HOSTING (hôte) et RUNNING → LOBBY (invité) ; tout ce qui
  tient à la partie est oublié (`_clear_match` : réplication, prédiction, reconnexion, billet de retour), la connexion,
  les emplacements, les secrets et les réglages du salon restent. L'hôte rouvre le salon aux nouveaux venus
  (`refuse_new_connections` faux), libère les emplacements des invités coupés et donne à chaque invité un **tampon
  d'entrées neuf** (les ticks de l'invité repartent de 0 dans la partie suivante ; trouvé par le harnais à deux
  processus, test `test_players_start_a_second_match_from_the_same_lobby`). Le premier changement de scène décide :
  l'accueil garde la session (le salon s'y rouvre), toute autre scène la ferme. Un abandon de l'hôte ferme la session
  comme avant. Harnais : `tools/net/run_two.sh replay 15`.

## Précisions du 2026-12-16 (PvP Débordement en ligne, lot 10) — décidées à l'implémentation et après le juge extérieur

- **Recul des coups héros → héros** (`src/net/pvp_rewind.gd`) : `recul = RTT + interpolation PvP + tampon d'entrées`,
  plafonné par `net.json > pvp_rewind_max_ms` = **150 ms** (choix de Juan David, GDD Combat F10). RTT mesuré par
  l'application (ping numéroté, l'heure d'envoi reste chez l'hôte). Aucun horodatage du client n'est cru. À 20
  instantanés par seconde : 100 ms d'interpolation + 33 ms de tampon, le plafond est donc atteint dès **17 ms**
  d'aller-retour ; au-delà, l'invité vise un adversaire plus ancien que ce que l'hôte accepte de rembobiner, de
  `RTT − 17 ms`.
- **Seuls les coups directs sont rembobinés** : mêlée, plongeon, ruée, piqué, annoncés par `HitQuery.direct(héros)`
  juste avant leur requête. L'attaquant n'est jamais deviné. Projectiles (tête chercheuse comprise), remparts de
  Brèche, croissants de Sévère, traînées, échos, objets et Second souffle sont jugés au présent, quel que soit leur
  lanceur. Conséquence connue : Brèche et Sévère, qui frappent à distance, n'ont pas de compensation sur leur attaque
  de base. Rembobiner un projectile demanderait de figer le recul au tick du tir et de viser la cible rembobinée :
  non fait, à décider.
- **Favor-the-shooter borné** : la victime peut être touchée jusqu'à 150 ms après être partie (plus sa propre latence
  d'affichage). Son esquive et sa garde restent jugées au présent (`Combat.apply`) : une esquive vue chez elle la
  protège.
- **Fenêtre de duel** : l'état « Brèche ouverte » est noté à chaque tick avec les positions et jugé au tick
  rembobiné. Un invité a la même fenêtre que l'hôte, décalée de son recul.
- **Interpolation en PvP** : `pvp_interp_delay_ms` (66) n'est jamais appliqué sous 2 périodes d'instantané, mesurées
  chez l'invité : 100 ms à 20 /s, 133 ms au repli à 15 /s. 66 ms ne deviendraient effectifs qu'à 30 instantanés par
  seconde (≈ +50 % de débit descendant) : proposé, non fait.
- **Brèches datées** : chaque changement de collision des portails part `pvp_breach_notice_ticks` (60) ticks avant son
  effet, avec son tick d'effet chez l'hôte. L'invité le garde et bascule quand la prédiction de son héros atteint ce
  tick (l'hôte lui donne l'avance de ses ticks dans l'état du joueur, clé `lead`).
- **Point 7, effet local immédiat** : chez l'invité, le coup prédit de son héros sur un héros adverse reçoit tout de
  suite un éclat, un son et un court arrêt sur image du héros local (`pvp.json > combat > predicted_hit`). PV,
  chiffres et recul restent ceux de l'hôte ; un coup refusé n'est pas annulé à l'écran.
- **Invité coupé en PvP** (corrige le §10 pour ce mode) : pas de corps immobile et invulnérable. Un bot de l'hôte
  (`pvp_bot_pilot.gd`) tient le héros jusqu'au retour du joueur ou la fin du délai de grâce.
- **Constat à traiter hors de ce lot** : la « perte » lue sur ENet (`packet_loss`) vaut 3 à 8 % en boucle locale sans
  aucune perte (mesure du 2026-12-16, latence et perte simulées à 0). Elle compte les renvois de paquets fiables dont
  l'accusé arrive après `RTT + 4 × variance` ; le jeu ne sert ENet qu'une fois par image (16,7 ms), l'accusé tarde donc
  d'une image de temps en temps. Le repli à 15 instantanés par seconde (ADR-0016 point 11, seuil 5 %) se déclenche
  sur cette fausse perte.

## Related
- design/gdd/gestion-de-partie.md
- design/gdd/controleur-du-heros.md
- ADR-0006, ADR-0007, ADR-0009, ADR-0010, ADR-0011
