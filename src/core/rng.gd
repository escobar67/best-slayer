extends RefCounted
## Hasard à graine (ADR-0007, GDD Hasard à graine) : une graine maître par partie,
## des flux nommés dont la graine est dérivée par SHA-256.
## `stream` refuse les appels hors serveur (autorité) : un client ne tire jamais de hasard de gameplay.

const GameRng := preload("res://src/core/game_rng.gd")

enum State { UNSEEDED, SEEDED, ENDED }

const PREFIX := "BSRNG1"
const FIXED_STREAMS: Array[String] = ["arena", "waves", "spawns", "enemy_ai", "boss", "mutators", "events", "combat", "rift"]
## `drops` : ressources lâchées par les ennemis (GDD Monnaies & matériaux), séparé de `loot` pour ne pas décaler les offres.
## `merchant` : étal du Marchand Louche propre à chaque joueur en coop (plan multijoueur E06b ; le solo garde `events`).
## `craft` : propositions d'enchantement de chaque joueur (GDD Artisanat d'objets, R3 ; GDD Hasard à graine).
const SLOTTED_STREAMS: Array[String] = ["loot", "loot_reroll", "uniques", "drops", "merchant", "craft"]
const MAX_SLOT := 10

static var _state: State = State.UNSEEDED
static var _master: int = 0
static var _streams := {}
static var _unique_state := {}
## Tests : -1 = automatique (multiplayer.is_server()), 0 = forcer « client », 1 = forcer « serveur »
static var authority_override := -1


## Vrai si ce processus fait autorité sur la simulation (solo : le pair hors ligne est serveur).
static func is_authority() -> bool:
	if authority_override >= 0:
		return authority_override == 1
	var tree := Engine.get_main_loop() as SceneTree
	if tree == null or tree.get_multiplayer() == null:
		return true
	return tree.get_multiplayer().is_server()


## F1 : graine d'un flux. `master` est un motif de 64 bits (peut être négatif en GDScript).
static func derive_stream_seed(master: int, stream_name: String, slot: int = 0) -> int:
	var buffer := PackedByteArray()
	buffer.append_array(PREFIX.to_utf8_buffer())
	var master_bytes := PackedByteArray()
	master_bytes.resize(8)
	master_bytes.encode_s64(0, master)
	buffer.append_array(master_bytes)
	buffer.append_array(stream_name.to_utf8_buffer())
	buffer.append(slot & 0xFF)
	var ctx := HashingContext.new()
	ctx.start(HashingContext.HASH_SHA256)
	ctx.update(buffer)
	return ctx.finish().decode_s64(0)


static func random_master_seed() -> int:
	return Crypto.new().generate_random_bytes(8).decode_s64(0)


static func begin_match(master_seed: int) -> void:
	_master = master_seed
	_streams = {}
	_unique_state = {}
	_state = State.SEEDED


static func end_match() -> void:
	_streams = {}
	_unique_state = {}
	_state = State.ENDED


static func get_state() -> State:
	return _state


static func master_seed() -> int:
	return _master


## Renvoie le flux demandé ("waves", "loot:3"…) ou null avec une erreur explicite.
static func stream(key: String) -> GameRng:
	if not is_authority():
		push_error("Rng.stream(\"%s\") : refusé, ce processus n'est pas le serveur (ADR-0007)" % key)
		return null
	if _state != State.SEEDED:
		push_error("Rng.stream(\"%s\") : aucune partie en cours (état %s)" % [key, State.keys()[_state]])
		return null
	if _streams.has(key):
		return _streams[key]
	var parts := key.split(":")
	var stream_name := parts[0]
	var slot := 0
	if FIXED_STREAMS.has(stream_name) and parts.size() == 1:
		pass
	elif SLOTTED_STREAMS.has(stream_name) and parts.size() == 2 and parts[1].is_valid_int() \
			and int(parts[1]) >= 1 and int(parts[1]) <= MAX_SLOT:
		slot = int(parts[1])
	else:
		push_error("Rng.stream : nom de flux inconnu ou emplacement invalide « %s »" % key)
		return null
	var rng := GameRng.new(derive_stream_seed(_master, stream_name, slot))
	_streams[key] = rng
	return rng


## État de tous les flux créés (suspension, replays).
static func snapshot() -> Dictionary:
	var states := {}
	for key: String in _streams:
		states[key] = (_streams[key] as GameRng).get_state()
	return {"master": _master, "streams": states, "uniques": _unique_state.duplicate(true)}


static func restore(data: Dictionary) -> void:
	begin_match(int(data["master"]))
	for key: String in data["streams"]:
		var rng := stream(key)
		if rng != null:
			rng.set_state(int(data["streams"][key]))
	_unique_state = (data.get("uniques", {}) as Dictionary).duplicate(true)


## Noms et numéro des Uniques, remis à zéro à chaque partie et conservés à la suspension.
static func unique_state(stream_name: String) -> Dictionary:
	if not _unique_state.has(stream_name):
		_unique_state[stream_name] = {"count": 0, "names": {}}
	return _unique_state[stream_name]


## Hasard visuel et sonore : non semé, jamais synchronisé, sans effet sur le gameplay.
static func cosmetic() -> RandomNumberGenerator:
	var rng := RandomNumberGenerator.new()
	rng.randomize()
	return rng
