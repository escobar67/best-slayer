# Multijoueur : choix techniques (serveur, Steam, NAT, bande passante, tests)

> **Statut** : étude de conception et de recherche, rédigée le 2026-11-21 par Claude (rôle directeur technique).
> **Aucune ligne de réseau n'est codée.** Rien ici n'est une décision validée par Juan David : chaque partie se
> termine par une *recommandation*, et la partie 6 liste les décisions à prendre.
> Documents liés : `docs/architecture/adr-0006-autorite-serveur-tick-fixe.md` (Accepted),
> `docs/architecture/adr-0015-reseau-detaille.md` (Proposed), `docs/architecture/adr-0016-transport-reseau-et-plateforme.md`
> (Proposed, écrit avec ce document), `design/multijoueur/etat-des-lieux.md` (autre agent).
> **Révision du 2026-11-21 (soir)** : corrigé après la relecture croisée d'un `network-programmer` (sécurité de l'hôte,
> reconnexion, horloge, compensation, UPnP, chiffres remplacés par les mesures du prototype).

## À retenir

1. **Hôte-joueur** : le PC d'un joueur fait serveur ; l'architecture actuelle (`MatchServer` autoritaire en solo) y est prête.
2. **ENet d'abord** (gratuit, intégré à Godot), **Steam ensuite** (salons, invitations, relais gratuit), derrière une interface (ADR-0016).
3. Steam Direct : **100 $ non remboursables, récupérés après 1 000 $ de revenus** ; Steam Playtest exige ce même App ID payé (L).
4. GodotSteam : **GDExtension v4.24** (10/11/2026, MIT) ; code module et GDExtension fusionnés, ne jamais mélanger les deux (L).
5. Le prototype jetable est **fait** : un instantané compact à 20/s mesure **22,95 ko/s** (57 % du budget de 40 ko/s).
6. Avec en-têtes UDP/IP et événements : **≈ 25 ko/s par invité, ≈ 75 ko/s envoyés par l'hôte à 4 joueurs** ; ADSL à 4 : non garanti.
7. **Sécurité** : aucun RPC tant que la poignée de main n'est pas acceptée (`auth_callback`) ; reconnexion par un secret de 128 bits.
8. **Horloge** : le client vise « tick serveur + avance » et s'ajuste doucement ; la compensation de latence suit la même formule.
9. Pas de migration d'hôte ; si l'hôte part, fin propre, et les gains de méta sont sauvegardés à chaque fin de vague.
10. Ordre de travail : `submit_input(slot)` → ENet + IP → authentification → instantanés + interpolation → prédiction → reconnexion → UPnP → simulateur (clumsy en attendant).

## Comment lire ce document

