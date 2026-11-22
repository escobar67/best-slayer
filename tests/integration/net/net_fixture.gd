extends RefCounted
## Outils des tests réseau « deux machines dans un seul processus » (plan multijoueur E10b) : chaque machine est une
## branche de scène avec son propre SceneMultiplayer (`SceneTree.set_multiplayer(mp, chemin)`) et sa NetSession au même
## chemin relatif (« NetSession ») : les RPC s'y résolvent comme entre deux PC. Vérifié en Godot 4.7.2 avec ENet et avec
## le transport en mémoire. Les scènes ne changent pas (`scene_loader` note le chemin demandé) ; MatchSettings est
## gardé et rendu.

const NetSession := preload("res://src/net/net_session.gd")
const FakeTransport := preload("res://src/net/fake_transport.gd")
const GameData := preload("res://src/core/game_data.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

## Port des tests (le transport en mémoire ne regarde que le port).
const PORT := 24680
## Billets de retour des machines de test (un par branche), effacés par `cleanup`.
const TICKET_DIR := "user://test_net_tickets"


## Serveur de partie factice de l'hôte : enregistre les trames reçues par emplacement (interface de MatchServer utilisée
## par NetSession : tick, submit_input, heroes, hero_in_slot, is_over, leave, abandon, match_ended).
class FakeServer extends Node:
	signal match_ended(outcome: int, result: String, reason: String)
	signal offer_reserved(slot: int, offer_id: int)
	var tick := 0
	var phase := 1
	var kills := 0
	var offers_by_id := {}
	var choices: Array = []

	func offer_info(offer_id: int) -> Dictionary:
		return offers_by_id.get(offer_id, {})

	func request_offer_choice(slot: int, offer_id: int, index: int) -> Dictionary:
		choices.append([slot, offer_id, index])
		return {"ok": true, "reason": "", "item": {}}

	func refresh_offer(_slot: int, _offer_id: int) -> Array:
		return []

	var streak := 0
	## Héros à terre (forme de MatchServer.downed) et état de chaque emplacement (MatchServer.remote_slot_state).
	var downs: Array = []
	var slot_state := {}
	var rerolls_asked: Array = []
	var forge_buys: Array = []

	func downed() -> Array:
		return downs

	## Niveau et offres en attente par emplacement (forme de MatchServer.team_info).
	var team := {}
	## Mesures de méta finales de chaque emplacement (forme de MatchServer.meta_run).
	var run := {}

	func meta_run(_slot: int) -> Dictionary:
		return run

	func team_info() -> Dictionary:
		return team

	func remote_slot_state(slot: int) -> Dictionary:
		var st: Dictionary = (slot_state.get(slot, {}) as Dictionary).duplicate()
		var h := hero_in_slot(slot)
		if h != null and h.has_method("xp_needed"):
			st.merge({"xp": int(h.get("xp")), "needed": int(h.call("xp_needed")), "level": int(h.get("level"))})
		return st

	## Relance acceptée : cartes remplacées (la dernière carte change d'identifiant).
	func request_reroll(slot: int, offer_id: int) -> Dictionary:
		rerolls_asked.append([slot, offer_id])
		var info: Dictionary = offers_by_id.get(offer_id, {})
		if info.is_empty():
			return {"ok": false, "reason": "unknown_offer", "items": []}
		var items: Array = (info["items"] as Array).duplicate(true)
		items[items.size() - 1] = {"id": "carte_relancee"}
		info["items"] = items
		return {"ok": true, "reason": "", "items": items}

	func buy_at_forge(action: String, slot: int) -> String:
		forge_buys.append([slot, action])
		return ""

	## Écrans d'offre et de forge ouverts chez les joueurs (pause à plusieurs) : [« offer » | « forge », emplacement, ouvert].
	var shown: Array = []
	## Surplus de pause à plusieurs (MatchServer.break_bonus_ticks), envoyé aux invités avec l'état de la partie.
	var break_bonus_ticks := 0

	func set_offer_open(slot: int, on: bool) -> void:
		shown.append(["offer", slot, on])

	func set_forge_open(slot: int, on: bool) -> void:
		shown.append(["forge", slot, on])
	var inputs := {}
	var hero_list: Array = []
	var left: Array[int] = []
	## Mutateurs tirés (MutatorSet) envoyés aux invités avec « go » ; null = aucun.
	var mutators: RefCounted = null

	func _enter_tree() -> void:
		process_physics_priority = -100

	func _physics_process(_delta: float) -> void:
		tick += 1

	func submit_input(slot: int, frame: RefCounted) -> bool:
		if not inputs.has(slot):
			inputs[slot] = []
		(inputs[slot] as Array).append(frame)
		return true

	func heroes() -> Array:
		return hero_list

	func hero_in_slot(slot: int) -> Node:
		for h: Node in hero_list:
			if int(h.get("slot")) == slot:
				return h
		return null

	func is_over() -> bool:
		return false

	func leave(slot: int) -> bool:
		left.append(slot)
		return true

	func abandon(slot: int) -> void:
		left.append(slot)


## Profil factice (gains de méta en réseau, E27) : ce que NetSession et MatchServer appellent ; n'écrit jamais dans le
## vrai profil du joueur.
class FakeProfile extends RefCounted:
	var active := ""
	var begun: Array = []
	var notes: Array = []
	var records: Array = []

	func begin_multi(id: String) -> void:
		active = id
		begun.append(id)

	## Retour après un redémarrage du jeu (billet de retour) : même partie reprise.
	var resumed: Array = []
	var settled := 0

	func resume_multi(id: String) -> void:
		active = id
		resumed.append(id)

	func settle_multi_leftover() -> void:
		settled += 1

	func multi_id() -> String:
		return active

	func multi_active() -> bool:
		return active != ""

	func note_multi_progress(run: Dictionary) -> void:
		if active != "":
			notes.append(run.duplicate())

	func record_multi(result: String, run: Dictionary) -> Dictionary:
		if active == "":
			return {}
		active = ""
		records.append([result, run.duplicate()])
		return {"pm_gained": 7}


## Héros factice (ce que NetSession, HostReplicator et ReplicaWorld lisent ou écrivent).
class FakeHero extends Node3D:
	signal xp_changed(xp: int, needed: int, level: int)
	const XP_NEEDED := 20
	var slot := 0
	var level := 1
	var xp := 0
	var hero_id := "fantassin"
	var health := 100.0
	var max_health := 100.0
	var _dead := false
	var replica := false
	var net_absent := false
	## Héros local prédit (E19) : jamais pour ce héros factice.
	var predicted := false
	var velocity := Vector3.ZERO
	var body := Node3D.new()
	var replica_states: Array = []

	func _ready() -> void:
		add_child(body)

	func apply_replica_state(hp: float, hp_max: float, dead: bool) -> void:
		replica_states.append([hp, hp_max, dead])

	func add_xp(amount: int) -> void:
		xp += amount
		xp_changed.emit(xp, XP_NEEDED, level)

	func xp_needed() -> int:
		return XP_NEEDED

	## État repris par un invité revenu après un redémarrage de son jeu (forme de player.gd > save_state / load_state).
	var items: Array = []
	var loaded_states: Array = []

	func save_state() -> Dictionary:
		return {"health": health, "level": level, "xp": xp, "items": items.duplicate(true), "ult": 0.0}

	func load_state(state: Dictionary) -> void:
		loaded_states.append(state.duplicate(true))


## Ennemi factice de l'hôte (ce que HostReplicator lit) : reconnu par le chemin de sa scène (liste blanche E15).
class FakeEnemy extends Node3D:
	signal died(enemy: Node3D)
	var _fuse_lit := false
	var max_health := 40.0
	var health := 40.0
	var is_dead := false
	var ai_phase := 1
	var is_elite := false
	var affix := ""
	var affix2 := ""
	var health_multiplier := 1.0

	func _init(scene_path := "") -> void:
		scene_file_path = scene_path


## Héros minimal accepté par une VRAIE MatchServer (inscription, offres, inventaire) : sans scène ni simulation.
class OfferHero extends Node3D:
	signal died(hero: Node3D)
	var slot := 0
	var hero_id := "breche"
	var inventory := {}
	var picked: Array = []
	var stat_block: RefCounted = null
	var _dead := false
	var xp := 0
	var level := 1
	var health := 100.0
	var max_health := 100.0

	func add_item(item: Dictionary) -> void:
		var id := str(item.get("id", ""))
		inventory[id] = int(inventory.get(id, 0)) + 1
		picked.append(id)

	func stat(_key: String) -> float:
		return 0.0

	func xp_needed() -> int:
		return 20


## Nœud de physique à la priorité par défaut (comme un héros) : appelle `on_tick` à chaque tick.
class TickProbe extends Node:
	var on_tick: Callable

	func _physics_process(_delta: float) -> void:
		if on_tick.is_valid():
			on_tick.call()


## Boss factice de l'hôte : reconnu comme boss par sa scène (liste blanche E15) ; `act` est appelé dans sa physique,
## comme un vrai boss qui pose marques et accessoires chez son parent pendant `_physics_process`.
class FakeBoss extends Node3D:
	var max_health := 900.0
	var health := 900.0
	var is_dead := false
	var state := 0
	var _attack := ""
	var _windup := 0.8
	var is_elite := false
	var affix := ""
	var affix2 := ""
	var health_multiplier := 1.0
	var act: Callable

	func _init(scene_path := "") -> void:
		scene_file_path = scene_path

	func _physics_process(_delta: float) -> void:
		if act.is_valid():
			var once := act
			act = Callable()
			once.call(self)


## Directeur de vagues factice (hôte : vague lue par HostReplicator ; invité : arène passée à NetSession.attach_arena).
class FakeWaveManager extends Node:
	signal boss_spawned(boss: Node)
	signal wave_started(wave: int, total: int)
	var server: Node
	## Directeurs d'événements (hôte : les vrais ; invité : le miroir).
	var events: Node
	var rift: Node
	var current_wave := 0
	var waves_total := 8
	## Pause en cours (WaveManager.break_status) : hôte, celle qui part ; invité, celle reçue (mirror_break).
	var pause := [-1, 0]
	var mirror_break := [-1, 0]

	func total_waves() -> int:
		return waves_total

	func break_status() -> Array:
		return pause


var suite: Node
var sessions: Array[Node] = []
var branches: Array[Node] = []
## Scènes demandées par chaque session (branche → [chemins]).
var loaded := {}
var _saved := {}


func _init(p_suite: Node) -> void:
	suite = p_suite
	var ms := suite.get_tree().root.get_node("MatchSettings")
	for key in ["mode", "seed", "hero", "difficulty", "mutators", "resume", "players", "team_mode"]:
		_saved[key] = ms.get(key)


## Réglages réseau des tests : net.json, avec des délais courts.
static func config(changes: Dictionary = {}) -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var cfg: Dictionary = (GameData.get_domain("net") as Dictionary).duplicate(true)
	cfg.merge({"port": PORT, "auth_timeout_s": 0.5, "refusal_linger_ms": 50, "ready_timeout_s": 5.0, "upnp_enabled": false},
		true)
	cfg.merge(changes, true)
	return cfg


## Une « machine » : branche `branch_name` avec son SceneMultiplayer et sa NetSession (transport `transport`).
func machine(branch_name: String, transport: RefCounted, cfg: Dictionary) -> Node:
	var b := Node.new()
	b.name = branch_name
	suite.add_child(b)
	suite.get_tree().set_multiplayer(SceneMultiplayer.new(), b.get_path())
	var s: Node = NetSession.new()
	s.name = "NetSession"
	s.set("transport", transport)
	s.set("config", cfg)
	var paths: Array = []
	loaded[branch_name] = paths
	s.set("scene_loader", func(p: String) -> void: paths.append(p))
	s.set("profile_sink", FakeProfile.new())   # jamais le vrai profil du joueur (gains de méta, E27)
	s.set("rejoin_ticket_path", TICKET_DIR.path_join(branch_name + ".json"))   # jamais le vrai billet de retour
	b.add_child(s)
	branches.append(b)
	sessions.append(s)
	return s


## SceneMultiplayer de la branche de la session `s`.
static func mp_of(s: Node) -> SceneMultiplayer:
	return s.multiplayer as SceneMultiplayer


## Attend que `cond` soit vrai (au plus `max_frames` images). Renvoie `cond` à la fin.
func wait_until(cond: Callable, max_frames := 240) -> bool:
	for i in max_frames:
		if bool(cond.call()):
			return true
		await suite.get_tree().process_frame
	return bool(cond.call())


func frames(n: int) -> void:
	for i in n:
		await suite.get_tree().process_frame


## Ferme les sessions, retire les SceneMultiplayer des branches et rend MatchSettings.
func cleanup() -> void:
	for s in sessions:
		if is_instance_valid(s):
			s.call("leave", true)
	for b in branches:
		if is_instance_valid(b):
			suite.get_tree().set_multiplayer(null, b.get_path())
			b.free()
	sessions.clear()
	branches.clear()
	var dir := DirAccess.open(TICKET_DIR)
	if dir != null:
		for f in dir.get_files():
			dir.remove(f)
		DirAccess.remove_absolute(ProjectSettings.globalize_path(TICKET_DIR))
	var ms := suite.get_tree().root.get_node("MatchSettings")
	for key: String in _saved:
		ms.set(key, _saved[key])


## Trame d'essai.
static func frame(t: int, move: Vector2, buttons := 0) -> RefCounted:
	return InputFrame.make(t, move, 0.0, buttons)
