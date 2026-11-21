<!-- PROTOTYPE - NOT FOR PRODUCTION -->
<!-- Question: 2 instances ENet local, poignée de main RPC, coût des instantanés/entrées (ADR-0015) -->
<!-- Date: 2026-11-21 -->
# Rapport : prototype réseau 2 instances (ADR-0015)

Statut : conclu. Code jetable (`net.gd`, `boot.gd`, `run.sh`). Godot 4.7.2 Linux headless, ENet sur 127.0.0.1.

## Questions

1. Deux instances se connectent-elles avec `ENetMultiplayerPeer` en 4.7.2, et la poignée de main de l'ADR-0015 marche-t-elle en RPC (cas accepté + cas refusé) ?
2. Combien d'octets/s descendants coûte un instantané de 4 héros + 60 ennemis + 30 projectiles à 20 et 30 Hz, en naïf / compacté / delta ? Budget ADR : < 40 ko/s.
3. Les entrées horodatées à 60 Hz arrivent-elles au serveur, et à quel coût montant (budget < 6 ko/s) ?

## Montage

- Deux processus `godot --headless --path . -s boot.gd -- --server|--client ...`, lancés par `run.sh` (serveur en arrière-plan, client 1,5 s après), 6 à 8 s de mesure par scénario, `timeout 60`.
- `HOME`/XDG redirigés vers `/tmp/gdproto` : le profil utilisateur n'est pas touché. Le projet principal n'a pas été ouvert.
- Serveur : tick 60 Hz dans `_physics_process`, entités déterministes (formule cercle/sinus, `ent_state(k, tick)`), 4 héros + 60 ennemis + 30 projectiles = 94 entités. Les héros et les projectiles bougent à chaque instantané.
- Instantané via `@rpc("authority", "call_remote", "unreliable_ordered", 1)` (canal 1). Entrées via `@rpc("any_peer", "call_remote", "unreliable_ordered", 2)` (canal 2). Poignée de main et fin de test en `reliable`.
- Mesure : compteurs ENet réels, `peer.host.pop_statistic(ENetConnection.HOST_TOTAL_RECEIVED_DATA / SENT_DATA / *_PACKETS)` côté client et côté serveur (recoupement des deux côtés), fenêtre démarrée à la fin de la poignée de main. Ces octets incluent l'en-tête RPC de Godot et l'en-tête ENet, mais pas les 28 octets UDP/IP par datagramme (environ +0,7 ko/s à 24 paquets/s). Charge utile appli en plus.
- Le client recalcule la formule au tick reçu et mesure l'écart de position (validation du décodage et de la quantification).
- Formats :
  - (a) naïf : `snap_naive(tick:int, ents:Array)` avec un `Dictionary {id, pos:Vector3, yaw, hp, st}` par entité.
  - (b) compacté : `PackedByteArray`, en-tête 7 o (tick u32, drapeau keyframe u8, compte u16) + 12 o par entité (id u16, x/y/z u16 quantifiés sur ±64 m, cap u8, PV u16, état u8).
  - (c) delta : comme (b) mais les ennemis dont le tuple quantifié n'a pas changé depuis le dernier envoi sont omis. Héros et projectiles toujours envoyés. Keyframe complète chaque seconde (résiste à la perte d'un delta).
- Le delta dépend de la part d'ennemis qui bougent. La formule fige une fraction d'ennemis (position et cap constants, seuls PV/état changent de temps en temps) : 100 %, 50 %, 33 % ou 0 % mobiles.

## Résultats

### Q1 : connexion et poignée de main

| Cas | Résultat observé |
|---|---|
| Connexion 127.0.0.1 | OK. `create_server` / `create_client` renvoient 0, `peer_connected` des deux côtés (quasi instantané, délai non chronométré). Le client doit attendre `peer_connected` avant le premier RPC. |
| Client avec mêmes `protocol/data_version/content_hash/gen_version` | `hello ACCEPTE`, `hello_result ok=true`, puis la partie démarre. |
| Client avec `gen_version=2` (serveur 1) | Serveur : `REFUSE: gen_version: client=2 serveur=1;`. Client : `hello_result ok=false reason='gen_version: client=2 serveur=1;'`, puis déconnexion par `disconnect_peer` après 0,3 s (délai pour laisser partir le RPC fiable). |

La poignée de main fonctionne avec les RPC. Le motif de refus remonte intact (utile pour l'écran d'erreur). Le serveur n'envoie rien avant l'acceptation (`rpc_id` ciblé sur le pair accepté).

