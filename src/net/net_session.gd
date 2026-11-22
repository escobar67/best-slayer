extends Node
## Session réseau (ADR-0016 point 1 ; plan multijoueur E09b, E10a, E11a, E11b) : SEUL code du jeu qui crée ou remplace
## `multiplayer.multiplayer_peer`. Le gameplay, MatchServer et l'interface ne voient jamais ENet : ils parlent
## d'emplacements (`slot`), et les commandes d'un invité entrent par `MatchServer.submit_input(slot, frame)`.
## Nœud persistant posé à la racine (`/root/NetSession`, même chemin chez l'hôte et chez l'invité : les RPC s'y
## résolvent), qui survit aux changements de scène (menu → arène). Le solo n'en crée pas : il démarre par
## `use_offline` (pair hors ligne, aucune socket).
##
## Sécurité de l'hôte (technique.md §3.2 bis, règles « must ») :
##   - `auth_callback` + `auth_timeout` : l'invité se présente par un « bonjour » versionné (`handshake.gd`) ; l'hôte
##     n'appelle `complete_auth` qu'après acceptation. Tant qu'elle n'est pas faite, SceneMultiplayer jette tout autre
##     paquet de ce pair (aucun RPC exécuté) ; un pair muet est coupé après `auth_timeout_s`.
##   - chaque RPC reçu par l'hôte retrouve l'emplacement par `SlotRegistry.slot_for_sender(get_remote_sender_id())`,
##     JAMAIS par un emplacement écrit par le client ; un expéditeur inconnu est ignoré et compté ;
##   - limite de débit par emplacement (entrées et demandes fiables, net.json) ; `allow_object_decoding = false` ;
##     serveur ENet pour `max_players − 1` invités (+ connexions de réserve pour l'authentification ; les joueurs restent
##     bornés par SlotRegistry) ; `refuse_new_connections` dès que la partie se prépare ; au plus `auth_messages_max`
##     messages par pair non authentifié, un pair refusé est ignoré, une poignée inachevée rend sa place ;
##   - les RPC « authority » (hôte → invité) sont refusés par Godot s'ils viennent d'un autre pair que l'hôte.
##
## Démarrage synchronisé (E10a) : l'hôte envoie à chaque invité `{seed, mode, difficulty, players: [{slot, hero_id,
## me}]}` ; l'invité appelle `Rng.begin_match(seed)` (il ne tire JAMAIS dans les flux de gameplay, ADR-0007), charge
## l'arène EN ARRIÈRE-PLAN (le réseau reste servi ; signe de vie toutes les `ready_timeout_s` / 4) en mode réplique et
## répond « prêt » ; l'hôte charge son arène quand tous sont prêts, ou renvoie au menu un invité MUET (ni « prêt » ni signe
## de vie pendant `ready_timeout_s`), démarre la partie, puis envoie « go ». Pendant ce démarrage, le délai de coupure
## ENet est élargi (`loading_timeout_ms`) : un PC qui compile ses shaders peut se figer plusieurs secondes.
## Ce que voit l'invité à cette étape : l'arène (même relief, même graine) et les héros, placés là où l'hôte le dit
## (état des héros à 20 /s, `hero_state_codec.gd`) ; PAS encore les ennemis, coups, gemmes ni offres (E13 à E16).
##
## États (table `TRANSITIONS`) :
##   OFFLINE  aucune session (solo, menu) ;
##   HOSTING  hôte : salon ouvert, invités acceptés ;            JOINING  invité : connexion et poignée de main ;
##   LOBBY    invité : accepté, attend le lancement ;            LOADING  préparation (réglages envoyés / arène qui charge) ;
##   RUNNING  partie en cours.
##
## Exemple (hôte) :  var s := NetSession.ensure(get_tree()); s.host(); …; s.start_match("tranche", "normal")
## Exemple (invité) : NetSession.ensure(get_tree()).join("192.168.1.20")

