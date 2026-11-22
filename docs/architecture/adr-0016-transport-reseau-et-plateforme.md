# ADR-0016: Transport réseau et plateforme : ENet d'abord derrière une interface, Steam ensuite

## Status

Accepted

> **Accepté par Juan David le 2026-11-21** (réponse en direct : « Oui, je valide » : hôte-joueur, ENet d'abord derrière
> une prise interchangeable, Steam ensuite, authentification avant tout échange, 40 ko/s au plus par invité).

> **Who may move this to `Accepted`: the user, or `technical-director` on the
> user's explicit confirmation. No other agent, and no skill on its own.**
> Rédigé le 2026-11-21 en session autonome (conception multijoueur), révisé le même jour après relecture croisée d'un
> `network-programmer`. **Aucune ligne de réseau n'est codée.** Étude complète, mesures et sources :
> `design/multijoueur/technique.md`.

## Date

2026-11-21

## Last Verified

2026-11-21

## Decision Makers

Juan David (auteur, décision à prendre) + Claude (directeur technique, proposition)

## Summary

ADR-0015 laisse ouvert le choix entre ENet direct et Steam et ne dit ni comment on trouve une partie, ni comment
l'hôte se protège avant la poignée de main, ni comment on reconnaît sans usurpation un joueur qui revient. Proposition :
le jeu ne parle au transport qu'à travers `NetSession` et trois interfaces (`NetTransport`, `LobbyService`,
`PlayerIdentity`) ; ENet est implémenté en premier (0 €), Steam (GodotSteam GDExtension) ensuite, sans toucher au
gameplay ; l'hôte n'accepte aucun RPC avant authentification et reconnaît un joueur par un secret qu'il a lui-même tiré.

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Godot 4.7 (GDScript), éditeur installé 4.7.2 |
| **Domain** | Networking |
| **Layer** | Foundation (Alpha) |
| **Knowledge Risk** | HIGH (4.7 post-cutoff ; GodotSteam est une extension tierce qui suit chaque version de Godot) |
| **References Consulted** | `docs/engine-reference/godot/modules/networking.md` (dont `SceneMultiplayer.auth_callback`), `docs/engine-reference/godot/breaking-changes.md` (aucun changement réseau listé en 4.5–4.7), `docs/engine-reference/godot/VERSION.md`, `prototypes/reseau-2-instances/RAPPORT.md` (mesures du 2026-11-21) |
| **Post-Cutoff APIs Used** | Moteur, à vérifier en 4.7.2 : `ENetMultiplayerPeer`, `SceneMultiplayer` (`auth_callback`, `auth_timeout`, `send_auth`, `complete_auth`, `allow_object_decoding`, `refuse_new_connections`), `ENetPacketPeer.set_timeout`, `Crypto.generate_random_bytes`, `UPNP`, `MultiplayerPeerExtension`. Extension tierce : **GodotSteam GDExtension v4.24** (Asset Store, 10/11/2026, Godot 4.4.1 minimum, liste Godot 4.7.2, MIT ; page lue le 2026-11-21) |
| **Verification Required** | 1) Prototype ENet : **fait** (connexion, poignée de main, refus avec motif, 22,95 ko/s à 20 instantanés/s). 2) Avant l'alpha par Internet : un RPC `any_peer` envoyé avant `complete_auth` est rejeté. 3) Avant l'étape Steam : GodotSteam GDExtension seule chargée par l'éditeur officiel 4.7.2, et présence de `SteamMultiplayerPeer` (incluse ou extension séparée : non dit par les pages lues), test avec l'App ID 480. 4) Mesure sous clumsy à 100 ms / 2 % (non faite par le prototype). |