### Q2 : octets/s descendants (mesurés côté client, 8 s, 0 paquet perdu, 0 désordre)

| Format | Charge utile / instantané | 20 Hz (ko/s) | 30 Hz (ko/s) | Budget 40 ko/s |
|---|---|---|---|---|
| (a) naïf (Array de Dictionary, Vector3) | 11 280 o | **229,9** | **344,8** | dépassé x5,7 / x8,6 |
| (b) compacté, tout envoyé | 1 135 o | **22,95** | **34,5** | OK / OK (86 %) |
| (c) delta, 100 % d'ennemis mobiles | 1 135 o | 22,9 | 34,4 | OK / OK (aucun gain) |
| (c) delta, 50 % mobiles | 800 o moy. | 16,3 | 24,2 | OK |
| (c) delta, 33 % mobiles | 677 o moy. | 13,8 | 20,4 | OK |
| (c) delta, 0 % mobiles (héros + projectiles seuls) | 464 o moy. | 9,6 | 13,9 | OK |

Autres mesures :
- Surcoût fil (ENet + en-tête RPC) d'environ 12 o par paquet (22 952 o/s mesurés pour 20 x 1 135 = 22 700 o/s de charge utile).
- Le compacté tient en un seul datagramme : 1 135 o < MTU ENet de Godot (1 392 o) et < 1 200 o de l'ADR. Environ 24 paquets/s à 20 Hz, 34 à 30 Hz (instantanés + accusés des RPC fiables).
- Le naïf (11 280 o) dépasse le MTU : Godot affiche `WARNING: Sending 11270 bytes unreliably which is above the MTU (1392), this will result in higher packet loss`. ENet fragmente, et un seul fragment perdu fait perdre l'instantané entier. 183 paquets/s à 20 Hz.
- Précision de la quantification 16 bits sur ±64 m : écart maximal mesuré **0,0017 m** (pas théorique 0,002 m). Le décodage est correct. Le naïf donne 0 (float32 exact).
- Un delta occasionnel de keyframe fait que la taille max reste 1 135 o : le débit est lissé en moyenne, pas en pic.
- Le premier essai a révélé une erreur de modèle de ma part (projectiles hors de ±64 m, écart de 8,9 m). Corrigé : la plage de quantification doit couvrir toute l'arène, sinon la position se fige au bord.

### Q3 : entrées client -> serveur (60 Hz, trame de 10 o : tick u32, mouvement 2 x s8, caméra s16, boutons u16)

| Mode d'envoi | Paquets/s | Charge utile | Montant mesuré (ko/s) | Ticks manquants |
|---|---|---|---|---|
| 1 trame par paquet, 60 Hz | 59,8 | 10 o | **1,42** | 0 |
| 3 dernières trames par paquet, 60 Hz (redondance) | 59,7 | 30 o | **2,60** | 0 |
| 3 trames toutes les 3 ticks, 20 Hz | 19,8 | 30 o | **0,90** | 0 |

Toutes les entrées arrivent horodatées par tick (359 ticks distincts sur 359 en 6 s) et bien en dessous de 6 ko/s. Le surcoût est fixe : environ 23,6 o par paquet pour 10 o utiles (en-tête de Variant `PackedByteArray` 8 o + en-tête RPC + ENet). Il reste dominé par les en-têtes, donc la redondance 3 trames/paquet coûte peu (+1,2 ko/s).

## Ce qui marche

- ENet 4.7.2 local, RPC fiables et non fiables, canaux de transfert (`unreliable_ordered` avec canal 1/2).
- Compteurs ENet disponibles et fiables en 4.7.2 : `ENetConnection.pop_statistic(HOST_TOTAL_RECEIVED_DATA | HOST_TOTAL_SENT_DATA | HOST_TOTAL_RECEIVED_PACKETS | HOST_TOTAL_SENT_PACKETS)` via `ENetMultiplayerPeer.host`, et `ENetMultiplayerPeer.get_peer(id).get_statistic(ENetPacketPeer.PEER_ROUND_TRIP_TIME | PEER_PACKET_LOSS)` (RTT local 9 ms). Côté client et côté serveur, les deux comptes concordent (ex. 22 968 o/s envoyés par le serveur, 22 970 reçus par le client).
- Aucune API de 4.5 à 4.7 n'a cassé ce montage : conforme à `networking.md` (pas de changement réseau en 4.7).

## Ce qui casse / pièges rencontrés

