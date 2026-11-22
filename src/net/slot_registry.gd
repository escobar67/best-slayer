extends RefCounted
## Registre des emplacements de l'hôte (ADR-0016 point 2 ; plan multijoueur E09a, E11b) : associe identifiant de pair
## Godot ↔ emplacement (1 à `max_players`) ↔ identité (secret de 128 bits, `host_secret_identity.gd`).
## C'est la SEULE source de « quel joueur m'envoie ce message » : chaque RPC exécuté sur l'hôte commence par
## `slot_for_sender(multiplayer.get_remote_sender_id())` ; un expéditeur sans emplacement est ignoré et compté
## (`unknown_senders`). L'emplacement n'est jamais lu dans un message du client.
## Délai de grâce d'un joueur coupé compté en TICKS de MatchServer (`grace_ticks`), jamais en temps réel : la règle
## suit la simulation (pause, ralenti du moteur) et se teste sans attendre.
## RefCounted pur, sans réseau : testable seul (`tests/unit/net/slot_registry_*_test.gd`).
##
## Exemple :
##   var reg := SlotRegistry.from_config(GameData.get_domain("net"))
##   reg.register_host()                       # pair 1 = emplacement 1
##   var slot := reg.accept(peer_id)           # 2, 3, 4 puis −1 (complet)
##   reg.slot_for_sender(peer_id)              # 2 ; pair inconnu : −1 (compté)
##   reg.peer_lost(peer_id, server.tick)       # coupure : emplacement gardé `grace_ticks`
##   reg.try_rejoin(new_peer, 2, secret, server.tick)   # bon secret dans le délai : même emplacement

const HostSecretIdentity := preload("res://src/net/host_secret_identity.gd")

## Pair et emplacement de l'hôte (le serveur Godot est toujours le pair 1).
const HOST_PEER := 1
const HOST_SLOT := 1

## Joueurs au plus, hôte compris (net.json > max_players).
var max_players := 4
## Délai de grâce d'un emplacement dont le joueur est coupé, en ticks (net.json > reconnect_grace_s × 60).
var grace_ticks := 3600
## Identité des joueurs (secret par emplacement). Injectable pour les tests.
var identity: RefCounted = HostSecretIdentity.new()
## Messages reçus d'un pair sans emplacement accepté (ignorés).
var unknown_senders := 0

## Emplacement → {"peer": int (0 = absent), "absent_since": int (tick, −1 = présent)}
var _slots := {}
## Pair → emplacement (joueurs présents seulement)
var _by_peer := {}


## Registre réglé par net.json (`max_players`, `reconnect_grace_s`) ; `ticks_per_second` : 60 (ADR-0006).
static func from_config(cfg: Dictionary, ticks_per_second := 60) -> RefCounted:
	var reg: RefCounted = load("res://src/net/slot_registry.gd").new()
	reg.set("max_players", int(cfg.get("max_players", 4)))
	reg.set("grace_ticks", grace_ticks_for(float(cfg.get("reconnect_grace_s", 60.0)), ticks_per_second))
	return reg


## Délai de grâce en ticks pour `seconds` secondes. Fonction pure.
static func grace_ticks_for(seconds: float, ticks_per_second := 60) -> int:
	return maxi(0, roundi(seconds * float(ticks_per_second)))


## Inscrit l'hôte (pair 1) dans l'emplacement 1. Renvoie 1.
func register_host(peer_id := HOST_PEER) -> int:
	_slots[HOST_SLOT] = {"peer": peer_id, "absent_since": -1}
	_by_peer[peer_id] = HOST_SLOT
	return HOST_SLOT


## Accepte un nouvel invité : lui donne le plus petit emplacement libre (2 à `max_players` une fois l'hôte inscrit) et
## tire son secret.
## Renvoie l'emplacement, ou −1 si la partie est complète (un emplacement qui attend une reconnexion reste réservé),
## si le pair est déjà inscrit ou si l'identifiant est invalide.
func accept(peer_id: int) -> int:
	if peer_id <= 0 or _by_peer.has(peer_id):
		return -1
	for slot in range(1, max_players + 1):
		if not _slots.has(slot):
			_slots[slot] = {"peer": peer_id, "absent_since": -1}
			_by_peer[peer_id] = slot
			identity.call("issue", slot)
			return slot
	return -1


## Emplacement de l'expéditeur `peer_id`, ou −1 (pair inconnu ou parti) : le message est alors ignoré et compté.
func slot_for_sender(peer_id: int) -> int:
	if _by_peer.has(peer_id):
		return int(_by_peer[peer_id])
	unknown_senders += 1
	return -1