- **Trois états à ne pas confondre** : *comportement actuel* (ce que le jeu fait aujourd'hui), *décision validée*
  (ADR `Accepted` ou parole de Juan David), *idée à explorer* (tout le reste, dont les recommandations ci-dessous).
- **Fiabilité des chiffres** (voir partie 7) : la recherche web de cette session renvoyait les **titres et adresses**
  des pages, mais l'ouverture des pages elles-mêmes était bloquée par le proxy de la VM. Chaque information externe
  porte donc une marque :
  - **(T)** confirmé par le titre d'une page officielle trouvée le 2026-11-21 ;
  - **(L)** page officielle **lue** le 2026-11-21 (vérification complémentaire, voir fin de la partie 7) ;
  - **(C)** connaissance antérieure, cohérente avec les résultats trouvés, mais page non relue : **à relire** ;
  - **non vérifié** : rien trouvé, ou contradiction possible.
- Les montants en dollars ne sont pas convertis au centime : le taux euro/dollar n'a pas été vérifié.

### Petit lexique (une phrase par mot)

| Mot | Explication simple |
|---|---|
| **Tick** | Un « pas » de simulation : le jeu calcule le monde 60 fois par seconde, chaque calcul est un tick. |
| **Serveur autoritaire** | Une seule machine décide de ce qui est vrai (dégâts, morts, butin) ; les autres ne font qu'envoyer leurs touches et afficher. |
| **Hôte-joueur (listen server)** | Le serveur tourne sur le PC d'un des joueurs, qui joue en même temps. |
| **Serveur dédié** | Un ordinateur loué (sans écran, sans joueur) qui ne fait que faire tourner la partie. |
| **Client** | Le jeu d'un joueur qui se connecte à un serveur. |
| **Pair-à-pair (P2P)** | Les PC se parlent directement entre eux, sans serveur central. |
| **Lockstep** | Variante du pair-à-pair : chaque PC simule tout, et on n'échange que les touches ; il faut que tous les PC calculent exactement la même chose au bit près. |
| **Paquet** | Un petit message envoyé sur Internet (environ 1 200 octets au maximum pour passer partout). |
| **UDP** | La façon d'envoyer des paquets la plus rapide : un paquet peut se perdre, c'est au jeu de s'en accommoder. |
| **ENet** | Bibliothèque réseau intégrée à Godot, sur UDP, qui ajoute des envois « fiables » (renvoyés jusqu'à réception) quand on le demande. |
| **RPC** | « Appel de fonction à distance » : une machine demande à une autre d'exécuter une fonction (ex. `request_offer_choice`). |
| **Instantané (snapshot)** | Photo de l'état des entités (positions, PV…) que le serveur envoie plusieurs fois par seconde. |
| **Interpolation** | Le client affiche les autres entités *un peu dans le passé* en glissant doucement entre deux instantanés, pour que ce soit fluide. |
| **Prédiction** | Le client fait bouger *son* héros tout de suite, sans attendre la réponse du serveur, pour que les commandes restent réactives. |
| **Réconciliation** | Quand l'instantané du serveur arrive, le client corrige son héros s'il s'était trompé. |
| **Compensation de latence** | Le serveur « rembobine » un court instant les cibles pour juger un coup comme le joueur l'a vu sur son écran. |
| **Latence / RTT / ping** | Temps d'aller-retour d'un paquet (en millisecondes, ms). 30 ms : excellent ; 100 ms : jouable ; 200 ms : pénible. |
| **Perte (packet loss)** | Pourcentage de paquets qui n'arrivent jamais. |
| **Bande passante** | Quantité de données envoyées par seconde. Ici en **ko/s** (kilo-octets par seconde) ; 1 ko/s = 8 kbit/s. |
| **Montant / descendant** | Montant : du joueur vers Internet (*upload*) ; descendant : d'Internet vers le joueur (*download*). |
| **NAT** | La box partage une seule adresse Internet entre tous les appareils de la maison ; elle bloque par défaut les paquets qui arrivent sans avoir été demandés. |
| **Redirection de port** | Réglage de la box qui dit « les paquets qui arrivent sur le port 24 600 vont au PC de Juan David ». |
| **UPnP** | Protocole qui permet au jeu de demander lui-même cette redirection à la box (quand la box l'accepte). |
| **CGNAT** | Le fournisseur d'accès partage aussi l'adresse entre plusieurs clients : aucune redirection de port n'est alors possible. |
| **Perçage de NAT (hole punching)** | Les deux PC s'envoient des paquets au même moment, avec l'aide d'un serveur de rendez-vous, pour que chaque box croie que c'est une réponse attendue. |
| **Relais** | Un serveur intermédiaire qui recopie les paquets d'un joueur à l'autre ; marche toujours, mais ajoute un peu de latence et coûte de la bande passante à celui qui l'héberge. |
| **Salon (lobby)** | Salle d'attente en ligne où les joueurs se retrouvent avant la partie. |
| **Matchmaking** | Mise en relation automatique de joueurs qui ne se connaissent pas. |
| **Quantification** | Stocker un nombre avec moins de précision pour qu'il prenne moins de place (ex. une position sur 2 octets au lieu de 4). |
| **Delta** | N'envoyer que ce qui a changé depuis le dernier instantané reçu. |
| **Pertinence (relevance)** | Ne pas envoyer à un joueur ce qui est trop loin pour le concerner. |
| **Migration d'hôte** | Quand l'hôte quitte, un autre joueur devient serveur sans arrêter la partie. |

---

## 1. Faut-il un serveur ?

### Ce que l'architecture actuelle permet déjà (comportement actuel)

- **`MatchServer`** (`src/gameplay/match/match_server.gd`) est déjà l'unique propriétaire de l'état de partie :
  horloge en ticks à 60 Hz, phases, vies, réapparitions, portefeuilles par emplacement (`wallet(slot)`,
  `request_spend(slot, …)`), offres validées (`request_offer_choice(slot, offer_id, index)`), rerolls.
- **`Rng.is_authority()`** (`src/core/rng.gd`) répond déjà « suis-je le serveur ? » via `multiplayer.is_server()` ;
  en solo, la réponse est « oui » parce que le jeu est son propre serveur (ADR-0006, Accepted).
- **`LocalInput` / `InputFrame`** (`src/gameplay/player/local_input.gd`, `input_frame.gd`) : le contrôleur du héros
  ne lit plus le clavier directement, il reçoit un paquet d'entrées par tick (ADR-0010, Accepted). C'est exactement
  ce qu'un client enverra sur le réseau.
- Plusieurs systèmes savent déjà se **sérialiser** (`snapshot()` dans `rng.gd`, `wallet.gd`, `event_director.gd`,
  `rift_director.gd`, `reroll_state.gd`) : c'est une base pour la resynchronisation après reconnexion. **Mais**
  `MatchServer.snapshot()` (`match_server.gd`, l. 647) ne contient que tick, kills, réapparitions, rerolls, forge,
  statistiques et mutateurs : ni portefeuilles, ni héros, ni objets, ni offres en attente, ni entités. Il faudra un
  `slot_snapshot(slot)` et une image complète des entités (voir 3.2).
- **Écart à signaler** : `MatchServer` n'a pas encore de `submit_input(slot, frame)` (prévu par ADR-0006/0015) ;
  aujourd'hui l'`InputFrame` va directement au héros local. C'est la première pièce à poser côté réseau.

**Pourquoi l'hôte-joueur est naturel** : en solo, le jeu est *déjà* un serveur autoritaire qui a un seul client, lui-même.
Passer à l'hôte-joueur, c'est garder exactement ce processus et accepter 1 à 3 clients de plus dont les `InputFrame`
arrivent par le réseau au lieu du clavier. Le code de gameplay ne change pas de mode de pensée : il demande déjà la
permission au serveur.

### Comparaison

| Option | Coût (€) | Difficulté débutant | Fiabilité | Triche | Latence |
|---|---|---|---|---|---|
| **Hôte-joueur (listen server)** | 0 € | Moyenne (c'est le modèle déjà préparé) | Bonne tant que l'hôte reste ; si l'hôte part, la partie s'arrête | L'hôte peut tricher ; les clients ne peuvent que mentir sur leurs touches (validées) | Hôte : 0 ms ; clients : leur ping vers l'hôte |
| **Serveur dédié loué** | Petit serveur virtuel 2 cœurs en Europe : de l'ordre de **5 à 15 €/mois** (Hetzner a relevé ses tarifs en avril puis juin 2026 (T), montants exacts **non vérifiés**) ; il faut aussi un service de salons/matchmaking | Élevée : export serveur, déploiement Linux, mises à jour, surveillance, salons | Très bonne, indépendante des joueurs | Bonne (personne n'a la main sur le serveur) | Ping de chacun vers le centre de données (≈ 20-40 ms en France vers l'Allemagne, ordre de grandeur) |
| **Serveur relais** (Steam, Epic, ou relais maison) | Steam/Epic : 0 € (T/C) ; relais maison : un petit serveur à ≈ 5-10 €/mois | Faible avec Steam/Epic, moyenne en maison | Très bonne pour la connexion (traverse tous les NAT) | Identique à l'hôte-joueur (le relais ne fait que transmettre) | +0 à +20 ms selon le chemin |
| **Pair-à-pair lockstep** | 0 € | Très élevée (tout doit être identique au bit près, y compris la physique Jolt) | Fragile : une seule différence de calcul et les parties divergent | Facile (chaque PC simule tout) | Tout le monde attend le plus lent |
| **Pair-à-pair autoritaire sans serveur unique** (chacun décide pour ses entités) | 0 € | Élevée (qui décide d'un coup entre deux joueurs ?) | Moyenne : conflits à arbitrer | Facile (chacun fait autorité sur lui-même) | Bonne |

Capacité d'un serveur dédié, estimée à partir d'ADR-0012 : simulation 3 ms + physique 3 ms par tick ≈ 6 ms sur 16,6 ms,
soit environ un tiers d'un cœur par partie de 60 ennemis. Un serveur à 2 cœurs partagés tiendrait 2 à 4 parties
simultanées (à mesurer : un serveur sans écran ne paie ni rendu ni audio, mais un cœur loué partagé est plus lent que
celui d'un PC de jeu).

**Recommandation (partie 1)** : **hôte-joueur** pour toute la coop PVE et pour le PVP entre amis, comme le prévoient
ADR-0006 et ADR-0015. Pas de serveur dédié avant un éventuel PVP **classé** (avec classement public), qui est la seule
situation où la triche de l'hôte devient inacceptable. Le code reste compatible : un serveur dédié est le même
programme lancé sans écran, avec zéro héros local. Pair-à-pair et lockstep : écartés (déjà rejetés par ADR-0006/0015).

---

## 2. Faut-il passer par Steam ?

### Ce que Steam apporte (Steamworks)

- **Salons (lobbies)** : salle d'attente hébergée par Valve, avec données attachées (version du jeu, mode, nombre de
  places) et liste publique ou entre amis (C).
- **Invitations entre amis** : « Rejoindre la partie » depuis la liste d'amis Steam, sans taper d'adresse IP (C).
- **Steam Networking Sockets + Steam Datagram Relay (SDR)** : les paquets passent par le réseau de relais de Valve ;
  cela **traverse tous les NAT**, cache l'adresse IP des joueurs (protection contre les attaques par saturation), et
  c'est **gratuit** pour les jeux publiés sur Steam (T : pages Steamworks « Steam Datagram Relay » et « Networking »
  trouvées ; gratuité (C), à relire).
- **Matchmaking** : recherche de salons publics par filtres (C). Utile pour un PVP public, pas indispensable en coop entre amis.
- **Identité** : chaque joueur a un SteamID stable, idéal pour retrouver son emplacement après une déconnexion.

### GodotSteam (l'extension qui relie Godot à Steamworks)

| Élément | Information | Fiabilité |
|---|---|---|
| Dernière version repérée | **GodotSteam GDExtension v4.24**, mise à jour le 10/11/2026, Godot 4.4.1 minimum, licence MIT (page de l'Asset Store **lue** le 2026-11-21) ; versions GitHub précédentes : 4.23.2 (« Steamworks 1.65 ») | (L) |
| Compatibilité Godot 4.7.2 | Le sélecteur de l'Asset Store liste Godot 4.7.2 pour la v4.24 (L). Billets : 22/08/2026 « Godot 4.7.2 and GodotSteam 4.22 / 4.11 » (L), 24/06/2026 « New Godot, New GodotSteam, and More », 05/10/2026 « Updates Everywhere » (T) | (L) pour la v4.24 ; ce que désigne « 4.11 » **non vérifié** |
| Formes disponibles | **Module** (éditeur Godot recompilé, fourni pré-compilé par GodotSteam) ou **GDExtension** (dossier `addons/` déposé dans le projet, éditeur officiel conservé). Depuis le billet du 22/08/2026, **le code des deux est fusionné en un seul** ; la page de l'Asset Store demande de **ne pas mélanger** une GDExtension et un module dans un même projet (L) | (L) |
| `SteamMultiplayerPeer` | Fournit un `MultiplayerPeer` qui passe par Steam : RPC et `multiplayer.is_server()` fonctionnent dessus comme avec ENet. Dépôt dédié `godotsteam/MultiplayerPeer` (Codeberg) et alternative communautaire `expressobits/steam-multiplayer-peer` (T). **Après la fusion du code, où se trouve `SteamMultiplayerPeer` (inclus ou extension à part) n'est pas dit par les pages lues : à vérifier en installant** | (T) / à vérifier |
| Hébergement du code | Le projet GodotSteam publie ses versions sur GitHub **et** sur Codeberg (pages de versions trouvées aux deux endroits) | (T) |

Pour un débutant : **la GDExtension v4.24 (ou suivante) de l'Asset Store**, pour garder l'éditeur officiel 4.7.2 déjà
installé et ne rien recompiler ; jamais de module en plus. Premier test, avec l'App ID 480 : vérifier que
`SteamMultiplayerPeer` est disponible avec cette seule GDExtension ; sinon, installer le `MultiplayerPeer` de même version.

### Coût et délais Steam

| Point | Information | Fiabilité |
|---|---|---|
| Frais Steam Direct | **100 $ par jeu**, **non remboursables**, mais récupérés (versés avec les revenus) une fois que le jeu a fait **1 000 $** de revenus bruts ajustés (ventes ou achats en jeu) ; payables seulement par un administrateur du compte partenaire, pas avec le porte-monnaie Steam | (L) page Steamworks « appfee » lue |
| Commission | 30 % des ventes (paliers plus bas au-delà de gros chiffres d'affaires) | (T) « 100 $ Fee & 30 % Cut » (page tierce) |
| App ID | Numéro du jeu chez Steam, obtenu en payant les frais ; il permet d'utiliser salons, SDR, branches bêta, clés | (C) |
| Délais | Après le premier paiement, **30 jours d'attente** avant de pouvoir sortir le jeu ; page « Prochainement » visible **au moins 2 semaines** avant la sortie ; vérification de la page et du build par Valve (quelques jours) | (C), pages Steamworks « Steam Direct », « Coming Soon », « Release dates » trouvées mais non relues |
| Identité légale | Formulaires fiscaux et bancaires à remplir avant de payer | (C) |

### App ID de test 480 (« Spacewar »)

L'App ID 480 est un jeu d'exemple de Valve que tous les développeurs peuvent utiliser pour tester Steamworks sans payer (C).

- Permet : salons, invitations, `SteamMultiplayerPeer` et SDR entre deux comptes Steam (C).
- Limites : salons **partagés avec tous les développeurs du monde** (la liste publique est pleine de salons d'autres
  jeux, il faut filtrer par une donnée de salon propre à Best Slayer — plusieurs sujets de forum Godot/Unreal le
  confirment (T)) ; les amis voient « joue à Spacewar » ; pas de distribution du jeu par Steam, pas de branches bêta,
  pas de clés, pas de succès propres (C).
- Usage : **prototyper l'intégration Steam** avant de payer, jamais distribuer une alpha.

### Alternatives à Steam

| Option | Coût (€) | Difficulté débutant | Fiabilité (connexion) | Triche | Latence |
|---|---|---|---|---|---|
| **ENet direct + redirection de port / UPnP** (intégré à Godot) | 0 € | **Faible** : c'est l'exemple de base de la doc (`ENetMultiplayerPeer.create_server/create_client`) | Moyenne : échoue si la box refuse l'UPnP, si l'hôte est derrière un CGNAT ou un réseau d'entreprise/étudiant | Celle de l'hôte-joueur | La meilleure (direct) |
| **ENet + réseau privé virtuel type Hamachi** : Tailscale, ZeroTier | 0 € pour un petit groupe d'amis (offres gratuites revues en 2026 : nouvelle grille Tailscale du 08/04/2026 (T), passage de ZeroTier à une tarification à l'usage (T) ; plafonds exacts **non vérifiés**) | Faible pour le développeur, **moyenne pour chaque testeur** (installer un logiciel, rejoindre un réseau) | Bonne (ils percent les NAT ou relaient) | Idem | Direct si le perçage réussit ; sinon passage par leurs relais, plus lents |
| **Epic Online Services (EOS)** | 0 € (services gratuits pour tous les développeurs, y compris P2P avec relais et Easy Anti-Cheat) (T titres) | Élevée : compte développeur Epic, connexion des joueurs (compte Epic ou identifiant d'appareil), plugin tiers | Bonne (P2P + relais Epic) | Idem + Easy Anti-Cheat possible | Bonne |
| — plugins Godot EOS | **EOSG** (`3ddelano/epic-online-services-godot`, GDExtension, présent sur l'Asset Store (T)) ; **GD-EOS** (`Daylily-Zeleen`, (T)). Présence d'un `MultiplayerPeer` EOS dans EOSG (C) ; **compatibilité Godot 4.7 non vérifiée** | | | | |
| **Relais maison / noray** | Un petit serveur ≈ 5-10 €/mois (non vérifié) | Moyenne : héberger et maintenir un service | Bonne : perçage de NAT puis relais en secours | Idem | Direct, ou +quelques ms par le relais |
| — **noray** (outil de foxssake) | Serveur libre qui orchestre le perçage de NAT et le relais pour ENet ; addon Godot `netfox.noray` sur l'Asset Store (T) | | | | |
| — **netfox** (même auteur) | Addons « rollback » et synchronisation du temps (T). **Non recommandé ici** : il apporte son propre modèle de retour en arrière de tous les nœuds, qui doublonnerait `MatchServer`, la prédiction du seul héros local (ADR-0015 §6) et serait coûteux à 60 ennemis avec Jolt | | | | |
| **WebRTC** (Godot `WebRTCMultiplayerPeer`) | 0 € + un serveur de signalisation à héberger (+ un serveur TURN payant pour les NAT difficiles) | Élevée : sur PC, nécessite l'extension `webrtc-native` (C) ; signalisation à écrire | Bonne avec TURN | Idem | Bonne |
| **itch.io** | 0 € (part du site au choix du développeur) (C) | — | **Aucun service réseau** : itch distribue des fichiers, c'est tout | — | — |

### Trajectoire recommandée (partie 2)

| Étape | Quand | Transport | Retrouver ses amis | Distribution | Coût |
|---|---|---|---|---|---|
| **0. Prototype** | **Fait le 2026-11-21** (prototype jetable `prototypes/reseau-2-instances/`, voir « Mesures du prototype ») | ENet sur `127.0.0.1` | Deux instances sur la même machine | — | 0 € |
| **1. Alpha entre amis** | Quand la coop à 2 tient 20 minutes sans désynchronisation | ENet direct ; UPnP tenté automatiquement par l'hôte | Saisie d'une adresse IP ou nom Tailscale/ZeroTier en secours ; code de partie à copier-coller | Zip ou page itch.io à accès restreint | 0 € |
| **1 bis. Essai Steam** | En parallèle de l'étape 1, quand elle est stable | `SteamMultiplayerPeer` avec App ID 480 | Salons + invitations Steam | — (pas de distribution) | 0 € |
| **2. Alpha élargie / Early Access** | Quand le modèle économique est décidé et que la page Steam doit exister | Steam (SDR) par défaut ; ENet conservé pour le réseau local et le futur serveur dédié | Salons Steam, invitations d'amis | Steam Playtest ou branche bêta + clés | 100 $ non remboursables, récupérés après 1 000 $ de revenus (L) |
| **3. PVP classé** (si un jour) | Après validation du PVP entre amis | ENet ou Steam vers un serveur dédié | Matchmaking | Steam | ≈ 5-15 €/mois et plus, selon le nombre de parties |

Le point qui rend cette trajectoire peu risquée : **Godot sépare déjà le transport du reste** grâce à `MultiplayerPeer`.
ENet, Steam et EOS fournissent chacun un `MultiplayerPeer` ; les RPC, `multiplayer.is_server()` et donc `Rng.is_authority()`
fonctionnent de la même façon dessus. Ce qui *diffère* et doit être isolé : la façon de **trouver** une partie
(adresse IP contre salon Steam) et l'**identité** du joueur (secret tiré par l'hôte contre SteamID de la connexion). C'est l'objet d'ADR-0016.

**Recommandation (partie 2)** : **ENet d'abord, Steam ensuite**, derrière une interface de transport et une interface de
salon (ADR-0016). Steam est la meilleure plateforme cible pour ce jeu (PC Windows, « Steam visé » dans
`game-concept.md`, relais gratuit, invitations d'amis) mais il n'est **pas nécessaire** de payer les 100 $ avant d'avoir
une coop qui fonctionne. EOS et WebRTC : écartés pour l'instant (plus de travail pour le même résultat). noray : plan B
si trop de testeurs ne peuvent pas se connecter en direct avant le passage à Steam.

---

## 3. NAT, déconnexions, triche et migration d'hôte

### 3.1 Traverser les box (NAT)

En France, la plupart des box (Freebox, Livebox, Bbox, box SFR) acceptent l'UPnP ou une redirection manuelle, mais
certaines lignes (accès 4G/5G, certaines offres en adresse partagée, résidences étudiantes, réseaux d'entreprise) sont
derrière un **CGNAT** : là, seul un relais fonctionne (ordre de grandeur, non chiffré).

| Méthode | Coût | Difficulté | Taux de réussite | Latence |
|---|---|---|---|---|
| Redirection manuelle du port UDP sur la box de l'hôte | 0 € | Faible pour le dév, **pénible pour un testeur** | Échoue sous CGNAT | Directe |
| UPnP automatique (classe `UPNP` de Godot) | 0 € | Faible (quelques lignes) | Variable selon la box | Directe |
| Tailscale / ZeroTier | 0 € (petit groupe) | Faible à moyenne | Élevé (relais en secours) | Directe ou relayée |
| noray (perçage + relais) | ≈ 5-10 €/mois | Moyenne | Élevé | Directe ou relayée |
| Steam Datagram Relay | 0 € (avec App ID) | Faible avec GodotSteam | **Très élevé** | Relayée par le réseau de Valve, souvent proche du direct |

**Pièges de l'UPnP** (à respecter quand on le codera) :
- `UPNP.discover()` **bloque** le jeu pendant la recherche (≈ 2 s par défaut) : l'appeler dans un `Thread`, jamais
  sur le fil principal.
- Un `add_port_mapping` réussi ne prouve **pas** que l'hôte est joignable : en double NAT (box derrière une autre box) ou
  sous CGNAT, la box n'a elle-même qu'une adresse privée. Contrôle simple : si `query_external_address()` renvoie une
  adresse privée (10.x, 172.16-31.x, 192.168.x) ou de la plage CGNAT **100.64.0.0/10**, afficher « connexion directe
  impossible ».
- Donner une **durée finie** à la redirection et appeler `delete_port_mapping` en quittant (sinon elle traîne sur la box).
- Côté invité : délai de connexion limité (ex. 8 s) et message clair (« l'hôte n'est pas joignable : essayez Tailscale »),
  jamais une attente infinie.
- API `UPNP` en 4.7 : (C), à vérifier dans la doc.

**Tailscale / ZeroTier** : deux précautions.
- **Exposition** : rejoindre le réseau d'un ami rend *tous* ses appareils visibles par défaut. Règles d'accès (ACL)
  conseillées : un seul PC partagé par testeur, et seulement le port UDP du jeu.
- **Taille des paquets** : le tunnel de Tailscale (WireGuard) a une MTU de 1 280 octets, plus petite que la taille de
  paquet par défaut d'ENet (1 392 octets, relevée par le prototype). Garder chaque datagramme du jeu **sous 1 200 octets**
  (l'instantané compact mesuré fait 1 135 octets) et **mesurer** une partie sous Tailscale avant l'alpha.

Recommandation : à l'étape 1, l'hôte tente l'UPnP (dans un fil séparé) et affiche clairement « Connexion directe
possible / impossible » ; en cas d'échec, la notice des testeurs propose Tailscale avec les règles d'accès ci-dessus.
À l'étape 2, Steam règle la question. Dans l'ordre de travail, l'UPnP vient **après** la reconnexion : l'IP directe et
Tailscale suffisent pour commencer.

### 3.2 Déconnexion et reconnexion

Règles déjà écrites (décisions de design existantes) :
- `gestion-de-partie.md`, CA-15 (R11) : en solo, déconnexion = défaite ; en multijoueur, le joueur **retrouve son
  emplacement** à la reconnexion ; si **tous** sont absents, défaite après 60 s ; une `data_version` différente est refusée.
- `gestion-de-partie.md`, cas limites : un joueur déconnecté pendant sa mort n'est pas compté dans la défaite d'équipe.
- `monnaies-et-materiaux.md` : en coop, un joueur déconnecté **garde son portefeuille 60 s**.
- ADR-0015 §10 (Proposed) : pendant 60 s le héros reste en jeu, passif et invulnérable ; reconnexion avec la même
  identité, resynchronisation par instantané complet ; au-delà, le joueur est considéré parti.

Ce qu'il faut ajouter techniquement (proposé dans ADR-0016) :
1. **Identité qu'on ne peut pas usurper** : l'identifiant de pair de Godot change à chaque connexion, et un identifiant
   choisi par le client (ex. gardé dans son profil) peut être recopié par un autre. Donc :
   - en ENet, **l'hôte tire un secret de 128 bits par partie et par emplacement** avec `Crypto.generate_random_bytes(16)`
     (générateur cryptographique ; **jamais** `Rng`, dont les flux sont déterministes et réservés au gameplay,
     ADR-0007), et l'envoie **au seul client concerné** pendant l'authentification. Se reconnecter = présenter
     (emplacement, secret). Le secret meurt avec la partie ;
   - sous Steam, l'identité est le **SteamID de la connexion** fourni par Steam, jamais une valeur déclarée par le client.
2. **Détection** : `ENetPacketPeer.set_timeout(limite, min, max)` vaut par défaut 32 / 5 000 / 30 000 ms, soit jusqu'à
   30 s avant de constater une coupure. Proposé : `net.json` > `timeout_min_ms = 3000`, `timeout_max_ms = 8000`, appliqué
   des deux côtés à chaque connexion (valeurs par défaut (C), signature en 4.7 **à vérifier**).
3. **Resynchronisation** : `MatchServer.snapshot()` ne suffit pas (voir partie 1). Il faut :
   - `slot_snapshot(slot)` : héros (position, PV, objets, compétences et recharges), portefeuille, offres en attente ;
   - une **image complète des entités** (tous les ennemis, projectiles, gemmes) ;
   - les deux envoyés en **fiable sur le canal 0** ; le client reste **figé** (écran « Reconnexion… ») jusqu'à
     réception, puis reprend l'interpolation normale.
   Les flux de hasard ne sont **jamais** envoyés aux clients (ADR-0007).
4. **Une seule valeur de délai** : « portefeuille gardé 60 s » et « héros passif 60 s » utilisent le même délai ; il faut
   une seule donnée (`net.json` > `reconnect_grace_s = 60`), convertie en ticks par `MatchServer`.
5. **Hôte qui plante** : sans migration d'hôte (3.4), un plantage ferait perdre toute la partie aux invités. Proposé :
   à chaque **fin de vague**, l'hôte envoie en fiable les gains de méta acquis, et chaque joueur les écrit dans **son**
   profil (point de sauvegarde). La fin de partie n'écrit plus que le reste. À faire valider : ADR-0011 prévoit
   aujourd'hui une seule écriture du profil, à `match_ended`.

### 3.2 bis Sécurité de l'hôte (bloquant avant toute partie par Internet)

Problème : un RPC déclaré `@rpc("any_peer")` peut être appelé par **n'importe quelle machine connectée**, y compris
avant que la poignée de main d'ADR-0015 ait vérifié sa version. Godot fournit le mécanisme pour l'empêcher
(`SceneMultiplayer.auth_callback`, déjà cité dans `docs/engine-reference/godot/modules/networking.md`) :
- **Authentification avant tout** : `auth_callback` + `auth_timeout` (ex. 5 s). Le client envoie son « bonjour » par
  `send_auth`, avec la **version du protocole en premier champ** (pour pouvoir refuser proprement même si le reste
  du format a changé), puis `data_version`, `content_hash`, `gen_version`, `game_version`. L'hôte n'appelle
  `complete_auth` qu'après acceptation. **Aucun RPC n'est échangé avant.** Bonus : on évite ainsi les erreurs
  obscures de Godot quand deux versions du jeu n'ont pas les mêmes RPC (vérification de cohérence des RPC).
- **Chaque RPC côté serveur vérifie l'expéditeur** : `multiplayer.get_remote_sender_id()` doit correspondre à un
  emplacement accepté ; sinon, le message est ignoré et compté (limite de débit, ADR-0015 §11).
- `allow_object_decoding` reste à **false** (sinon un paquet peut faire créer des objets arbitraires).
- `create_server(port, 3)` : 3 invités au plus en coop à 4.
- **En partie**, `refuse_new_connections = true`, sauf quand un emplacement attend une reconnexion ; l'authentification
  n'accepte alors que le secret attendu.
API `SceneMultiplayer` : stable depuis Godot 4.0 (C) ; **à vérifier** en 4.7.2 dans le prototype.

### 3.2 ter Horloge et compensation de latence

Il manquait la **synchronisation d'horloge** : pour que l'hôte reçoive l'entrée du tick 1 000 *avant* de calculer le
tick 1 000, chaque client doit vivre un peu **en avance** sur l'hôte.
- Le client estime le décalage avec l'hôte par une **moyenne glissante** (à partir du tick inscrit dans chaque
  instantané et du RTT mesuré).
- **Avance** = `ceil((RTT/2 + gigue) / 16,7 ms) + 1` ticks (la *gigue* est la variation de la latence d'un paquet à l'autre).
- **Correction douce** : le client accélère ou ralentit son horloge de **5 % au plus**, sans saut (un saut seulement
  si l'écart est énorme, ex. après une coupure). Jamais par `Engine.time_scale` (écarté par ADR-0011, alternative 2).
- **Tampon de gigue de l'hôte** : les 2 ticks d'ADR-0015 §4 sont trop courts en Wi-Fi ; valeur par défaut 3, ajustable.
- **Instantanés hors d'ordre** : Steam ne garantit pas l'ordre des envois non fiables ; tout instantané dont le tick est
  ≤ au dernier appliqué est **jeté** (règle testable).
- Données dans `net.json` : `jitter_buffer_ticks`, `interp_delay_ms` (100), `time_dilation_max` (0,05).

**Compensation de latence** : trois valeurs se contredisent aujourd'hui.

| Source | Valeur |
|---|---|
| ADR-0015 §7 (Proposed) | rembobinage plafonné à **120 ms**, historique de **250 ms** |
| GDD `combat-et-degats.md` F10 (PVP au corps à corps) | `RTT/2 + délai d'interpolation`, **maximum 150 ms** (9 ticks), historique 16 ticks |
| Besoin réel | ce que le joueur voit a déjà `interp_delay_ms` (100 ms) + tampon (≈ 50 ms) + RTT/2 de retard : **120 ms est trop court pour tout le monde**, même à 0 ms de ping |

Proposé (ajouté à ADR-0015 en section « Précisions ») : rembobinage = `RTT/2 + interp_delay_ms + tampon`, plafonné par
`net.json` > `rewind_max_ms`, **250 ms en coop PVE** (la taille de l'historique). Pour le PVP, la valeur de design reste
celle du GDD (150 ms, « au-delà l'attaquant est désavantagé ») jusqu'à décision de Juan David, mais elle couvre à peine
un ping de 0 ms avec ce délai d'interpolation : écart signalé (décision 6, partie 6).

### 3.3 Triche

| Situation | Qui peut tricher | Ce qui suffit |
|---|---|---|
| **Coop entre amis** (hôte-joueur) | L'hôte (il est le serveur) ; un client modifié ne peut qu'envoyer des touches impossibles | La validation serveur déjà décidée (ADR-0015 §11 : vitesse maximale, fréquence des actions, cooldowns, achats). Rien de plus. |
| **Progression méta** (profil) | Tout le monde : le profil est un fichier local (`user://`, ADR-0009) | Rien à faire tant que le profil est local : protéger le réseau ne protège pas le fichier. Ne devient un sujet que si un jour il y a un classement ou un échange entre joueurs. |
| **PVP entre amis** | L'hôte | Acceptable si c'est annoncé (« partie personnalisée »). Le filtrage par pertinence évite d'envoyer les positions d'ennemis cachés (anti « voir à travers les murs »). |
| **PVP classé** | L'hôte, donc inacceptable | Serveur dédié obligatoire + profil côté serveur. Easy Anti-Cheat (gratuit via EOS) seulement si la triche par modification du client devient un vrai problème. |

### 3.4 Migration d'hôte

**Faisable en théorie, déconseillée pour l'alpha.** Ce qu'il faudrait : qu'un client de secours reçoive en permanence
**tout** l'état autoritaire (y compris l'état des flux de hasard, ce que l'ADR-0007 interdit aujourd'hui côté client),
puis que tous les clients se reconnectent à lui (simple dans un salon Steam, compliqué en IP directe), et qu'il reprenne
la partie au bon tick. C'est des semaines de travail et une source de bugs rares et graves.

Alternative raisonnable : **quand l'hôte quitte, la partie se termine proprement pour tous**, avec écran de fin et
gains de méta-progression enregistrés (pas de punition pour les invités). Si l'hôte **plante**, les invités gardent au
moins les gains sauvegardés à la dernière fin de vague (3.2, point 5). Plus tard, une « suspension coop » entre deux
vagues (sur le modèle de la suspension solo d'ADR-0011) peut permettre de reprendre la partie avec le même groupe.

**Recommandation (partie 3)** : authentification avant tout RPC (3.2 bis) et secret de reconnexion tiré par l'hôte dès
la première version ; synchronisation d'horloge avec la prédiction (3.2 ter) ; IP directe et Tailscale d'abord, UPnP
ensuite, relais Steam à l'étape 2 ; aucune protection anti-triche au-delà de la validation serveur pour la coop ; pas
de migration d'hôte, fin de partie propre et sauvegarde des gains à chaque fin de vague (décisions à faire valider, partie 6).

---

## 4. Bande passante

### Hypothèses de la scène la plus chargée (coop PVE)

4 héros, **60 ennemis** (plafond ADR-0012), **40 projectiles** en vol, **100 gemmes d'XP** au sol, 30 coups par seconde,
5 morts par seconde au pic. En-tête par paquet : ENet ≈ 12 octets (compté dans les mesures d'ENet) + IP/UDP 28 octets
(**non** compté par ENet) ; un datagramme ≤ 1 200 octets (marge pour Tailscale, 3.1).

> Le tableau ci-dessous est le **format d'étude** imaginé avant le prototype. Le prototype a mesuré un format voisin
> (12 octets par entité) ; **les chiffres de référence sont ceux du tableau « Bande passante de référence » plus bas**,
> qui remplace les estimations de la première version de ce document.

| Donnée | Version naïve (tout, chaque instantané, nombres pleins et encodage générique de Godot) | Version compacte |
|---|---|---|
| Ennemi | ≈ 60 o : position + vitesse en 3 × 4 o, rotation, PV, état, identifiant, plus l'en-tête de type de chaque valeur | **≈ 14 o** : identifiant 2 o, position 3 × 16 bits (6 o, précision ≈ 2 mm sur 128 m), cap 1 o, vitesse horizontale 2 o, PV 2 o, état/attaque 1 o, avancement de l'attaque 1 o |
| Héros | ≈ 100 o | **≈ 26 o** : + caméra, bouclier, jauge d'ultime, effets actifs (champ de bits), **dernier tick d'entrée traité** (nécessaire à la réconciliation) |
| Projectile | ≈ 30 o à chaque instantané | **0 o par instantané** : un événement « tir » (≈ 16 o : origine, direction, type, tick) puis « impact » ; le client calcule la trajectoire (droite ou courbe connue) |
| Gemme d'XP | ≈ 20 o à chaque instantané | **0 o par instantané** : événement « apparition » (≈ 10 o) puis « ramassée » (≈ 4 o) |
| Effets visuels | — | **0 o** : déduits des événements (voir plus bas) |

Événements fiables (coups, tirs, gemmes, apparitions, phases, offres) : **≈ 1 à 2 ko/s** au pic (estimation). Les
événements d'un même instantané sont **regroupés en un seul RPC fiable** (canal 0) plutôt qu'un RPC par coup.

### Bande passante de référence (mesures du prototype + compléments)

Chiffres par invité, en descendant, sauf mention contraire. **(M)** = mesuré par le prototype (octets comptés par ENet,
en-têtes IP/UDP exclus) ; **(E)** = estimation ajoutée par-dessus.

| Élément | 15 / s | 20 / s | 30 / s |
|---|---|---|---|
| Instantané naïf (`Dictionary` + `Vector3`, 11 280 o, ≈ 9 morceaux) | — | **229,9 ko/s** (M) | 344,8 ko/s (M) |
| Instantané compact (1 135 o, un seul paquet) | ≈ 17,2 ko/s (E, ×¾) | **22,95 ko/s** (M) | 34,5 ko/s (M) |
| + en-têtes IP/UDP (28 o × ≈ 25 paquets/s à 20 /s) | ≈ 0,6 | ≈ **0,7** (E) | ≈ 1,0 |
| + événements fiables | ≈ 1-2 | ≈ **1-2** (E) | ≈ 1-2 |
| **Total par invité** | **≈ 19 ko/s** | **≈ 25 ko/s** (≈ 62 % du budget de 40) | **≈ 37 ko/s** (≈ 92 %) |
| **Montant de l'hôte à 4 joueurs** (3 invités) | **≈ 57 ko/s** | **≈ 75 ko/s** (≈ 0,6 Mbit/s) | ≈ 111 ko/s |
| Delta mesuré (ennemis immobiles omis) | — | 9,6 à 22,9 ko/s selon la part d'ennemis immobiles (M) | — |
| Entrées d'un invité, en montant, à 60 paquets/s | 1,42 à 2,60 ko/s (M), soit **≈ 3,1 à 4,3 ko/s** avec IP/UDP (E) : dans le budget de 6 ko/s | | |

| Cible | Verdict |
|---|---|
| ADR-0015 : < 40 ko/s descendant par invité | Compact à 15 ou 20 /s : **tenu**. Compact à 30 /s : tenu de justesse. Naïf : **jamais** (5,7 à 8,6 fois le budget). |
| ADR-0015 : < 6 ko/s montant par invité | **Tenu**, même avec 3 trames répétées par paquet. |
| **Montant de l'hôte** (vrai goulot, non chiffré par ADR-0015) | Règle proposée : **≤ 60 % du débit montant mesuré chez l'hôte**. Une ADSL monte à ≈ 100-125 ko/s, soit un plafond de ≈ 60-75 ko/s : 20 /s à 4 joueurs (≈ 75 ko/s) est **à la limite**, d'où un **repli automatique à 15 /s** (≈ 57 ko/s). **ADSL à 4 joueurs : non garanti.** Fibre : aucun souci. |
| ADR-0006 (Accepted) : « < 64 kbit/s par client » (= 8 ko/s), repris dans `control-manifest.md` | **Incompatible avec la mesure** (25 ko/s). ADR-0016 inscrit sa mise à jour dans son plan de migration, à appliquer seulement après décision de Juan David (décision 5). |

Taille et pertes : l'instantané naïf est coupé en ≈ 9 morceaux (taille maximale d'un paquet ENet : 1 392 octets) ; il est
**perdu en entier** si un seul morceau se perd : avec 2 % de perte, 1 − 0,98⁹ ≈ **17 %** d'instantanés perdus. Le
compact tient en un paquet : 2 % seulement.

**Ce qui ne doit JAMAIS passer par le réseau** (ADR-0005 « feedback visuel local », ADR-0007) :
particules, traînées de lame et de dash, arcs de coup, flashs, tremblements de caméra, arrêt sur image (hit-stop),
animation des chiffres de dégâts (le chiffre lui-même vient de l'événement « coup »), sons, musique adaptative (déduite
de la phase), débris et cadavres cosmétiques, pas, animations d'interface, et les **flux de hasard cosmétiques** (ils
restent locaux) — et à l'inverse, aucun **flux de hasard de gameplay** n'est jamais tiré côté client. Les effets se
déclenchent localement à partir des événements déjà nécessaires (coup, mort, tir, phase) qui portent un tick.

**Recommandation (partie 4)** : garder **20 instantanés/s** (ADR-0015) en format binaire compact (mesuré : 57 % du
budget avant en-têtes et événements, ≈ 62 % après), projectiles et gemmes en événements, événements d'un instantané
groupés en un RPC fiable, et 100 ms d'interpolation (2 instantanés : on supporte la perte d'un instantané sans à-coup).
**Repli à 15 /s** quand le montant de l'hôte dépasse 60 % de son débit mesuré (l'interpolation passe alors à ≈ 133 ms,
toujours 2 instantanés). Le delta et la pertinence ne sont pas prioritaires (le delta ne gagne rien quand tous les
ennemis bougent, mesure du prototype) ; 30 /s à garder en réserve pour le PVP.
Jamais d'instantané à 60 /s. N'utiliser `MultiplayerSynchronizer` que pour des valeurs rares (inventaire, offres), pas
pour la boucle de mouvement (ADR-0015, alternative 3).

## Mesures du prototype

Mesures réelles du prototype jetable `prototypes/reseau-2-instances/` (détails : `RAPPORT.md` du même dossier), le
2026-11-21 : deux instances de Godot 4.7.2 Linux sans écran sur la même machine (127.0.0.1), ENet, 4 héros + 60 ennemis
+ 30 projectiles, 8 s par scénario, octets comptés par ENet lui-même (`ENetConnection.pop_statistic`) des deux côtés.

| Question | Résultat mesuré |
|---|---|
| Deux instances se connectent-elles ? | **Oui**, connexion immédiate en local. |
| La poignée de main d'ADR-0015 marche-t-elle ? | **Oui** : un client aux bonnes versions est accepté ; un client avec `gen_version` différent est refusé avec le motif `gen_version: client=2 serveur=1`, puis déconnecté. |
| Instantané « naïf » (listes de `Dictionary` avec des `Vector3`) | **229,9 ko/s** à 20 /s et **344,8 ko/s** à 30 /s : 5,7 à 8,6 fois le budget. 11 280 octets par instantané, au-dessus de la taille maximale d'un paquet (1 392 octets) : Godot l'avertit, le paquet est découpé et un seul morceau perdu fait perdre l'instantané. **À ne jamais faire.** |
| Instantané compacté (`PackedByteArray`, 12 octets par entité, positions sur 16 bits) | **22,95 ko/s** à 20 /s (57 % du budget) et **34,5 ko/s** à 30 /s (86 %). 1 135 octets : un seul paquet. Erreur de position mesurée : 1,7 mm au plus. |
| Compacté + « delta » (ennemis immobiles omis, image complète chaque seconde) | 100 % d'ennemis qui bougent : 22,9 ko/s (aucun gain) ; 50 % : 16,3 ; 33 % : 13,8 ; 0 % : 9,6 ko/s (à 20 /s). |
| Entrées du client à 60 /s | **1,42 ko/s** (1 trame par paquet) à **2,60 ko/s** (les 3 dernières trames répétées dans chaque paquet, contre les pertes) ; 0 trame manquante sur 359. Budget 6 ko/s tenu. |

Ce que ça confirme : 20 instantanés/s en format binaire compact suffisent et tiennent le budget d'ADR-0015 avec de la
marge ; le « delta » n'est utile que si beaucoup d'ennemis sont immobiles, donc il n'est pas prioritaire. Côté hôte, il
faut multiplier par le nombre de clients : 3 clients × 23 ko/s ≈ 69 ko/s envoyés par la box de l'hôte, ce qui passe sur
une fibre ou un bon ADSL mais pas sur une connexion mobile faible. Ajouter la vitesse de chaque entité ferait dépasser la
taille d'un paquet (1 510 octets) : il faudrait alors couper l'instantané en deux paquets (héros et projectiles / ennemis).

Ce qui n'est **pas** encore prouvé : le comportement avec 100 ms de latence et 2 % de pertes (l'outil `tc` manquait dans
la machine de test), et avec 3 clients réels en même temps. Piège noté : une méthode nommée `log` entre en conflit avec la
fonction `log()` de GDScript.

---

## 5. Comment faire tester une alpha multijoueur

### Outils de test, du plus simple au plus réaliste

| Outil | Coût | Difficulté | Ce qu'il permet de vérifier | Limites |
|---|---|---|---|---|
| **Plusieurs instances dans l'éditeur** : menu *Débogage* (Debug) > **« Customize Run Instances… »** (Personnaliser les instances lancées), case « Enable Multiple Instances », nombre d'instances, **arguments par instance** (ex. `--net=host` pour la 1re, `--net=join:127.0.0.1` pour la 2e). Avant Godot 4.3, c'était le sous-menu « Run Multiple Instances ». | 0 € | Très faible | Connexion, poignée de main, RPC, réplication | Latence nulle, aucune perte : cache tous les vrais problèmes. Nom exact du menu en 4.7 et libellé français : (C), page de doc 4.7 « Overview of debugging tools » trouvée (T) mais non relue |
| **clumsy** (Windows, libre, `jagt/clumsy`) — **à utiliser en premier** | 0 € | Faible | Latence, perte, désordre ; filtre possible sur le port UDP du jeu | Réglage manuel, pas reproductible au paquet près (T : dépôt trouvé) |
| **Simulateur intégré au jeu** (plus tard) : un `MultiplayerPeer` « enveloppe » (`MultiplayerPeerExtension`) qui retarde des paquets et en jette selon `net.json` (ex. 100 ms, 2 % de perte) | 0 € (à coder) | **Moyenne à élevée** | Conditions reproductibles, tests automatiques | Il doit **ne jeter que les envois non fiables** et **retarder les autres dans l'ordre** : jeter un paquet « fiable » au-dessus d'ENet le perd pour de bon (ENet croit l'avoir livré). L'enveloppe **masque** aussi l'accès aux statistiques d'ENet (`.host`) : les mesures doivent passer par `NetTransport.stats()`. Ne simule pas les vrais NAT. `MultiplayerPeerExtension` en 4.7 : **à vérifier** |
| **`tc netem`** (Linux) | 0 € | Moyenne | Idem, utile pour un serveur dédié de test | Ligne de commande (C) |
| **Deux PC en réseau local** | 0 € | Faible | Vraie pile réseau, deux cartes graphiques, performances de l'hôte | Pas de NAT |
| **Internet, IP directe ou Tailscale/ZeroTier** | 0 € | Faible à moyenne | Conditions réelles avec des amis | Dépend des box des testeurs |
| **Clients automatiques (bots)** : instances `--headless` qui rejouent un enregistrement d'`InputFrame` ou des entrées scriptées (déplacement en cercle, attaques, dash) | 0 € | Moyenne | Tenir 4 joueurs avec une seule personne ; tests de charge et de non-régression ; mesure de bande passante automatique | Ne joue pas comme un humain |

Le format `InputFrame` (ADR-0010) rend possible un outil très utile : **l'hôte enregistre la graine, les versions
(`version_id`, `data_version`, `content_hash`, `gen_version`) et, à chaque tick, l'`InputFrame` réellement appliquée
pour chaque emplacement** — c'est-à-dire après le tampon de gigue et la répétition de la dernière entrée en cas de perte,
pas ce que le client a envoyé (≈ 10 o × 60 × 4 ≈ 2,4 ko/s, soit ≈ 3 Mo pour 20 minutes). Comme même graine + mêmes
entrées ⇒ même simulation (ADR-0007), un bug signalé peut être **rejoué** chez le développeur. À vérifier : ce
déterminisme tient-il avec Jolt sur une même machine ? (Sur deux machines différentes, il ne faut pas y compter.)

### Distribuer l'alpha

| Moyen | Coût | Difficulté | Remarques |
|---|---|---|---|
| **Zip** partagé (Drive, Discord…) | 0 € | Très faible | Aucune mise à jour automatique ; chacun doit avoir la même version (la poignée de main refuse sinon) |
| **itch.io, page à accès restreint** (mot de passe ou clés de téléchargement) | 0 € | Faible | Page de contrôle d'accès documentée par itch (T) ; outil `butler` pour envoyer des mises à jour incrémentales (C) |
| **Steam Playtest** | 0 € en plus des 100 $ de l'App ID principal | Moyenne | Une application « enfant » rattachée au jeu principal : **il faut d'abord l'App ID payé** (L). Inscription par un bouton sur la page du jeu, qui n'a pas besoin d'être publique ; testeurs tirés au hasard parmi les demandes, accès limité par défaut ou ouvert (L, première moitié de la page ; le reste à relire) |
| **Clés Steam / branche bêta** | Inclus dans l'App ID | Moyenne | Pour un cercle fermé d'amis ; mises à jour automatiques par Steam (C) |

Prérequis commun : le préréglage d'export « Windows Desktop » existe (`export_presets.cfg`, utilisé par
`tools/release/build_alpha.sh` pour l'alpha du 2026-11-16) ; reste à renseigner `project.yaml` > `commands.build`, qui
vaut encore `[TO BE CONFIGURED]` (correction du 2026-11-21, relevée par le plan de réalisation).

### Recueillir les bugs

- **Déjà en place** : `assets/data/alpha.json` > `bug_report_url` (formulaire Google prérempli) ; le bouton « Signaler
  un bug » ajoute l'identifiant de version calculé par `src/core/build_info.gd` > `version_id`, au format
  `version-bBUILD-dDATA`. L'exemple `0.1.0-b1-d19` du commentaire est ancien : avec `alpha.json` (build 3) et
  `data_manifest.json` (`data_version` 21), le jeu produit aujourd'hui **`0.1.0-b3-d21`**.
- **À ajouter avec le réseau** :
  1. le formulaire demande « hôte ou invité ? », « combien de joueurs ? », « type de connexion (direct, Tailscale, Steam) » ;
  2. un **journal réseau** par partie dans `user://logs/` (latence, perte, taille des instantanés, corrections de
     prédiction, refus de poignée de main avec motif) — les mêmes compteurs que l'écran de debug `F3` d'ADR-0015 §13 ;
  3. un **code de partie** affiché à l'écran de fin (graine + version), à recopier dans le formulaire ;
  4. côté hôte, l'enregistrement des entrées (ci-dessus) pour rejouer un bug.

**Recommandation (partie 5)** : tester dans cet ordre — 2 instances dans l'éditeur ; même chose sous **clumsy** à
100 ms / 2 % (critère de validation d'ADR-0015 ; le prototype n'a pas pu le mesurer) ; 2 PC en local ; 1 ami par
Internet ; puis 3 amis + bots. Le simulateur intégré vient plus tard, quand des tests automatiques en ont besoin. Distribuer
par itch.io restreint jusqu'à l'App ID Steam, puis Steam Playtest.

---

## 6. Recommandation globale et décisions pour Juan David

### En une phrase

Garder l'**hôte-joueur** déjà préparé par l'architecture, coder d'abord le multijoueur avec **ENet** (gratuit, intégré,
testable seul sur un PC) derrière une interface de transport, viser des **instantanés compacts à 20 par seconde**
(mesuré : 22,95 ko/s, ≈ 25 ko/s avec en-têtes et événements, soit ≈ 62 % du budget de 40 ko/s ; repli à 15 /s pour un
hôte à faible débit montant), sécuriser l'hôte (authentification avant tout RPC) et **passer à Steam** (salons,
invitations, relais gratuit) au moment où le modèle économique et la page Steam sont décidés.

### Ordre de travail proposé (pour le `lead-programmer`, après validation)

0. ~~Prototype jetable~~ : **fait** (`prototypes/reseau-2-instances/RAPPORT.md`, voir « Mesures du prototype »).
1. `MatchServer.submit_input(slot, frame)` : le solo passe par ce chemin (aucun changement visible).
2. ENet + connexion par adresse IP (`EnetTransport`, `DirectLobby`), deux instances dans l'éditeur.
3. Authentification et sécurité de l'hôte (3.2 bis) : aucun RPC avant acceptation.
4. Instantanés compacts + interpolation + horloge (3.2 ter).
5. Prédiction et réconciliation du héros local.
6. Reconnexion (secret, `slot_snapshot`, image complète des entités, 3.2).
7. UPnP (dans un fil séparé, 3.1).
8. Simulateur de latence intégré (jusque-là : clumsy).
Ensuite : coop à 4 avec des bots, puis Steam. `LobbyService` et `PlayerIdentity` n'ont **qu'une seule implémentation**
(IP directe, secret de l'hôte) jusqu'à l'étape Steam.

### Décisions à prendre (1 à 5 : principales ; 6 et 7 : précisions techniques issues de la relecture)

| # | Question | Options | Recommandation |
|---|---|---|---|
| 1 | **Quand payer Steam Direct (100 $) ?** | a) Maintenant, pour ouvrir une page « Prochainement » et accumuler des listes de souhaits · b) Quand la coop marche entre amis · c) Seulement à l'Early Access | **b)** : on peut tout prototyper avec l'App ID 480 ; la page Steam se décide avec le modèle économique |
| 2 | **Que se passe-t-il quand l'hôte quitte ?** | a) Fin de partie propre pour tous, gains enregistrés · b) Suspension coop reprenable plus tard · c) Migration d'hôte | **a)** pour l'alpha, b) plus tard ; c) écartée (coût élevé, bugs rares et graves) |
| 3 | **Les testeurs de l'alpha entre amis acceptent-ils d'installer un outil ?** | a) Oui : Tailscale ou ZeroTier en secours · b) Non : héberger un relais noray (≈ 5-10 €/mois) · c) Attendre Steam pour jouer à distance | **a)** : gratuit et rapide ; b) si plusieurs testeurs échouent |
| 4 | **PVP : entre amis seulement, ou classé un jour ?** | a) Parties personnalisées entre amis (hôte-joueur) · b) Classé, donc serveurs dédiés payants et profil côté serveur | **a)** tant que la coop n'est pas sortie ; b) se décide plus tard, il ne bloque rien aujourd'hui |
| 5 | **Budget réseau de référence** | a) Celui d'ADR-0015 (40 ko/s descendant, 6 ko/s montant) + plafond de l'hôte à 60 % de son débit montant mesuré · b) Celui d'ADR-0006 (64 kbit/s = 8 ko/s) | **a)** : la mesure (≈ 25 ko/s) le tient ; b) est intenable à 60 ennemis. Si a) est choisi, ADR-0006 et `control-manifest.md` sont mis à jour (plan de migration d'ADR-0016) |
| 6 | **Plafond de compensation de latence en PVP** | a) 150 ms (GDD Combat F10) · b) même formule qu'en coop, plafond 250 ms · c) 150 ms avec un délai d'interpolation réduit en PVP (30 instantanés/s, ≈ 66 ms) | **c)** à tester : garde l'intention du GDD (l'attaquant à fort ping est désavantagé) sans pénaliser tout le monde. En coop : 250 ms (proposé) |
| 7 | **Sauvegarder les gains de méta à chaque fin de vague** (contre la perte totale si l'hôte plante) | a) Oui · b) Non, seulement à la fin de partie (ADR-0011 actuel) | **a)** ; demande une précision d'ADR-0009/0011 |

---

## 7. Sources

Consultées le **2026-11-21** par recherche web. **Limite importante** : la recherche ne renvoyait que les titres et
adresses ; l'ouverture des pages (godotsteam.com, partner.steamgames.com, docs.godotengine.org) a été **refusée par le
proxy** de la VM, et l'accès à l'API GitHub n'était pas autorisé dans cette session. D'où les marques (T)/(C) du
document : avant toute décision qui coûte de l'argent, relire les pages marquées.

Godot
- https://godotengine.org/releases/4.7/ — notes de version 4.7 (T)
- https://docs.godotengine.org/en/4.7/tutorials/migrating/upgrading_to_godot_4.7.html — guide de migration 4.6 → 4.7 ; le dépôt (`docs/engine-reference/godot/modules/networking.md`, vérifié le 2026-10-17) indique **aucun changement réseau** en 4.7
- https://godotengine.org/article/maintenance-release-godot-4-7-2/ — Godot 4.7.2 (T)
- https://docs.godotengine.org/en/4.7/tutorials/scripting/debug/overview_of_debugging_tools.html — outils de débogage, plusieurs instances (T, contenu non relu)
- https://docs.godotengine.org/it/4.x/classes/class_enetmultiplayerpeer.html — `ENetMultiplayerPeer` (T)
- https://forum.godotengine.org/t/can-the-editor-start-multiple-instances-of-the-game/103120 (T)

GodotSteam
- https://github.com/GodotSteam/GodotSteam/releases/tag/v4.23.2 — « Godot 4.x - Steamworks 1.65 - GodotSteam 4.23.2 » (T)
- https://github.com/GodotSteam/GodotSteam/releases/tag/v4.23 (T)
- https://godotsteam.com/blog/2026/08/22/godot-472-and-godotsteam-422--411/ — « Godot 4.7.2 and GodotSteam 4.22 / 4.11 » (T)
- https://godotsteam.com/blog/2026/06/24/new-godot-new-godotsteam-and-more/ (T)
- https://godotsteam.com/blog/2026/10/05/updates-everywhere/ (T)
- https://godotsteam.com/changelog/godot4/ (T)
- https://store.godotengine.org/asset/godotsteam/godotsteam-gdextension/ — GDExtension sur l'Asset Store (T)
- https://codeberg.org/godotsteam/GodotSteam/releases et https://codeberg.org/godotsteam/MultiplayerPeer/releases (T)
- https://github.com/expressobits/steam-multiplayer-peer — alternative communautaire (T)
- https://godotsteam.com/getting_started/what_are_you_making/ (T)

Steam
- https://partner.steamgames.com/steamdirect — Steam Direct (T)
- https://partner.steamgames.com/doc/gettingstarted/appfee — frais d'application (T)
- https://ziva.sh/blogs/publish-game-steam — « Steam Publishing Cost Calculator: $100 Fee & 30% Cut » (T, page tierce)
- https://partner.steamgames.com/doc/store/coming_soon et https://partner.steamgames.com/doc/store/release_dates (T)
- https://partner.steamgames.com/doc/features/playtest — Steam Playtest (T)
- https://partner.steamgames.com/doc/store/testing — tester son jeu sur Steam (T)
- https://www.gamedeveloper.com/game-platforms/steam-s-built-in-playtest-feature-is-now-live-for-all-devs (T)
- https://partner.steamgames.com/doc/features/multiplayer/steamdatagramrelay — Steam Datagram Relay (T)
- https://partner.steamgames.com/doc/features/multiplayer/networking — réseau Steamworks (T)
- https://partner.steamgames.com/doc/api/ISteamNetworkingSockets (T)
- https://forum.godotengine.org/t/if-i-want-to-test-the-online-multiplayer-functionality-using-steam-do-i-need-to-register-a-game-or-will-using-the-480-app-be-sufficient/131625 — App ID 480 (T)
- https://forum.godotengine.org/t/godotsteam-lobbies-not-visible/127733 — salons invisibles avec 480 (T)

Epic Online Services
- https://onlineservices.epicgames.com/licensing et https://onlineservices.epicgames.com/multiplayer (T)
- https://gamesbeat.com/epic-games-makes-epic-online-services-available-for-free-to-game-devs (T)
- https://github.com/3ddelano/epic-online-services-godot et https://store.godotengine.org/asset/delano-lourenco/epic-online-services-godot-eosg/ — EOSG (T ; compatibilité 4.7 non vérifiée)
- https://github.com/Daylily-Zeleen/GD-EOS — GD-EOS (T)

Outils communautaires et réseaux privés
- https://github.com/foxssake/netfox et https://foxssake.github.io/netfox — netfox (T)
- https://store.godotengine.org/asset/foxssake/netfox-noray/ — netfox.noray (T)
- https://tailscale.com/pricing/ et https://tailscale.com/blog/pricing-v4 — grille Tailscale du 08/04/2026 (T ; plafonds non vérifiés)
- https://www.zerotier.com/pricing et https://docs.zerotier.com/pricing (T ; plafonds non vérifiés)
- https://github.com/jagt/clumsy — clumsy (T)
- https://www.itch.io/docs/creators/access-control — contrôle d'accès itch.io (T)

Hébergement
- https://docs.hetzner.com/general/infrastructure-and-availability/price-adjustment/ — ajustements de prix 2026 (T)
- https://www.tomshardware.com/tech-industry/hetzner-to-raise-prices-by-up-to-37-percent-from-april-1 (T)
- https://wz-it.com/en/blog/hetzner-price-increase-june-2026-cpx-ccx-alternatives/ (T)

**Non vérifié** dans cette session (le seuil de récupération des 100 $ et le principe de Steam Playtest ont depuis été
lus, voir ci-dessous) : durée exacte d'attente Steam Direct, détail de Steam Playtest (clés, seconde moitié de la page), compatibilité EOSG avec Godot 4.7, plafonds
gratuits de Tailscale et ZeroTier en novembre 2026, prix mensuels exacts d'un petit serveur après les hausses de 2026,
nom exact et libellé français du menu « Customize Run Instances » en 4.7, `MultiplayerPeerExtension` et
`ENetPacketPeer.set_timeout` en 4.7.

### Vérification complémentaire du 2026-11-21 (pages réellement lues)

Une seconde passe a pu ouvrir trois pages ; elles corrigent ou confirment le document :
- https://store.godotengine.org/asset/godotsteam/godotsteam-gdextension/ — GodotSteam GDExtension **v4.24**, mise à jour
  le 10/11/2026, Godot 4.4.1 minimum (le sélecteur liste Godot 4.7.2), licence MIT ; « ne pas mélanger la version
  GDExtension avec une version module ». (L)
- https://godotsteam.com/blog/2026/08/22/godot-472-and-godotsteam-422--411/ — le billet annonce que le code « module » et
  le code « GDExtension » sont **fusionnés en un seul** (les branches GDExtension séparées disparaissent, la compilation
  change). Il ne précise ni la version du SDK Steamworks ni `SteamMultiplayerPeer` : **à vérifier en installant**. (L)
- https://partner.steamgames.com/doc/gettingstarted/appfee — 100 $ par nouvelle application, non remboursables, récupérés
  après 1 000 $ de revenus bruts ajustés. Les délais (30 jours, page « Prochainement » 2 semaines) **ne sont pas sur cette
  page** : ils restent (C). (L)
- https://partner.steamgames.com/doc/features/playtest — Steam Playtest est « gratuit » et utilise une **application
  « enfant »** rattachée au jeu principal : il faut donc d'abord avoir l'App ID du jeu (donc les 100 $). L'inscription se
  fait par un bouton sur la page du jeu, qui n'a pas besoin d'être publique ; les testeurs sont tirés au hasard parmi les
  demandes (accès limité par défaut, ouvert possible). (L pour la première moitié de la page ; le reste résumé, à relire)
- https://godotsteam.com/blog/archive/2026/ — **non lisible** (refus robots.txt).