> **Note**: Godot 4.7 est postérieur à la date de connaissance du modèle (VERSION.md) : toute API citée doit être
> vérifiée dans la documentation 4.7 avant implémentation.

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-0006 (Accepted), ADR-0015 (Proposed), ADR-0007, ADR-0009, ADR-0010, ADR-0011 |
| **Enables** | Épopées Réseau multijoueur (22), Sessions & classement (32) |
| **Blocks** | Le code de connexion de l'Alpha (transport, sécurité de l'hôte, salons, reconnexion) |
| **Ordering Note** | Précise les points 2 (Transport), 3 (Poignée de main), 10 (Déconnexion), 11 (Confiance) et 12 (Budget) d'ADR-0015 sans les remplacer ; l'horloge et la compensation sont précisées dans ADR-0015 lui-même (section « Précisions du 2026-11-21 »). Les deux ADR passent à `Accepted` ensemble ou pas du tout. |

## Context

### Problem Statement
ADR-0015 §2 pose `MultiplayerPeer` comme abstraction et ENet comme premier choix, mais repousse Steam à la décision
du modèle économique. Quatre sujets ne sont couverts ni par `MultiplayerPeer` ni par ADR-0015 :
1. **Trouver** une partie (adresse IP ou salon Steam).
2. **Protéger l'hôte** : un RPC `@rpc("any_peer")` est appelable par toute machine connectée, y compris avant la poignée
   de main qui vérifie sa version.
3. **Reconnaître** un joueur qui revient sans qu'un autre puisse se faire passer pour lui (l'identifiant de pair de Godot
   change à chaque connexion ; un identifiant déclaré par le client peut être recopié).
4. **Resynchroniser** : `MatchServer.snapshot()` (`src/gameplay/match/match_server.gd`, l. 647) ne contient que tick,
   kills, réapparitions, rerolls, forge, statistiques et mutateurs — ni portefeuilles, ni héros, ni objets, ni offres
   en attente, ni entités.

### Current State
- Solo uniquement. `MatchServer` est l'autorité locale ; `Rng.is_authority()` lit `multiplayer.is_server()`.
- `LocalInput` / `InputFrame` existent ; `MatchServer.submit_input` n'existe pas encore.
- Prototype jetable `prototypes/reseau-2-instances/` fait le 2026-11-21 : ENet 4.7.2 fonctionne, poignée de main et
  refus avec motif fonctionnent, instantané compact de 1 135 octets (un paquet) = 22,95 ko/s à 20 /s.
- Aucun `export_presets.cfg` (`project.yaml` > `commands.build` non configuré).
- Modèle économique non décidé (`design/gdd/game-concept.md`) ; plateforme visée : PC Windows, Steam.

### Constraints
- Développeur seul, débutant, ≈ 5 h/semaine : chaque étape doit être testable seul sur un PC.
- Outils gratuits jusqu'à la décision Steam. Steam Direct : **100 $ par jeu, non remboursables, récupérés après 1 000 $
  de revenus bruts ajustés** (page Steamworks « appfee », lue le 2026-11-21). Steam Playtest est une application
  « enfant » du jeu : il exige le même App ID payé (page « playtest », lue).
- Le solo ne doit jamais dépendre d'un service en ligne ni de Steam.
- Déterminisme et autorité serveur inchangés (ADR-0006, ADR-0007) : aucun tirage de `Rng` hors gameplay serveur.

### Requirements
- Changer de transport sans modifier une ligne de gameplay.
- Aucun message de jeu accepté d'une machine non authentifiée.
- Reconnexion dans les 60 s avec le même emplacement (GDD Gestion de partie CA-15 ; Monnaies : portefeuille 60 s), sans usurpation possible.
- Un budget de bande passante unique, cohérent avec la mesure, qui couvre le montant de l'hôte.

## Decision