- `func log(...)` dans un script : `Parse Error: Invalid argument for "log()" function: argument 1 should be "float" but is "String"`. Le nom entre en collision avec la fonction globale `log()`. À ne pas réutiliser comme nom de méthode.
- Un client `-s boot.gd` qui s'exécute depuis un `SceneTree` personnalisé fonctionne bien pour du headless (autoloads inutiles), mais il faut le même chemin de nœud (`/root/Net`) des deux côtés pour que les RPC se résolvent, et exactement les mêmes signatures de RPC (la somme de contrôle des méthodes RPC doit coïncider entre serveur et client, donc le même `content_hash` de scripts).
- Naïf : dépasse le MTU, fragmente, 230 à 345 ko/s : inutilisable.
- Delta : ne gagne rien quand tout bouge (cas pire : 60 ennemis mobiles). Il dépend du comportement des ennemis. Il fragilise aussi la perte : un delta perdu laisse un ennemi à une vieille position jusqu'à la keyframe suivante (jusqu'à 1 s). Non mesuré sous perte, faute de `tc` (voir ci-dessous).

## Bonus : latence 100 ms et perte 2 % (NON FAIT)

`tc` (iproute2) n'est pas installé dans cette VM (interfaces `lo`, `eth0`, `ifb0/1` présentes, uid 0, mais pas de binaire `tc` ni de module netem vérifié). Aucune mesure sous latence ou perte. Pour le faire sur une machine qui l'a :

```
sudo tc qdisc add dev lo root netem delay 100ms loss 2%
./run.sh packed 20 100 1 1 8      # puis delta 20 33
sudo tc qdisc del dev lo root
```

Le test à regarder : champs `lost`, `reorder`, `max_gap_ms`, `max_pos_err_m` du résultat client (l'erreur de position du delta sous perte). Attention : 100 ms de délai sur `lo` s'applique dans les deux sens (RTT 200 ms).

## Verdict

- Q1 : OUI. ENet + RPC en local, poignée de main acceptée et refusée avec motif.
- Q2 : le budget < 40 ko/s est tenu **uniquement en binaire compacté** : 22,95 ko/s à 20 Hz (57 %), 34,5 ko/s à 30 Hz (86 %, peu de marge pour les événements fiables). Le naïf est à 5,7 à 8,6 fois le budget.
- Q3 : OUI. 1,4 ko/s (1 trame/paquet) à 2,6 ko/s (redondance 3 trames) montants, sans trame manquante, budget 6 ko/s tenu.
- Limite : tout est local, sans perte, ni latence, ni 4 clients réels (un seul client mesuré, simulé par instance). C'est le coût par client descendant, donc l'ordre de grandeur est valide, mais la robustesse sous perte n'est pas prouvée.

## Recommandations

1. **Fréquence : 20 Hz** (ADR-0015) : 23 ko/s en pire cas, bonne marge. 30 Hz n'est pas nécessaire ; à n'envisager qu'avec le delta.
2. **Format : `PackedByteArray` compact** (12 o/entité, 16 bits par axe sur la plage entière de l'arène) dans un seul datagramme sous le MTU (< 1 200 o). Ne jamais envoyer d'`Array`/`Dictionary` de `Vector3` par RPC pour l'état de jeu.
3. **Delta : optionnel**, utile (-30 à -40 %) seulement avec beaucoup d'ennemis immobiles. Si adopté : keyframe complète chaque seconde au plus et numéro de tick de référence. À valider sous perte avant adoption.
4. **Marge d'ajouts** : l'ADR liste aussi vitesse et phase. Ajouter 2 x 16 bits de vitesse porte le record à 16 o, soit 1 510 o pour 94 entités : au-dessus du MTU. Prévoir de couper en deux paquets (héros + projectiles / ennemis) ou de ne pas envoyer la vitesse des ennemis (l'interpolation suffit).
5. **Entrées** : 1 trame/paquet à 60 Hz suffit sans perte ; en pratique redondance 3 trames/paquet pour 2,6 ko/s est bon marché. Mettre l'événementiel (mort, ramassage) en RPC fiable sur le canal 0 séparé des canaux d'instantané et d'entrée.
6. **Ne pas faire** : naïf `Dictionary`, instantané > MTU non fiable, RPC avant `peer_connected`, nommer une méthode `log`, supposer que le delta résiste à la perte sans keyframe.
7. À tester sur une machine avec `tc` : 100 ms / 2 % de perte, et 3 clients simultanés (le serveur envoie alors 3 x 23 ko/s = 69 ko/s montants côté hôte).