## Emplacement du pair `peer_id` sans rien compter (événements du transport : connexion, coupure) ; −1 s'il est inconnu.
func slot_of_peer(peer_id: int) -> int:
	return int(_by_peer.get(peer_id, -1))


## Pair qui occupe `slot` (0 si l'emplacement est libre ou son joueur absent).
func peer_of(slot: int) -> int:
	return int((_slots.get(slot, {}) as Dictionary).get("peer", 0))


## Secret de `slot`, à envoyer au SEUL joueur de cet emplacement (vide pour l'hôte ou un emplacement libre).
func secret_for(slot: int) -> PackedByteArray:
	return identity.call("credentials", slot)


## Vrai si `secret` est celui de `slot` (emplacement occupé, présent ou absent). Comparaison en temps constant.
func holds_secret(slot: int, secret: PackedByteArray) -> bool:
	return _slots.has(slot) and bool(identity.call("verify", slot, secret))


## Le joueur de `slot` est coupé au tick `tick` : son emplacement lui reste réservé `grace_ticks` ticks.
## Renvoie faux si l'emplacement est libre ou déjà absent.
func mark_absent(slot: int, tick: int) -> bool:
	if not _slots.has(slot) or is_absent(slot):
		return false
	_by_peer.erase(peer_of(slot))
	_slots[slot] = {"peer": 0, "absent_since": tick}
	return true


## Le pair `peer_id` est coupé au tick `tick` : renvoie son emplacement (marqué absent), ou −1 s'il était inconnu.
func peer_lost(peer_id: int, tick: int) -> int:
	if not _by_peer.has(peer_id):
		return -1
	var slot := int(_by_peer[peer_id])
	mark_absent(slot, tick)
	return slot


## Reconnexion : le pair `peer_id` présente (`slot`, `secret`) au tick `tick`. Vrai (même emplacement repris) si
## l'emplacement attend une reconnexion, que le délai de grâce n'est pas dépassé et que le secret est le bon.
func try_rejoin(peer_id: int, slot: int, secret: PackedByteArray, tick: int) -> bool:
	if peer_id <= 0 or _by_peer.has(peer_id) or not is_absent(slot):
		return false
	if tick - int(_slots[slot]["absent_since"]) > grace_ticks:
		return false
	if not bool(identity.call("verify", slot, secret)):
		return false
	_slots[slot] = {"peer": peer_id, "absent_since": -1}
	_by_peer[peer_id] = slot
	return true


## Libère les emplacements dont le délai de grâce est dépassé au tick `tick` (joueurs considérés partis) et les
## renvoie, par ordre croissant.
func expire(tick: int) -> Array[int]:
	var gone: Array[int] = []
	for slot: int in _slots.keys():
		if is_absent(slot) and tick - int(_slots[slot]["absent_since"]) > grace_ticks:
			gone.append(slot)
	gone.sort()
	for slot in gone:
		release(slot)
	return gone


## Libère `slot` tout de suite (départ volontaire, invité renvoyé avant le départ) et oublie son secret.
func release(slot: int) -> void:
	if not _slots.has(slot):
		return
	_by_peer.erase(peer_of(slot))
	_slots.erase(slot)
	identity.call("forget", slot)


## Vrai si `slot` attend la reconnexion de son joueur.
func is_absent(slot: int) -> bool:
	return _slots.has(slot) and int(_slots[slot]["absent_since"]) >= 0


## Vrai si au moins un emplacement attend une reconnexion.
func awaiting_rejoin() -> bool:
	for slot: int in _slots:
		if is_absent(slot):
			return true
	return false


## Emplacements occupés (présents ou absents), par ordre croissant.
func slots() -> Array[int]:
	var out: Array[int] = []
	for slot: int in _slots:
		out.append(slot)
	out.sort()
	return out


## Emplacements des invités présents (sans l'hôte), par ordre croissant.
func guest_slots() -> Array[int]:
	var out: Array[int] = []
	for slot in slots():
		if slot != HOST_SLOT and not is_absent(slot):
			out.append(slot)
	return out


## Nombre d'emplacements occupés (présents ou absents).
func count() -> int:
	return _slots.size()


## Remet le registre à zéro (fin de session) ; les secrets meurent avec la partie.
func clear() -> void:
	_slots.clear()
	_by_peer.clear()
	identity.call("clear")
	unknown_senders = 0