1. **Une porte d'entrée, trois interfaces.** `NetSession` (seul code autorisé à créer ou remplacer
   `multiplayer.multiplayer_peer`) s'appuie sur :
   - `NetTransport` : **fabrique** le pair (`make_server_peer(config) -> MultiplayerPeer`,
     `make_client_peer(target) -> MultiplayerPeer`) et publie des mesures (`stats() -> Dictionary`). Implémentations :
     `OfflineTransport` (solo), `EnetTransport`, plus tard `SteamTransport`. Pour les tests : `FakeTransport` en mémoire.
   - `LobbyService` : comment on se trouve. **Une seule implémentation jusqu'à Steam** : `DirectLobby` (adresse IP ou nom
     Tailscale + port). Puis `SteamLobby` (salons, invitations).
   - `PlayerIdentity` : qui est ce joueur. **Une seule implémentation jusqu'à Steam** : `HostSecretIdentity` (point 4).
     Puis `SteamIdentity` (SteamID **de la connexion**, fourni par Steam, jamais déclaré par le client).
   Le gameplay, `MatchServer` et l'interface ne voient jamais `ENetMultiplayerPeer` ni GodotSteam : ils utilisent
   `multiplayer` (RPC, `is_server()`) et des **emplacements** (`slot`). L'entrée réseau arrive par
   `MatchServer.submit_input(slot, frame)` (jamais un identifiant de pair).
2. **`SlotRegistry`** (`RefCounted`, testable sans réseau) : associe identifiant de pair ↔ emplacement ↔ identité, gère
   l'état « absent » et le délai de grâce **en ticks de `MatchServer`** (pas en temps réel), et répond à
   `slot_for_sender(peer_id) -> int` (−1 si inconnu).
