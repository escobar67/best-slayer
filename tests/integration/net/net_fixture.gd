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


## Serveur de partie factice de l'hôte : enregistre les trames reçues par emplacement (interface de MatchServer utilisée
## par NetSession : tick, submit_input, heroes, hero_in_slot, is_over, leave, abandon, match_ended).
class FakeServer extends Node:
	signal match_ended(outcome: int, result: String, reason: String)
	var tick := 0
	var inputs := {}
	var hero_list: Array = []
	var left: Array[int] = []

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


## Héros factice (ce que NetSession et le codec des héros lisent ou écrivent).
class FakeHero extends Node3D:
	var slot := 0
	var hero_id := "fantassin"
	var health := 100.0
	var max_health := 100.0
	var _dead := false
	var replica := false
	var net_absent := false
	var velocity := Vector3.ZERO
	var body := Node3D.new()
	var replica_states: Array = []

	func _ready() -> void:
		add_child(body)

	func apply_replica_state(hp: float, hp_max: float, dead: bool) -> void:
		replica_states.append([hp, hp_max, dead])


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
	cfg.merge({"port": PORT, "auth_timeout_s": 0.5, "refusal_linger_ms": 50, "ready_timeout_s": 5.0}, true)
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
	var ms := suite.get_tree().root.get_node("MatchSettings")
	for key: String in _saved:
		ms.set(key, _saved[key])


## Trame d'essai.
static func frame(t: int, move: Vector2, buttons := 0) -> RefCounted:
	return InputFrame.make(t, move, 0.0, buttons)