const SCRIPT_PATH := "res://src/net/net_session.gd"
const OfflineTransport := preload("res://src/net/offline_transport.gd")
const EnetTransport := preload("res://src/net/enet_transport.gd")
const SlotRegistry := preload("res://src/net/slot_registry.gd")
const Handshake := preload("res://src/net/handshake.gd")
const InputChannel := preload("res://src/net/input_channel.gd")
const HeroStateCodec := preload("res://src/net/hero_state_codec.gd")
const DirectLobby := preload("res://src/net/direct_lobby.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const ScriptedInput := preload("res://src/gameplay/player/scripted_input.gd")
const BotDriver := preload("res://src/gameplay/player/bot_driver.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")

const NODE_NAME := "NetSession"
const GROUP := &"net_session"
const ARENA := "res://src/levels/arena/arena.tscn"
const MENU := "res://src/ui/main_menu.tscn"
## Après MatchServer (−100), avant les héros (0) : les trames reçues sont appliquées au tick même (comme BotDriver).
const PHYSICS_PRIORITY := -50
const TICKS_PER_SECOND := 60

enum State { OFFLINE, HOSTING, JOINING, LOBBY, LOADING, RUNNING }
## Transitions permises (toute autre est refusée et signalée) ; OFFLINE est toujours permis (départ, coupure).
const TRANSITIONS := {
	State.OFFLINE: [State.HOSTING, State.JOINING],
	State.HOSTING: [State.LOADING, State.OFFLINE],
	State.JOINING: [State.LOBBY, State.OFFLINE],
	State.LOBBY: [State.LOADING, State.OFFLINE],
	State.LOADING: [State.RUNNING, State.OFFLINE],
	State.RUNNING: [State.OFFLINE],
}

signal state_changed(state: int)
## Hôte et invité : la liste des joueurs du salon a changé (`lobby_players()`).
signal lobby_changed
## Hôte : un invité est accepté (emplacement `slot`) ; parti (`reason` : "disconnected", "left", "ready_timeout"…).
signal peer_joined(slot: int)
signal peer_left(slot: int, reason: String)
## Hôte : un pair a été refusé à la poignée de main (motif `code`).
signal peer_refused(peer_id: int, code: String)
## Invité : accepté par l'hôte dans l'emplacement `slot` ; refusé (motif, valeur de l'invité, valeur de l'hôte).
signal accepted(slot: int)
signal refused(code: String, guest: String, host: String)
## Échec local (adresse invalide, port pris, connexion impossible, délai dépassé).
signal failed(code: String)
## La partie réseau a démarré (hôte : après MatchServer.start ; invité : à la réception de « go »).
signal match_running
## Journal et harnais : état des héros envoyé (hôte) ou appliqué (invité) pour le tick `tick`.
signal hero_state_sent(tick: int, heroes: Array)
signal hero_state_applied(tick: int, heroes: Array)

var state := State.OFFLINE
## "host", "guest" ou "" (hors session).
var role := ""
## Transport (ENet par défaut ; `fake_transport.gd` dans les tests). Ne pas changer pendant une session.
var transport: RefCounted = EnetTransport.new()
## Réglages réseau (net.json) ; chargés à `host` / `join` s'ils sont vides (les tests les injectent).
var config := {}
## Champs du bonjour remplacés (harnais : `--net-fake-data-version`, tests : autre version). Debug seulement.
var hello_override := {}
## Champs de référence de l'hôte remplacés (tests).
var host_info_override := {}
## Chargement d'une scène (chemin) : `change_scene_to_file` par défaut ; les tests le remplacent.
var scene_loader: Callable = Callable()
## Héros de ce poste piloté par le bot scripté (`--bot`, harnais et tests à plusieurs sans manette).
var bot := false
## Registre des emplacements (hôte).
var registry: RefCounted
## Invité : emplacement attribué et secret de reconnexion (gardé pour la reconnexion, J3).
var my_slot := 0
var my_secret := PackedByteArray()
## Salon : emplacement → {"hero_id": String} (hôte : invités admis par Godot seulement).
var lobby := {}
## Hôte : héros annoncé par un invité accepté, en attente de son admission (emplacement → id).
var _pending_heroes := {}
## Réglages de la partie (hôte : envoyés ; invité : reçus et validés).
var setup := {}
## Serveur de partie (hôte, posé par le directeur de vagues après MatchServer.start).
var match_server: Node
## Compteurs (journal, harnais) : refus, expéditeurs inconnus, limites de débit, états d'héros illisibles ou anciens.
var counters := {"refused": 0, "unknown_sender": 0, "rate_limited": 0, "bad_state": 0, "old_state": 0}
## Message à montrer au menu après un retour forcé ({"code": String, "args": Array}), lu par `take_notice`.
static var notice := {}

var _peer: MultiplayerPeer
## Pairs fermés en douceur : polled jusqu'à `close` pour que le dernier message (départ, refus) parte.
var _retiring: Array = []
var _receivers := {}
var _sender: RefCounted
var _bot_input: RefCounted
var _ready_slots := {}
## Hôte : emplacement → instant (ms) où l'invité, sans signe de vie ni « prêt », est renvoyé (ready_timeout_s).
var _ready_deadlines := {}
## Hôte : plafond absolu du démarrage (début du chargement + 2 × ready_timeout_s) : les signes de vie ne le repoussent pas.
var _ready_hard_deadline_ms := 0
## Hôte : versions de référence, calculées une fois à l'ouverture du salon (un bonjour ne relit aucun fichier).
var _host_info_cache := {}
## Hôte : pairs refusés en attente de coupure (un second bonjour pendant ce délai est ignoré).
var _refused_peers := {}
## Hôte : messages d'authentification reçus par pair non authentifié (au-delà de auth_messages_max : coupé).
var _auth_counts := {}
## Arène en cours de chargement en arrière-plan (le réseau reste servi pendant ce temps) ; "" sinon.
var _loading_path := ""
## Invité : dernier signe de vie envoyé pendant le chargement (ms).
var _last_beat_ms := 0
var _deadline_ms := 0
var _host_launched := false
var _expect_arena := false
var _last_hero_tick := -1
var _pending_state := {}
var _heroes: Array = []
var _local_hero: Node3D
## Invité : emplacement → {"pos": Vector3, "yaw": float} (dernier état de l'hôte, rejoint en douceur).
var _targets := {}
var _rate := {}
var _rate_window_ms := 0


# --- Accès ----------------------------------------------------------------------------------------

## Session posée à la racine de `tree`, ou null.
static func find(tree: SceneTree) -> Node:
	return tree.root.get_node_or_null(NODE_NAME) if tree != null else null


## Session de `tree`, créée à la racine si besoin (hors `_ready` d'un nœud : la racine ne doit pas être occupée).
static func ensure(tree: SceneTree) -> Node:
	var s := find(tree)
	if s == null:
		s = (load(SCRIPT_PATH) as GDScript).new()
		s.name = NODE_NAME
		tree.root.add_child(s)
	return s


## Solo (plan multijoueur E09b ; ADR-0016 « le solo démarre sans réseau ») : ferme une session éventuelle et pose le pair
## hors ligne de `OfflineTransport` (aucune socket) ; la prochaine partie est un solo classique.
static func use_offline(tree: SceneTree) -> void:
	var s := find(tree)
	if s != null:
		s.call("leave")
	var mp := tree.get_multiplayer()
	if mp != null and not (mp.multiplayer_peer is OfflineMultiplayerPeer):
		mp.multiplayer_peer = OfflineTransport.new().make_server_peer({})
	var settings := tree.root.get_node_or_null("MatchSettings")
	if settings != null:
		settings.call("reset_players")


## Message laissé par une session fermée de force (renvoi au menu), puis effacé. {} s'il n'y en a pas.
static func take_notice() -> Dictionary:
	var n := notice
	notice = {}
	return n


## Vrai pendant une session (hôte ou invité).
func is_online() -> bool:
	return state != State.OFFLINE


func is_host() -> bool:
	return role == "host" and state != State.OFFLINE


func is_guest() -> bool:
	return role == "guest" and state != State.OFFLINE


## Joueurs du salon, par emplacement croissant : [{"slot": int, "hero_id": String}].
func lobby_players() -> Array:
	var out: Array = []
	var slots: Array = lobby.keys()
	slots.sort()
	for slot: int in slots:
		out.append({"slot": slot, "hero_id": str((lobby[slot] as Dictionary).get("hero_id", ""))})
	return out


## Héros de la partie de ce poste, « emplacement:héros » par emplacement croissant (journal, harnais).
func hero_roster() -> Array[String]:
	var list: Array = match_server.call("heroes") if is_host() and is_instance_valid(match_server) else _heroes
	var out: Array[String] = []
	for h: Variant in list:
		if is_instance_valid(h):
			out.append("%d:%s" % [int((h as Node).get("slot")), str((h as Node).get("hero_id"))])
	out.sort()
	return out


func _enter_tree() -> void:
	add_to_group(GROUP)
	process_physics_priority = PHYSICS_PRIORITY
	process_mode = Node.PROCESS_MODE_ALWAYS
	if not get_tree().scene_changed.is_connected(_on_scene_changed):
		get_tree().scene_changed.connect(_on_scene_changed)


func _exit_tree() -> void:
	if get_tree().scene_changed.is_connected(_on_scene_changed):
		get_tree().scene_changed.disconnect(_on_scene_changed)
	leave(true)
	for p: MultiplayerPeer in _retiring:
		p.close()
	_retiring.clear()


# --- Ouvrir et fermer -----------------------------------------------------------------------------

## Hôte : ouvre le salon sur `port_override` (0 = net.json > port). Le héros de l'hôte est `hero_id`.
## Renvoie OK, ou une erreur (`failed` émis avec le motif du transport, ex. "bind_failed").
func host(port_override := 0, hero_id := "") -> Error:
	if state != State.OFFLINE:
		return ERR_ALREADY_IN_USE
	_load_config()
	var host_cfg := DirectLobby.host_config(config, port_override)
	var peer: MultiplayerPeer = transport.call("make_server_peer", host_cfg)
	if peer == null and not _retiring.is_empty():
		# Salon quitté il y a moins de refusal_linger_ms : l'ancien serveur tient encore le port. On le ferme et on réessaie.
		_close_all_retired()
		peer = transport.call("make_server_peer", host_cfg)
	if peer == null:
		failed.emit(str(transport.get("last_error")))
		return ERR_CANT_CREATE
	role = "host"
	_host_info_cache = Handshake.local_info("", str(transport.call("transport_name")))
	_host_info_cache.merge(host_info_override, true)
	registry = SlotRegistry.from_config(config, TICKS_PER_SECOND)
	registry.call("register_host")
	lobby = {SlotRegistry.HOST_SLOT: {"hero_id": Roster.valid_id(hero_id if hero_id != "" else _settings_hero())}}
	_install(peer)
	_set_state(State.HOSTING)
	lobby_changed.emit()
	return OK


## Invité : se connecte à l'adresse saisie `text` (« IP », « IP:port », « [IPv6]:port », nom Tailscale…).
## Renvoie OK, ou une erreur (`failed` émis : "empty", "bad_address", "bad_port", "connect_failed").
func join(text: String) -> Error:
	if state != State.OFFLINE:
		return ERR_ALREADY_IN_USE
	_load_config()
	var target := DirectLobby.parse_target(text, int(config.get("port", 24680)))
	if not bool(target["ok"]):
		failed.emit(str(target["reason"]))
		return ERR_INVALID_PARAMETER
	var peer: MultiplayerPeer = transport.call("make_client_peer", target)
	if peer == null:
		failed.emit(str(transport.get("last_error")))
		return ERR_CANT_CONNECT
	role = "guest"
	_install(peer)
	_deadline_ms = Time.get_ticks_msec() + int(float(config.get("connect_timeout_s", 10.0)) * 1000.0)
	_set_state(State.JOINING)
	return OK


## Quitte la session (départ volontaire, retour au menu, fin de partie). L'invité prévient l'hôte, l'hôte prévient ses
## invités (« host_left ») ; le pair est fermé en douceur (`immediate` : tout de suite) et remplacé par le pair hors
## ligne (solo).
func leave(immediate := false) -> void:
	if state == State.OFFLINE and _peer == null:
		return
	if _peer != null and _peer.get_connection_status() == MultiplayerPeer.CONNECTION_CONNECTED:
		if role == "guest" and multiplayer.get_peers().has(1):
			_rpc_bye.rpc_id(1)
		elif role == "host" and registry != null:
			for slot: int in registry.call("guest_slots"):
				var pid := int(registry.call("peer_of", slot))
				if multiplayer.get_peers().has(pid):
					_rpc_closed.rpc_id(pid, "host_left")
	var old := _peer
	var had_role := role != ""
	_teardown()
	if old != null:
		if immediate:
			old.close()
		else:
			_retire(old)
	_reset()
	if had_role and is_inside_tree():
		# La partie réseau est finie pour ce poste : la prochaine partie est un solo (« Rejouer » ne relance jamais une coop
		# dont les autres héros n'auraient plus de joueur). Plan multijoueur, relecture sécurité M6.
		var settings := get_tree().root.get_node_or_null("MatchSettings")
		if settings != null:
			settings.call("reset_players")
	_set_state(State.OFFLINE)


func _load_config() -> void:
	if config.is_empty():
		config = GameData.get_domain("net")


func _settings_hero() -> String:
	var settings := get_tree().root.get_node_or_null("MatchSettings")
	return str(settings.get("hero")) if settings != null else "fantassin"


## Pose le pair `peer` sur le SceneMultiplayer de ce nœud, réglé pour la sécurité de l'hôte.
func _install(peer: MultiplayerPeer) -> void:
	var mp := multiplayer as SceneMultiplayer
	mp.multiplayer_peer = null   # réglages modifiables seulement sans pair connecté (server_relay)
	mp.allow_object_decoding = false
	mp.server_relay = false   # les invités ne se parlent jamais entre eux : tout passe par l'hôte
	mp.auth_timeout = float(config.get("auth_timeout_s", 5.0))
	mp.auth_callback = _on_auth   # (refuse_new_connections : faux sur un pair neuf ; réglable seulement avec un pair)
	mp.peer_authenticating.connect(_on_peer_authenticating)
	mp.peer_authentication_failed.connect(_on_peer_authentication_failed)
	mp.peer_connected.connect(_on_peer_connected)
	mp.peer_disconnected.connect(_on_peer_disconnected)
	mp.connection_failed.connect(_on_connection_failed)
	mp.server_disconnected.connect(_on_server_disconnected)
	_peer = peer
	mp.multiplayer_peer = peer


func _teardown() -> void:
	var mp := multiplayer as SceneMultiplayer if is_inside_tree() else null
	if mp == null:
		_peer = null
		return
	for pair in [[mp.peer_authenticating, _on_peer_authenticating],
			[mp.peer_authentication_failed, _on_peer_authentication_failed], [mp.peer_connected, _on_peer_connected],
			[mp.peer_disconnected, _on_peer_disconnected], [mp.connection_failed, _on_connection_failed],
			[mp.server_disconnected, _on_server_disconnected]]:
		if (pair[0] as Signal).is_connected(pair[1]):
			(pair[0] as Signal).disconnect(pair[1])
	if _peer != null and mp.multiplayer_peer == _peer:
		mp.multiplayer_peer = null
		mp.auth_callback = Callable()
		mp.multiplayer_peer = OfflineTransport.new().make_server_peer({})
	_peer = null


## Ferme `peer` après `refusal_linger_ms` en continuant de le servir (le dernier message fiable a le temps de partir).
func _retire(peer: MultiplayerPeer) -> void:
	_retiring.append(peer)
	get_tree().create_timer(_linger_s(), true).timeout.connect(_close_retired.bind(peer))


func _close_all_retired() -> void:
	for p: MultiplayerPeer in _retiring.duplicate():
		_close_retired(p)


func _close_retired(peer: MultiplayerPeer) -> void:
	if _retiring.has(peer):
		_retiring.erase(peer)
		peer.close()


## Délai entre un dernier message (refus, renvoi, départ) et la coupure (net.json > refusal_linger_ms), en secondes.
func _linger_s() -> float:
	return float(config.get("refusal_linger_ms", 300)) / 1000.0


## Coupe le pair `peer_id` du pair `peer` après le délai `_linger_s` (le message fiable envoyé juste avant part d'abord).
func _disconnect_later(peer: MultiplayerPeer, peer_id: int) -> void:
	if peer == null or not is_inside_tree():
		return
	get_tree().create_timer(_linger_s(), true).timeout.connect(_disconnect_now.bind(peer, peer_id))


func _disconnect_now(peer: MultiplayerPeer, peer_id: int) -> void:
	if peer == _peer and peer.get_connection_status() == MultiplayerPeer.CONNECTION_CONNECTED:
		peer.disconnect_peer(peer_id)


func _reset() -> void:
	role = ""
	if registry != null:
		registry.call("clear")
	registry = null
	my_slot = 0
	my_secret = PackedByteArray()
	lobby = {}
	_pending_heroes = {}
	setup = {}
	match_server = null
	_receivers = {}
	_sender = null
	_bot_input = null
	_ready_slots = {}
	_ready_deadlines = {}
	_ready_hard_deadline_ms = 0
	_host_info_cache = {}
	_refused_peers = {}
	_auth_counts = {}
	_loading_path = ""
	_host_launched = false
	_expect_arena = false
	_last_hero_tick = -1
	_pending_state = {}
	_heroes = []
	_local_hero = null
	_targets = {}
	_rate = {}


func _set_state(next: State) -> void:
	if next == state:
		return
	if next != State.OFFLINE and not (TRANSITIONS[state] as Array).has(next):
		push_warning("NetSession : transition refusée %s → %s" % [State.keys()[state], State.keys()[next]])
		return
	state = next
	state_changed.emit(state)


## Fin forcée de la session (invité refusé, coupé, partie finie) avec un message pour l'écran d'accueil (`notice`) ;
## retour au menu si l'arène était chargée.
func _drop_to_menu(code: String, args: Array = []) -> void:
	notice = {"code": code, "args": args}
	var was_in_arena := _expect_arena
	leave()
	if was_in_arena:
		_load(MENU)   # depuis le menu (refus, échec de connexion), le panneau du salon affiche le message lui-même


## Change de scène vers `path`. L'arène est chargée EN ARRIÈRE-PLAN (`ResourceLoader.load_threaded_request`) : pendant
## ce temps le jeu continue de servir le réseau (accusés ENet, signes de vie de l'invité) au lieu de se figer.
func _load(path: String) -> void:
	if scene_loader.is_valid():
		scene_loader.call(path)
	elif is_inside_tree():
		if path == ARENA and ResourceLoader.load_threaded_request(path) == OK:
			_loading_path = path
			_last_beat_ms = 0
		else:
			get_tree().change_scene_to_file.call_deferred(path)


## Suit le chargement en arrière-plan ; la scène est posée dès qu'elle est prête. L'invité envoie un signe de vie toutes
## les `ready_timeout_s` / 4 secondes : un invité qui charge n'est pas « muet ».
func _poll_loading(now: int) -> void:
	if _loading_path == "":
		return
	var status := ResourceLoader.load_threaded_get_status(_loading_path)
	if status == ResourceLoader.THREAD_LOAD_IN_PROGRESS:
		var beat := int(float(config.get("ready_timeout_s", 20.0)) * 250.0)
		if role == "guest" and state == State.LOADING and now - _last_beat_ms >= beat:
			_last_beat_ms = now
			_rpc_loading.rpc_id(1)
		return
	var path := _loading_path
	_loading_path = ""
	var scene := ResourceLoader.load_threaded_get(path) as PackedScene if status == ResourceLoader.THREAD_LOAD_LOADED else null
	if scene != null:
		get_tree().change_scene_to_packed(scene)
	else:
		get_tree().change_scene_to_file(path)


## Hors de l'arène alors qu'une partie réseau était chargée (abandon, retour au hub ou à l'accueil) : la session se ferme.
func _on_scene_changed() -> void:
	if not _expect_arena or state == State.OFFLINE:
		return
	var scene := get_tree().current_scene
	if scene == null or scene.scene_file_path != ARENA:
		leave()


# --- Poignée de main ------------------------------------------------------------------------------

## Le transport a relié le pair `id` ; SceneMultiplayer attend son authentification. L'invité se présente.
func _on_peer_authenticating(id: int) -> void:
	transport.call("configure_connection", _peer, id, config)
	if role == "guest" and id == 1:
		(multiplayer as SceneMultiplayer).send_auth(1, Handshake.encode_hello(_hello_info()))


func _hello_info() -> Dictionary:
	var info := Handshake.local_info(_settings_hero(), str(transport.call("transport_name")))
	info.merge(hello_override, true)
	return info


## Versions de référence de l'hôte (figées à `host()` : aucun fichier relu à chaque bonjour).
func _host_info() -> Dictionary:
	return _host_info_cache


## Message d'authentification reçu du pair `id` (le bonjour chez l'hôte, la réponse chez l'invité).
func _on_auth(id: int, data: PackedByteArray) -> void:
	if role == "host":
		_host_auth(id, data)
	elif role == "guest" and id == 1:
		_guest_auth(data)


func _host_auth(id: int, data: PackedByteArray) -> void:
	# Un pair non authentifié n'a droit qu'à quelques messages : au-delà, il est coupé tout de suite (relecture SEC-003)
	_auth_counts[id] = int(_auth_counts.get(id, 0)) + 1
	if int(_auth_counts[id]) > int(config.get("auth_messages_max", 4)):
		counters["refused"] = int(counters["refused"]) + 1
		_peer.disconnect_peer(id)
		return
	if int(registry.call("slot_of_peer", id)) > 0 or _refused_peers.has(id):
		return   # déjà accepté, ou refusé et sur le point d'être coupé : un nouveau bonjour est ignoré
	var hello := Handshake.decode_hello(data)
	var verdict := Handshake.check(hello, _host_info())
	if bool(verdict["ok"]) and state != State.HOSTING:
		verdict = Handshake.refusal(Handshake.CODE_IN_PROGRESS, "", "")
	var slot := -1
	if bool(verdict["ok"]):
		slot = int(registry.call("accept", id))
		if slot < 0:
			verdict = Handshake.refusal(Handshake.CODE_FULL, "", str(config.get("max_players", 4)))
	if not bool(verdict["ok"]):
		_refuse(id, verdict)
		return
	_pending_heroes[slot] = Roster.valid_id(str(hello.get("hero_id", "")))
	var rx := InputChannel.Receiver.new()
	rx.buffer_ticks = int(config.get("jitter_buffer_ticks", 3))
	_receivers[slot] = rx
	var mp := multiplayer as SceneMultiplayer
	mp.send_auth(id, Handshake.encode_accept(slot, registry.call("secret_for", slot)))
	mp.complete_auth(id)


## Refus : le motif part par le canal d'authentification, puis le pair est coupé (`refusal_linger_ms` plus tard).
func _refuse(id: int, verdict: Dictionary) -> void:
	_refused_peers[id] = true
	counters["refused"] = int(counters["refused"]) + 1
	peer_refused.emit(id, str(verdict["code"]))
	(multiplayer as SceneMultiplayer).send_auth(id, Handshake.encode_refuse(verdict))
	_disconnect_later(_peer, id)


func _guest_auth(data: PackedByteArray) -> void:
	var reply := Handshake.decode_reply(data)
	if not bool(reply["ok"]):
		refused.emit(str(reply["code"]), str(reply["guest"]), str(reply["host"]))
		_drop_to_menu("refused", [str(reply["code"]), str(reply["guest"]), str(reply["host"])])
		return
	my_slot = int(reply["slot"])
	my_secret = reply["secret"]
	(multiplayer as SceneMultiplayer).complete_auth(1)


## Poignée de main inachevée (délai `auth_timeout_s`, coupure pendant l'échange, pair qui n'appelle jamais
## `complete_auth`). Godot 4.7.2 n'émet alors QUE ce signal (jamais `peer_disconnected`, vérifié) : l'hôte libère ici la
## place donnée à un pair accepté qui n'est jamais entré au salon (relecture sécurité SEC-001).
func _on_peer_authentication_failed(id: int) -> void:
	if role == "host" and registry != null:
		_refused_peers.erase(id)
		_auth_counts.erase(id)
		var slot := int(registry.call("slot_of_peer", id))
		if slot > 0 and not lobby.has(slot):
			_forget_slot(slot)
			peer_left.emit(slot, "auth_failed")
			_check_all_ready()
		return
	if role == "guest" and id == 1 and state == State.JOINING:
		failed.emit("auth_failed")
		_drop_to_menu("auth_failed")


## Authentification terminée des deux côtés : le pair `id` peut échanger des RPC. Chez l'hôte, il entre alors au salon
## (pas avant : un invité accepté mais pas encore admis par Godot ne peut pas recevoir de RPC).
func _on_peer_connected(id: int) -> void:
	if role == "host":
		var slot := int(registry.call("slot_of_peer", id))
		if slot > 0 and state == State.HOSTING:
			lobby[slot] = {"hero_id": str(_pending_heroes.get(slot, "fantassin"))}
			_pending_heroes.erase(slot)
			peer_joined.emit(slot)
			_broadcast_lobby()
	elif role == "guest" and id == 1 and state == State.JOINING:
		_set_state(State.LOBBY)
		accepted.emit(my_slot)


func _on_peer_disconnected(id: int) -> void:
	if role != "host" or registry == null:
		return
	_refused_peers.erase(id)
	_auth_counts.erase(id)
	var slot := int(registry.call("slot_of_peer", id))
	if slot < 1:
		return
	if state == State.RUNNING:
		var tick := int(match_server.get("tick")) if is_instance_valid(match_server) else 0
		registry.call("peer_lost", id, tick)   # emplacement gardé `reconnect_grace_s` (reconnexion : J3)
		_set_absent(slot, true)   # ADR-0015 §10 : immobile ET invulnérable pendant le délai de grâce
		peer_left.emit(slot, "disconnected")
		return
	_forget_slot(slot)
	peer_left.emit(slot, "disconnected")
	_check_all_ready()


func _on_connection_failed() -> void:
	if role == "guest":
		failed.emit("connect_failed")
		_drop_to_menu("connect_failed")


func _on_server_disconnected() -> void:
	if role == "guest":
		_drop_to_menu("host_left")


## Héros de l'emplacement `slot` (chez l'hôte) marqué coupé ou non : invulnérable pendant le délai de grâce.
func _set_absent(slot: int, absent: bool) -> void:
	if not is_instance_valid(match_server):
		return
	var hero: Node = match_server.call("hero_in_slot", slot)
	if hero != null and "net_absent" in hero:
		hero.set("net_absent", absent)


## Libère l'emplacement `slot` avant le départ de la partie (salon, chargement).
func _forget_slot(slot: int) -> void:
	registry.call("release", slot)
	lobby.erase(slot)
	_pending_heroes.erase(slot)
	_receivers.erase(slot)
	_ready_slots.erase(slot)
	_broadcast_lobby()


# --- Salon et démarrage ---------------------------------------------------------------------------

func _lobby_info() -> Dictionary:
	return {"players": lobby_players(), "max": int(config.get("max_players", 4))}


func _broadcast_lobby() -> void:
	lobby_changed.emit()
	if role == "host" and _peer != null and not multiplayer.get_peers().is_empty():
		_rpc_lobby.rpc(_lobby_info())


## Hôte : lance la partie (`mode`, `difficulty`, graine `seed_value`, 0 = tirée par l'hôte) pour le salon actuel.
## Plus personne ne peut se connecter ; chaque invité reçoit ses réglages, charge l'arène et répond « prêt ».
func start_match(mode: String, difficulty: String, seed_value := 0) -> Error:
	if role != "host" or state != State.HOSTING:
		return ERR_UNAVAILABLE
	(multiplayer as SceneMultiplayer).refuse_new_connections = true
	# Un invité accepté mais pas encore entré au salon (admission en cours) ne fera pas partie de cette partie
	for slot: int in registry.call("guest_slots"):
		if not lobby.has(slot):
			_kick(slot, Handshake.CODE_IN_PROGRESS)
	setup = {"seed": seed_value if seed_value != 0 else Rng.random_master_seed(), "mode": mode,
		"difficulty": difficulty, "players": lobby_players()}
	_ready_slots = {}
	_set_state(State.LOADING)
	for slot: int in registry.call("guest_slots"):
		var pid := int(registry.call("peer_of", slot))
		transport.call("configure_connection", _peer, pid, config, true)   # l'invité va se figer en chargeant
		_rpc_setup.rpc_id(pid, setup_for(setup, slot))
	var deadline := Time.get_ticks_msec() + _ready_timeout_ms()
	_ready_hard_deadline_ms = Time.get_ticks_msec() + 2 * _ready_timeout_ms()
	_ready_deadlines = {}
	for slot: int in registry.call("guest_slots"):
		_ready_deadlines[slot] = deadline
	_check_all_ready()
	return OK


## Réglages envoyés à l'invité de l'emplacement `slot` : ceux de la partie, chaque joueur marqué `me` ou non. Pure.
static func setup_for(base: Dictionary, slot: int) -> Dictionary:
	var players: Array = []
	for p: Dictionary in base.get("players", []):
		players.append({"slot": int(p["slot"]), "hero_id": str(p["hero_id"]), "me": int(p["slot"]) == slot})
	return {"seed": int(base.get("seed", 0)), "mode": str(base.get("mode", "")),
		"difficulty": str(base.get("difficulty", "")), "players": players}


## Réglages reçus par l'invité de l'emplacement `my_slot_value`, validés (types, emplacements uniques de 1 à 4, héros
## connus, un seul « moi » et c'est bien lui). Renvoie la version propre, ou {} s'ils sont invalides. Pure.
static func parse_setup(data: Dictionary, my_slot_value: int, max_players := 4) -> Dictionary:
	if not (data.get("seed") is int and data.get("mode") is String and data.get("difficulty") is String
			and data.get("players") is Array):
		return {}
	var players: Array = []
	var seen: Array[int] = []
	var mine := 0
	for p: Variant in data["players"]:
		if not (p is Dictionary and (p as Dictionary).get("slot") is int and (p as Dictionary).get("hero_id") is String):
			return {}
		var slot := int(p["slot"])
		var hero := str(p["hero_id"])
		if slot < 1 or slot > max_players or seen.has(slot) or not Roster.IDS.has(hero):
			return {}
		seen.append(slot)
		var me := bool((p as Dictionary).get("me", false))
		if me:
			mine += 1
			if slot != my_slot_value:
				return {}
		players.append({"slot": slot, "hero_id": hero, "me": me})
	if mine != 1 or players.size() > max_players or str(data["mode"]).is_empty():
		return {}
	return {"seed": int(data["seed"]), "mode": str(data["mode"]), "difficulty": str(data["difficulty"]),
		"players": players}


## Joueurs de MatchSettings pour une partie réseau vue de l'emplacement `local_slot` : héros local = `local_slot`, les
## autres sont pilotés par le réseau (jamais des bots locaux). Pure.
static func match_players(players: Array, local_slot: int) -> Array:
	var out: Array = []
	for p: Dictionary in players:
		out.append({"slot": int(p["slot"]), "hero_id": str(p["hero_id"]), "is_local": int(p["slot"]) == local_slot,
			"bot": false})
	return out


func _apply_settings(players: Array, local_slot: int, mutators: String) -> void:
	var settings := get_tree().root.get_node_or_null("MatchSettings")
	if settings == null:
		return
	settings.set("mode", str(setup["mode"]))
	settings.set("difficulty", str(setup["difficulty"]))
	settings.set("seed", int(setup["seed"]))
	settings.set("mutators", mutators)
	settings.set("resume", {})
	for p: Dictionary in players:
		if int(p["slot"]) == local_slot:
			settings.set("hero", str(p["hero_id"]))
	settings.set("players", match_players(players, local_slot))
	settings.set("team_mode", "coop")


func _check_all_ready() -> void:
	if role != "host" or state != State.LOADING or _host_launched:
		return
	for slot: int in registry.call("guest_slots"):
		if not _ready_slots.has(slot):
			return
	_launch_host_arena()


func _launch_host_arena() -> void:
	_host_launched = true
	var players: Array = []
	for p: Dictionary in setup["players"]:
		if int(p["slot"]) == SlotRegistry.HOST_SLOT or _ready_slots.has(int(p["slot"])):
			players.append(p)
	setup["players"] = players
	_apply_settings(players, SlotRegistry.HOST_SLOT, "auto")
	Rng.begin_match(int(setup["seed"]))   # le relief de l'arène lit la graine à son chargement : le même que chez l'invité
	_expect_arena = true
	_load(ARENA)


func _process(_delta: float) -> void:
	for p: MultiplayerPeer in _retiring:
		if p.get_connection_status() != MultiplayerPeer.CONNECTION_DISCONNECTED:
			p.poll()
	var now := Time.get_ticks_msec()
	_poll_loading(now)
	if role == "host" and state == State.LOADING and not _host_launched:
		var kicked := false
		for slot: int in registry.call("guest_slots"):
			if not _ready_slots.has(slot) and now >= int(_ready_deadlines.get(slot, 0)):
				_kick(slot, "ready_timeout")   # invité muet (ni « prêt » ni signe de vie) : renvoyé au menu
				kicked = true
		if kicked:
			_check_all_ready()
	elif role == "guest" and state == State.JOINING and now >= _deadline_ms:
		failed.emit("connect_timeout")
		_drop_to_menu("connect_timeout")
	elif role == "guest" and state == State.LOADING and now >= _deadline_ms:
		_drop_to_menu("start_timeout")


func _ready_timeout_ms() -> int:
	return int(float(config.get("ready_timeout_s", 20.0)) * 1000.0)


## Renvoie l'invité de `slot` au menu (motif `code`) et libère son emplacement.
func _kick(slot: int, code: String) -> void:
	var pid := int(registry.call("peer_of", slot))
	if pid > 0 and multiplayer.get_peers().has(pid):
		_rpc_closed.rpc_id(pid, code)
	_forget_slot(slot)
	peer_left.emit(slot, code)
	if pid > 0:
		_disconnect_later(_peer, pid)


## Hôte : appelé par le directeur de vagues juste après `MatchServer.start` (arène de l'hôte chargée). Les invités
## reçoivent « go » avec la liste finale des emplacements.
func attach_match(server: Node) -> void:
	if role != "host" or state != State.LOADING or not _host_launched:
		return
	match_server = server
	if not server.is_connected("match_ended", _on_match_ended):
		server.connect("match_ended", _on_match_ended)
	_set_state(State.RUNNING)
	# Un invité parti pendant le chargement de l'arène de l'hôte a déjà son héros : il quitte la partie tout de suite
	# (sinon héros inerte compté dans N, relecture M5)
	var present: Array[int] = registry.call("guest_slots")
	var slots: Array = []
	var kept: Array = []
	for p: Dictionary in setup["players"]:
		var s := int(p["slot"])
		if s == SlotRegistry.HOST_SLOT or present.has(s):
			slots.append(s)
			kept.append(p)
		else:
			server.call("leave", s)
	setup["players"] = kept
	var settings := get_tree().root.get_node_or_null("MatchSettings")
	if settings != null:
		settings.set("players", match_players(kept, SlotRegistry.HOST_SLOT))
	server.set_meta(&"online_match", true)   # écran de fin : « Rejouer » ramène à l'accueil (hud.gd > replay_target)
	for slot: int in registry.call("guest_slots"):
		var pid := int(registry.call("peer_of", slot))
		transport.call("configure_connection", _peer, pid, config, false)   # partie lancée : délais normaux
		_rpc_go.rpc_id(pid, {"slots": slots, "tick": int(server.get("tick"))})
	if bot:
		var mine: Node = server.call("hero_in_slot", SlotRegistry.HOST_SLOT)
		if mine != null:
			BotDriver.attach(mine, server, SlotRegistry.HOST_SLOT)
	match_running.emit()


## Invité : appelé par le directeur de vagues en mode réplique, l'arène et les héros prêts. Répond « prêt » à l'hôte.
func attach_arena(_arena: Node, heroes: Array, local_hero: Node3D) -> void:
	if role != "guest" or state != State.LOADING:
		return
	_heroes = heroes.duplicate()
	_local_hero = local_hero
	_sender = InputChannel.Sender.new()
	_sender.frames_per_packet = int(config.get("input_frames_per_packet", 3))
	if bot:
		_bot_input = ScriptedInput.new()
	if is_instance_valid(local_hero) and local_hero.has_signal("replica_frame"):
		local_hero.connect("replica_frame", _on_local_frame)
	_rpc_ready.rpc_id(1)


func _on_match_ended(_outcome: int, result: String, _reason: String) -> void:
	if role != "host":
		return
	for slot: int in registry.call("guest_slots"):
		var pid := int(registry.call("peer_of", slot))
		if multiplayer.get_peers().has(pid):
			_rpc_ended.rpc_id(pid, result)
	leave()   # la partie réseau est finie : « Rejouer » relance un solo


# --- Boucle à tick fixe ---------------------------------------------------------------------------

func _physics_process(delta: float) -> void:
	if state != State.RUNNING:
		return
	if role == "host":
		_host_tick()
	elif role == "guest":
		_guest_follow(delta)


func _host_tick() -> void:
	if not is_instance_valid(match_server):
		return
	var tick := int(match_server.get("tick"))
	for slot: int in _receivers:
		if bool(registry.call("is_absent", slot)):
			match_server.call("submit_input", slot, InputFrame.make(0, Vector2.ZERO, 0.0, 0))   # coupé : immobile
			continue
		var f: RefCounted = (_receivers[slot] as RefCounted).call("pop")
		if f != null:
			match_server.call("submit_input", slot, f)
	if bool(registry.call("awaiting_rejoin")):   # sinon rien à expirer (aucune liste créée à ce tick)
		for slot: int in registry.call("expire", tick):
			_receivers.erase(slot)
			match_server.call("leave", slot)   # délai de grâce dépassé : parti
			peer_left.emit(slot, "timeout")
	var period := TICKS_PER_SECOND / maxi(int(config.get("snapshot_hz", 20)), 1)
	if period > 0 and tick % period == 0:
		_send_hero_states(tick)


func _send_hero_states(tick: int) -> void:
	var states := HeroStateCodec.collect(match_server.call("heroes"))
	if not multiplayer.get_peers().is_empty():
		_rpc_heroes.rpc(HeroStateCodec.encode(tick, states))
	hero_state_sent.emit(tick, states)


## Invité : chaque héros rejoint en douceur la position que l'hôte lui donne (au-delà de `replica_snap_m`, saut direct).
## Provisoire : l'interpolation entre deux instantanés (E13b, `interp_delay_ms`) la remplacera.
func _guest_follow(delta: float) -> void:
	var follow := 1.0 - exp(-float(config.get("replica_follow_per_s", 15.0)) * delta)
	var snap := float(config.get("replica_snap_m", 3.0))
	for slot: int in _targets:
		var hero := _hero_in_slot(slot)
		if hero == null:
			continue
		var t: Dictionary = _targets[slot]
		var before := hero.global_position
		var gap: Vector3 = (t["pos"] as Vector3) - before
		hero.global_position = t["pos"] if gap.length() > snap else before + gap * follow
		hero.set("velocity", (hero.global_position - before) / maxf(delta, 0.0001))
		var body := hero.get("body") as Node3D
		if body != null:
			body.rotation.y = lerp_angle(body.rotation.y, float(t["yaw"]), follow)


func _hero_in_slot(slot: int) -> Node3D:
	for h: Variant in _heroes:
		if is_instance_valid(h) and int((h as Node).get("slot")) == slot:
			return h as Node3D
	return null


## Trame du héros local (signal `replica_frame`, une par tick) : envoyée à l'hôte (celle du bot si `bot`).
func _on_local_frame(frame: RefCounted) -> void:
	if role != "guest" or state != State.RUNNING or _sender == null:
		return
	var f: RefCounted = _bot_input.call("next_frame") if _bot_input != null else frame
	_rpc_input.rpc_id(1, _sender.call("push", f))


func _apply_hero_state(st: Dictionary) -> void:
	for h: Dictionary in st["heroes"]:
		var slot := int(h["slot"])
		var hero := _hero_in_slot(slot)
		if hero == null:
			continue
		_targets[slot] = {"pos": h["pos"], "yaw": h["yaw"]}
		if hero.has_method("apply_replica_state"):
			hero.call("apply_replica_state", float(h["hp"]), float(h["hp_max"]), bool(h["dead"]))
	hero_state_applied.emit(int(st["tick"]), st["heroes"])


# --- Vérification de l'expéditeur (hôte) ----------------------------------------------------------

## Emplacement VÉRIFIÉ de l'expéditeur du RPC en cours, ou −1 (inconnu ou au-delà de la limite de débit : ignoré et
## compté). `kind` : "input" (net.json > input_packets_per_s_max) ou "reliable" (> reliable_rpcs_per_s_max).
func _verified_slot(kind: String) -> int:
	if role != "host" or registry == null:
		return -1
	var slot := int(registry.call("slot_for_sender", multiplayer.get_remote_sender_id()))
	if slot < 1:
		counters["unknown_sender"] = int(counters["unknown_sender"]) + 1
		return -1
	var now := Time.get_ticks_msec()
	if now - _rate_window_ms >= 1000:
		_rate = {}
		_rate_window_ms = now
	var per_slot: Dictionary = _rate.get(slot, {})
	var n := int(per_slot.get(kind, 0)) + 1
	per_slot[kind] = n
	_rate[slot] = per_slot
	var limit := int(config.get("input_packets_per_s_max", 120)) if kind == "input" \
		else int(config.get("reliable_rpcs_per_s_max", 20))
	if n > limit:
		counters["rate_limited"] = int(counters["rate_limited"]) + 1
		return -1
	return slot


# --- RPC ------------------------------------------------------------------------------------------
# Hôte → invité : « authority » (Godot refuse ces appels venant d'un autre pair que l'hôte).
# Invité → hôte : « any_peer », chacun commence par `_verified_slot` (jamais un emplacement lu dans le message) PUIS
# vérifie l'état de la session (un RPC n'est accepté que dans l'état où il sert : entrées en RUNNING, « prêt » et signes
# de vie en LOADING…). Règle pour tout nouveau RPC. Note : Godot décode les arguments (sans objets) AVANT ce contrôle.

@rpc("authority", "call_remote", "reliable")
func _rpc_lobby(info: Dictionary) -> void:
	if role != "guest" or not (info.get("players") is Array):
		return
	var max_players := int(config.get("max_players", 4))
	var next := {}
	for p: Variant in info["players"]:
		if not (p is Dictionary and (p as Dictionary).get("slot") is int and (p as Dictionary).get("hero_id") is String):
			continue
		var slot := int(p["slot"])
		if slot >= 1 and slot <= max_players and Roster.IDS.has(str(p["hero_id"])) and next.size() < max_players:
			next[slot] = {"hero_id": str(p["hero_id"])}
	lobby = next
	lobby_changed.emit()


@rpc("authority", "call_remote", "reliable")
func _rpc_setup(data: Dictionary) -> void:
	if role != "guest" or state != State.LOBBY:
		return
	var parsed := parse_setup(data, my_slot, int(config.get("max_players", 4)))
	if parsed.is_empty():
		_drop_to_menu("bad_setup")
		return
	setup = parsed
	transport.call("configure_connection", _peer, 1, config, true)   # l'hôte et ce poste vont se figer en chargeant
	_apply_settings(parsed["players"], my_slot, "off")   # l'invité ne tire pas de mutateurs (flux de l'hôte)
	Rng.begin_match(int(parsed["seed"]))   # graine seulement : aucun flux de gameplay n'est tiré ici (ADR-0007)
	_set_state(State.LOADING)
	# Plafond de l'hôte (2 × ready_timeout_s) + le chargement de sa propre arène (1 × ready_timeout_s) : au-delà, « go »
	# ne viendra plus
	_deadline_ms = Time.get_ticks_msec() + 3 * _ready_timeout_ms()
	_expect_arena = true
	_load(ARENA)


@rpc("any_peer", "call_remote", "reliable")
func _rpc_ready() -> void:
	var slot := _verified_slot("reliable")
	if slot < 1 or state != State.LOADING:
		return
	_ready_slots[slot] = true
	_check_all_ready()


## Signe de vie d'un invité qui charge encore l'arène : son délai « prêt » repart de zéro, sans dépasser le plafond
## absolu du démarrage (2 × ready_timeout_s depuis le lancement : relecture sécurité SEC-004).
@rpc("any_peer", "call_remote", "reliable")
func _rpc_loading() -> void:
	var slot := _verified_slot("reliable")
	if slot < 1 or state != State.LOADING or _ready_slots.has(slot) or not _ready_deadlines.has(slot):
		return
	_ready_deadlines[slot] = mini(Time.get_ticks_msec() + _ready_timeout_ms(), _ready_hard_deadline_ms)


@rpc("authority", "call_remote", "reliable")
func _rpc_go(info: Dictionary) -> void:
	if role != "guest" or state != State.LOADING:
		return
	var slots: Array = info.get("slots", []) if info.get("slots") is Array else []
	for h: Variant in _heroes.duplicate():
		if is_instance_valid(h) and not slots.has(int((h as Node).get("slot"))):
			_heroes.erase(h)
			(h as Node).queue_free()   # invité renvoyé avant le départ : son héros n'est pas dans la partie
	transport.call("configure_connection", _peer, 1, config, false)   # partie lancée : délais normaux
	_set_state(State.RUNNING)
	if not _pending_state.is_empty():
		_apply_hero_state(_pending_state)
		_pending_state = {}
	match_running.emit()


@rpc("any_peer", "call_remote", "unreliable_ordered", 2)   # canal 2 = InputChannel.CHANNEL
func _rpc_input(packet: PackedByteArray) -> void:
	var slot := _verified_slot("input")
	if slot < 1 or state != State.RUNNING or not _receivers.has(slot):
		return   # hors partie, aucune trame n'est consommée : rien n'est gardé (relecture SEC-002)
	(_receivers[slot] as RefCounted).call("receive", packet)


@rpc("authority", "call_remote", "unreliable_ordered", 1)   # canal 1 = instantanés
func _rpc_heroes(packet: PackedByteArray) -> void:
	if role != "guest":
		return
	var st := HeroStateCodec.decode(packet)
	if st.is_empty():
		counters["bad_state"] = int(counters["bad_state"]) + 1
		return
	if not HeroStateCodec.is_newer(int(st["tick"]), _last_hero_tick):
		counters["old_state"] = int(counters["old_state"]) + 1
		return
	_last_hero_tick = int(st["tick"])
	if state != State.RUNNING:
		_pending_state = st
		return
	_apply_hero_state(st)


@rpc("any_peer", "call_remote", "reliable")
func _rpc_bye() -> void:
	var slot := _verified_slot("reliable")
	if slot < 1:
		return
	_disconnect_later(_peer, multiplayer.get_remote_sender_id())   # place rendue : la connexion aussi (SEC-007)
	if state == State.RUNNING and is_instance_valid(match_server):
		registry.call("release", slot)
		_receivers.erase(slot)
		match_server.call("abandon", slot)   # même demande que l'abandon local en coop : seul ce joueur quitte
	else:
		_forget_slot(slot)
		_check_all_ready()
	peer_left.emit(slot, "left")


@rpc("authority", "call_remote", "reliable")
func _rpc_closed(code: String) -> void:
	if role == "guest":
		_drop_to_menu(code)


@rpc("authority", "call_remote", "reliable")
func _rpc_ended(result: String) -> void:
	if role == "guest":
		_drop_to_menu("match_over", [result])