3. **Sécurité de l'hôte** (règles « must », avant toute partie par Internet) :
   - `SceneMultiplayer.auth_callback` + `auth_timeout` (`net.json` > `auth_timeout_s`, 5). Le client envoie par
     `send_auth` un « bonjour » dont le **premier champ est la version du protocole**, puis `data_version`,
     `content_hash`, `gen_version`, `game_version`, `transport`, `version_id` (`BuildInfo`, ex. `0.1.0-b3-d21`), et
     éventuellement (emplacement, secret) pour une reconnexion. L'hôte n'appelle `complete_auth` qu'après acceptation ;
     sinon il répond un motif et coupe. **Aucun RPC n'est échangé avant `complete_auth`** (évite aussi les erreurs de
     cohérence des RPC entre versions différentes).
   - Chaque RPC exécuté sur le serveur commence par `SlotRegistry.slot_for_sender(multiplayer.get_remote_sender_id())` ;
     un expéditeur sans emplacement accepté est ignoré et compté (limite de débit d'ADR-0015 §11).
   - `allow_object_decoding = false` ; `create_server(port, 3)` (3 invités en coop à 4).
   - En partie, `refuse_new_connections = true`, sauf tant qu'un emplacement attend une reconnexion ; l'authentification
     n'accepte alors que le secret attendu.
4. **Reconnexion sans usurpation** : à l'acceptation, l'hôte tire pour l'emplacement un **secret de 128 bits** avec
   `Crypto.generate_random_bytes(16)` (générateur cryptographique ; **jamais** `Rng`, réservé au gameplay, ADR-0007) et
   l'envoie **au seul client concerné** dans la réponse d'authentification. Le secret vaut pour la partie en cours
   seulement et n'est jamais diffusé aux autres. Se reconnecter = présenter (emplacement, secret) dans le « bonjour ».
   Sous Steam : SteamID de la connexion.
5. **Resynchronisation** : à la reconnexion, l'hôte envoie en **fiable sur le canal 0** `MatchServer.slot_snapshot(slot)`
   (héros : position, PV, objets, compétences et recharges ; portefeuille ; offres en attente) et une **image complète
   des entités** (ennemis, projectiles, gemmes) ; le client reste **figé** (écran « Reconnexion… ») jusqu'à réception.
   Aucun état de `Rng` n'est envoyé.
6. **Détection et délais** (données dans `assets/data/net.json`, aucune constante en dur) : `reconnect_grace_s = 60`
   (une seule valeur, lue aussi par la règle du portefeuille, convertie en ticks) ; `ENetPacketPeer.set_timeout` appliqué
   des deux côtés avec `timeout_min_ms = 3000`, `timeout_max_ms = 15000` (défauts ENet : 32 / 5 000 / 30 000 ms).
   **15 s depuis le 2026-11-22** (8 s avant) : un PC lent (vu en rendu logiciel, images de plus de 5 s) était coupé au
   premier affichage d'un ennemi ; l'invité précharge aussi les scènes répliquées pendant son chargement.
7. **ENet d'abord** (alpha entre amis) : canaux d'ADR-0015 §2 ; connexion par IP ou par réseau privé (Tailscale /
   ZeroTier, avec règles d'accès limitées au port UDP du jeu) ; datagrammes **< 1 200 octets** (MTU de 1 280 du tunnel
   WireGuard de Tailscale) ; délai de connexion côté invité limité, avec message clair. **UPnP** ensuite : `discover()`
   dans un `Thread` (appel bloquant) ; redirection à durée finie, supprimée en quittant (`delete_port_mapping`) ; un
   succès de `add_port_mapping` ne vaut pas joignabilité : si `query_external_address()` renvoie une adresse privée ou de
   la plage **100.64.0.0/10** (CGNAT), afficher « connexion directe impossible ».
8. **Steam ensuite** (après l'achat de l'App ID) : **GodotSteam GDExtension** (v4.24 ou suivante) avec l'éditeur
   officiel ; **jamais de module GodotSteam en plus** (la page de l'Asset Store interdit le mélange ; le code module et
   GDExtension est fusionné depuis le 22/08/2026). Relais Steam (SDR) par défaut. App ID 480 pour prototyper, jamais pour
   distribuer. ENet reste disponible (réseau local, futur serveur dédié).
9. **Ordre des instantanés** : Steam ne garantit pas l'ordre des envois non fiables. Le codec d'instantanés **jette tout
   instantané dont le tick est ≤ au dernier appliqué** (règle « must », testée), quel que soit le transport.
10. **Simulateur de latence** : d'abord **clumsy** (Windows, outil externe) ; plus tard, une enveloppe
    `MultiplayerPeerExtension` dans `NetTransport`, qui **ne jette que les envois non fiables** et **retarde les autres
    en conservant l'ordre** (jeter un envoi fiable au-dessus d'ENet le perd pour de bon). Les mesures passent par
    `NetTransport.stats()` (l'enveloppe masque l'accès direct aux statistiques d'ENet). Debug uniquement.
11. **Budget de bande passante de référence** : ADR-0015 (< 40 ko/s descendant, < 6 ko/s montant par invité), plus un
    plafond pour l'hôte : **montant total ≤ 60 % du débit montant mesuré chez l'hôte** (`net.json` >
    `host_upload_share`, 0,6). Référence mesurée : ≈ 25 ko/s par invité à 20 /s (22,95 ko/s mesurés + ≈ 0,7 ko/s
    d'en-têtes IP/UDP + ≈ 1-2 ko/s d'événements), ≈ 75 ko/s de montant pour l'hôte à 4 joueurs. Les événements d'un
    instantané sont regroupés en **un seul RPC fiable**. **Repli automatique à 15 instantanés/s** (≈ 57 ko/s pour l'hôte)
    au-delà du plafond. **ADSL à 4 joueurs : non garanti.** Mise en œuvre (2026-11-22) : le débit montant de l'hôte ne se
    mesure pas ; sa saturation se voit à la perte ou au ping des invités (`net.json` > `snapshot_fallback_*` :
    5 % ou 250 ms pendant 3 s → 15 /s ; retour à 20 /s après 10 s saines ; `NetSession.send_rate`).
12. **Pas de pair-à-pair, pas de migration d'hôte** : si l'hôte quitte, fin de partie propre pour tous. Contre le plantage
    de l'hôte, proposé (à faire valider, touche ADR-0009/0011) : un **point de sauvegarde fiable des gains de méta à chaque
    fin de vague**, écrit par chaque joueur dans son propre profil.
13. **Rejeu** : l'hôte peut enregistrer graine, versions et, à chaque tick, l'`InputFrame` **réellement appliquée** par
    emplacement (après tampon de gigue et répétition) ; c'est la base des rapports de bug rejouables.

### Architecture Diagram
```
Menus (Héberger / Rejoindre / plus tard Inviter)
   |
NetSession ──> LobbyService   (DirectLobby ; plus tard SteamLobby)               : se trouver
           ──> PlayerIdentity (HostSecretIdentity ; plus tard SteamIdentity)     : se reconnaître
           ──> NetTransport   (Offline | Enet | Fake ; plus tard Steam) [+ simulateur debug]
                   |  make_server_peer / make_client_peer
          multiplayer.multiplayer_peer  ── auth_callback : aucun RPC avant complete_auth
                   |
          SlotRegistry (pair <-> slot <-> identité, délai de grâce en ticks)
                   |
MatchServer.submit_input(slot, frame) / RPC validés par slot / Rng.is_authority()
```

### Key Interfaces
`NetSession.host(mode_info) -> Error`, `NetSession.join(target) -> Error`, `NetSession.leave()` ;
`NetTransport.make_server_peer(config) -> MultiplayerPeer`, `NetTransport.make_client_peer(target) -> MultiplayerPeer`,
`NetTransport.stats() -> Dictionary` ; `LobbyService.create(info)`, `LobbyService.join(target)`, `LobbyService.can_invite() -> bool` ;
`PlayerIdentity.credentials(slot) -> PackedByteArray` ; `SlotRegistry.accept(peer_id, identity) -> int`,
`SlotRegistry.slot_for_sender(peer_id) -> int`, `SlotRegistry.mark_absent(slot, tick)`, `SlotRegistry.try_rejoin(peer_id, slot, secret) -> bool` ;
`MatchServer.submit_input(slot, frame)`, `MatchServer.slot_snapshot(slot) -> Dictionary` ;
signaux `NetSession.peer_joined(slot)`, `peer_left(slot, reason)`, `peer_rejoined(slot)`.
Noms provisoires : le `lead-programmer` les fixe à l'implémentation dans les limites de cet ADR.

### Implementation Guidelines
- Seul `NetSession` crée ou remplace `multiplayer.multiplayer_peer` (must)
- Aucun RPC accepté avant `complete_auth` ; chaque RPC serveur vérifie l'emplacement de l'expéditeur (must)
- `allow_object_decoding` reste à false (must never true)
- Aucune classe GodotSteam ni `ENetMultiplayerPeer` hors des implémentations de `NetTransport` / `LobbyService` / `PlayerIdentity` (must never)
- L'identité d'un joueur n'est jamais l'identifiant de pair de Godot ni une valeur déclarée par le client (must never)
- Les secrets viennent de `Crypto`, jamais de `Rng` (must never)
- Tout instantané de tick ≤ au dernier appliqué est jeté (must)
- Le solo n'appelle aucun service en ligne et démarre sans Steam (must)
- Le simulateur de latence n'est pas activable dans un build de distribution et ne jette jamais un envoi fiable (must never)
- Toute valeur réseau (port, délais, plafonds, fréquences, simulateur) est dans `assets/data/net.json` (must)

## Alternatives Considered

### Alternative 1: Steam tout de suite
- **Description**: Intégrer GodotSteam dès maintenant.
- **Pros**: Relais et invitations dès le début ; un seul transport à maintenir.
- **Cons**: 100 $ non remboursables et un délai avant de distribuer ; App ID 480 seulement en attendant ; une extension tierce de plus à suivre à chaque version de Godot ; tests à deux comptes Steam (difficile seul sur un PC).
- **Estimated Effort**: Moyen, mais bloque les tests en solo sur un PC.
- **Rejection Reason**: Ajoute coût et dépendance avant que la coop fonctionne ; l'interface permet d'y venir sans réécriture.

### Alternative 2: ENet seul, définitivement
- **Description**: Pas de plateforme ; IP directe ou réseau privé pour toujours.
- **Pros**: Aucun coût, aucune dépendance.
- **Cons**: Beaucoup de joueurs ne peuvent pas héberger (NAT, CGNAT) ; pas d'invitations d'amis ; mauvaise expérience pour un jeu vendu sur Steam.
- **Estimated Effort**: Faible.
- **Rejection Reason**: Acceptable pour une alpha entre amis, pas pour une sortie.

### Alternative 3: Epic Online Services, WebRTC ou relais maison (noray)
- **Description**: Relais/NAT gratuits (EOS) ou auto-hébergés.
- **Pros**: Indépendant de Steam ; EOS gratuit avec anti-triche.
- **Cons**: Plugin Godot tiers dont la compatibilité 4.7 n'est pas vérifiée (EOS) ; extension `webrtc-native` + serveur de signalisation (WebRTC) ; serveur à héberger (noray).
- **Estimated Effort**: Élevé.
- **Rejection Reason**: Pas de gain pour un jeu PC sur Steam ; noray reste un plan B si trop de testeurs échouent en ENet direct.

### Alternative 4: netfox (rollback communautaire)
- **Description**: Adopter le cadre de rollback de netfox.
- **Pros**: Prédiction et synchronisation du temps toutes faites.
- **Cons**: Modèle concurrent de `MatchServer` et d'ADR-0015 §6 (prédiction du seul héros local) ; retour en arrière de 60 ennemis avec Jolt coûteux.
- **Estimated Effort**: Moyen, avec une réécriture de l'architecture existante.
- **Rejection Reason**: Doublon d'architecture.

### Alternative 5: Identifiant persistant gardé dans le profil du client
- **Description**: Le client présente un identifiant stocké dans son profil pour se reconnecter (première version de cet ADR).
- **Pros**: Survit à un redémarrage du jeu chez le client.
- **Cons**: Valeur déclarée par le client : qui la connaît peut prendre l'emplacement d'un autre.
- **Rejection Reason**: Usurpation possible ; le secret tiré par l'hôte couvre le besoin (même partie, 60 s).

## Consequences

### Positive
- Le prototype et l'alpha se testent seul, gratuitement, sur un PC (deux instances, clumsy).
- Passer à Steam = ajouter trois implémentations, sans toucher au gameplay ni à `MatchServer`.
- L'hôte ne traite aucun message d'une machine non authentifiée ; la reconnexion ne peut pas être usurpée.
- `SlotRegistry` et `FakeTransport` rendent connexion, refus et reconnexion testables sans réseau.
- Un seul budget réseau, fondé sur la mesure, qui inclut le montant de l'hôte.

### Negative
- Plus de code avant la première partie à deux (authentification, registre d'emplacements).
- Deux transports à tester à partir de l'étape Steam.
- Alpha entre amis : certains testeurs devront installer Tailscale/ZeroTier ou ouvrir un port.
- Un hôte en ADSL ne garantit pas une partie à 4.

### Neutral
- Le choix du modèle économique et la date d'achat de l'App ID restent séparés de cet ADR.
- Le serveur dédié (PVP classé) reste possible avec `EnetTransport` et un export sans écran.

## Risks
- **GodotSteam en retard sur une version de Godot** → rester sur 4.7.x tant que l'étape Steam n'est pas finie ; vérifier la page de l'Asset Store avant toute mise à jour du moteur.
- **`SteamMultiplayerPeer` absent de la GDExtension après la fusion du code** (non dit par les pages lues) → test avec l'App ID 480 avant de payer ; repli : l'extension `godotsteam/MultiplayerPeer` de même version. **Ne pas** basculer sur l'éditeur pré-compilé (module) dans un projet qui a la GDExtension (mélange interdit) ; un passage au module serait un changement complet, par un nouvel ADR.
- **`auth_callback` / `complete_auth` différents en 4.7** → vérifier dans le prototype avant d'écrire `NetSession`.
- **Enveloppe `MultiplayerPeerExtension` trop lente ou incorrecte** → clumsy reste l'outil de référence.
- **UPnP refusé, double NAT ou CGNAT chez l'hôte** → réseau privé en secours, puis relais Steam.
- **Montant de l'hôte saturé** → repli à 15 /s, puis delta et pertinence (ADR-0015 §8).

## GDD Requirements Addressed

| GDD System | Requirement | How This ADR Addresses It |
|------------|-------------|--------------------------|
| gestion-de-partie.md | CA-15 (R11) : emplacement retrouvé à la reconnexion, `data_version` différente refusée | Points 3 à 6 (authentification versionnée, secret, `slot_snapshot`, délai de grâce) |
| monnaies-et-materiaux.md | Coop : portefeuille gardé 60 s | Même délai de grâce, valeur unique dans `net.json`, portefeuille dans `slot_snapshot` (points 5 et 6) |
| game-concept.md | PC Windows, Steam visé ; coop 2-4 puis PVP | Trajectoire ENet → Steam (points 7 et 8) |
| controleur-du-heros.md | R8 entrées horodatées, serveur autoritaire | `submit_input(slot, frame)` ; transport sans effet sur le chemin `InputFrame` → `MatchServer` |
| donnees-equilibrage.md | CA-06 refus d'un client de version différente | Version du protocole en premier champ du « bonjour », refus avant tout RPC (point 3) |

## Performance Implications
- **CPU** : authentification et registre : négligeables ; simulateur (debug) < 0,1 ms par tick à mesurer ; transport négligeable devant la simulation (ADR-0012).
- **Memory** : files d'attente du simulateur et enregistrement des entrées (≈ 3 Mo pour 20 minutes à 4 joueurs).
- **Load Time** : initialisation de Steam seulement quand le transport Steam est actif (à mesurer).
- **Network** : point 11 ; aucun surcoût du relais Steam pour l'hôte (le relais est chez Valve).

## Migration Plan
1. ~~Prototype jetable~~ : fait (`prototypes/reseau-2-instances/RAPPORT.md`).
2. Créer `assets/data/net.json` (port, `auth_timeout_s`, `reconnect_grace_s`, `timeout_min_ms`, `timeout_max_ms`, fréquence et repli d'instantanés, `host_upload_share`, `jitter_buffer_ticks`, `interp_delay_ms`, `time_dilation_max`, `rewind_max_ms`, `sim`).
3. `MatchServer.submit_input(slot, frame)` ; le solo passe par ce chemin (aucun changement visible ; tests verts).
4. `NetSession` + `OfflineTransport` + `FakeTransport` + `SlotRegistry` (tests unitaires sans réseau).
5. `EnetTransport` + `DirectLobby` : connexion par IP, deux instances dans l'éditeur.
6. Authentification et règles de sécurité (point 3).
7. Instantanés + interpolation + horloge (ADR-0015, Précisions), puis prédiction du héros local.
8. Reconnexion : secret, `slot_snapshot`, image complète des entités.
9. UPnP (point 7), puis simulateur intégré (point 10).
10. Après la coop validée : essai GodotSteam GDExtension avec l'App ID 480 ; après l'achat de l'App ID : `SteamTransport`, `SteamLobby`, `SteamIdentity`.
11. **Fait le 2026-11-21** (Juan David a validé l'architecture et le budget) : ADR-0006, `control-manifest.md` et
    `architecture.md` mis à jour ; `tr-registry.yaml` à compléter quand les stories réseau seront créées. Texte d'origine :
    **Documents à mettre à jour seulement après décision de Juan David** (décision 5 de `design/multijoueur/technique.md`) :
    `docs/architecture/adr-0006-autorite-serveur-tick-fixe.md` (Accepted) > Performance Implications « < 64 kbit/s par
    client » → renvoi au budget d'ADR-0015/0016 ; `docs/architecture/control-manifest.md` l. 63 (même chiffre) ;
    puis `architecture.md`, `tr-registry.yaml` à l'acceptation des ADR 0015 et 0016. Non modifiés par cet ADR.

**Rollback plan** : le solo reste sur `OfflineTransport` ; supprimer `SteamTransport` ramène à ENet sans autre changement.

## Validation Criteria
- Le solo démarre sans réseau ni Steam, et la suite GdUnit4 reste verte après l'étape 3.
- Tests unitaires avec `FakeTransport` et `SlotRegistry` : un client accepté reçoit un emplacement ; un RPC d'un expéditeur sans emplacement est ignoré ; une reconnexion avec le bon secret dans le délai reprend l'emplacement, une avec un mauvais secret est refusée ; après le délai, le joueur est considéré parti ; un instantané de tick ancien est jeté.
- Intégration ENet : un client de version différente est refusé avec motif **avant** tout RPC ; un RPC envoyé avant `complete_auth` n'est pas exécuté.
- `git grep` : aucune référence à `ENetMultiplayerPeer` ou à GodotSteam hors des implémentations de transport/salon/identité.
- Deux instances sous clumsy à 100 ms / 2 % : une tranche coop jouée sans désynchronisation visible (critère d'ADR-0015).
- Mesure : descendant < 40 ko/s par invité ; montant de l'hôte sous `host_upload_share` × débit mesuré, repli à 15 /s observé quand on le bride.

## Précisions d'implémentation (2026-11-22, relecture sécurité d'E10-E11)

> Notes de mise en œuvre dans les limites de la décision ci-dessus (aucune décision nouvelle) ; code : `src/net/`.

- **Connexions ENet de réserve** (écart au point 3 « `create_server(port, 3)` ») : le serveur ENet accepte
  `max_players − 1 + spare_connections` connexions (`net.json`, 4 de réserve). Sans réserve, 3 pairs muets en cours
  d'authentification occupaient toutes les places ENet et bloquaient le salon pendant `auth_timeout_s`. Le nombre de
  JOUEURS reste borné par `SlotRegistry` (`max_players`, refus « full »).
- **Décodage avant vérification** : pour un pair authentifié, SceneMultiplayer décode le paquet (cache de chemins,
  arguments du RPC par `decode_variant` SANS objets) AVANT que le gestionnaire vérifie l'expéditeur
  (`slot_for_sender`) et l'état de la session. Le coût reste borné par la taille d'un paquet ENet et la limite de débit ;
  tout paquet d'un pair NON authentifié est jeté par SceneMultiplayer sans être exécuté (vérifié en 4.7.2).
- **Poignée inachevée** : en Godot 4.7.2, un pair en attente d'authentification qui échoue (délai, coupure, pair qui
  n'appelle jamais `complete_auth`) ne déclenche QUE `peer_authentication_failed`, jamais `peer_disconnected` (vérifié) :
  l'hôte y libère la place d'un pair accepté qui n'est pas entré au salon.
- **Bonjours** : au plus `auth_messages_max` messages d'authentification par pair non authentifié (au-delà : coupé
  tout de suite) ; un pair refusé est ignoré jusqu'à sa coupure ; les versions de référence de l'hôte sont calculées une
  fois à l'ouverture du salon.
- **Démarrage** : délai de coupure ENet élargi pendant le chargement (`loading_timeout_ms`), signes de vie de l'invité
  pendant le chargement en arrière-plan, `ready_timeout_s` = 45 s (un PC lent se fige longtemps à sa première image) et
  plafond absolu de 2 × ce délai ; les RPC des invités ne sont acceptés que dans l'état de session où ils servent
  (entrées en partie seulement).

## Related
- design/multijoueur/technique.md
- prototypes/reseau-2-instances/RAPPORT.md
- docs/architecture/adr-0006-autorite-serveur-tick-fixe.md
- docs/architecture/adr-0015-reseau-detaille.md
- design/gdd/gestion-de-partie.md
- design/gdd/monnaies-et-materiaux.md
- design/gdd/combat-et-degats.md (F10, compensation de latence)
