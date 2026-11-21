extends RefCounted
## Outils communs des tests « N héros sur un PC » (plan multijoueur E03a-E03c) : réglages de partie à plusieurs héros
## (MatchSettings.players / team_mode) posés et rendus, profil isolé (la partie n'écrit jamais dans user://), attente
## du démarrage de la partie (le directeur de vagues crée les héros puis appelle MatchServer.start une image plus tard).

const ARENA := "res://src/levels/arena/arena.tscn"
const PLAYER_SCENE := "res://src/gameplay/player/player.tscn"
## Graine fixe (tests déterministes) ; mutateurs coupés.
const SEED := 20261121

## Erreurs ignorées : bruit du pilote de rendu factice du mode sans écran (présent aussi dans le test d'or du solo).
const IGNORED_FILE_PREFIX := "servers/rendering/dummy"


## Collecteur d'erreurs du moteur (Logger, Godot 4.5+) : push_error, erreurs de script, erreurs C++ (ex. ajout refusé,
## signal déjà connecté). `OS.add_logger(c)` au début, `OS.remove_logger(c)` à la fin.
class ErrorCatcher extends Logger:
	var errors: Array[String] = []
	var _mutex := Mutex.new()

	func _log_error(function: String, file: String, line: int, code: String, rationale: String,
			_editor_notify: bool, error_type: int, _script_backtraces: Array[ScriptBacktrace]) -> void:
		if error_type == ERROR_TYPE_WARNING or error_type == ERROR_TYPE_SHADER:
			return
		if file.begins_with(IGNORED_FILE_PREFIX):
			return
		_mutex.lock()
		errors.append("%s:%d %s %s %s" % [file, line, function, code, rationale])
		_mutex.unlock()

	func _log_message(_message: String, _error: bool) -> void:
		pass


var _saved_settings := {}
var _saved_dir := ""
var _saved_profile := {}
var _dir := ""


## Entrées de MatchSettings.players : le héros local en `local_slot`, puis `others` entrées (bots si `bots`) dans les
## emplacements libres suivants. Héros des autres : Brèche, Sévère, Demain-9.
static func party(local_slot: int, others: int, bots: bool) -> Array:
	var heroes := ["breche", "severe", "demain_9"]
	var out: Array = [{"slot": local_slot, "hero_id": "fantassin", "is_local": true, "bot": false}]
	var next := 1
	for i in others:
		while next == local_slot:
			next += 1
		out.append({"slot": next, "hero_id": heroes[i % heroes.size()], "is_local": false, "bot": bots})
		next += 1
	return out


## Pose les réglages de la partie (à appeler dans before_test) et isole le profil.
func begin(players: Array, team_mode: String) -> void:
	_saved_dir = ProfileService.dir
	_saved_profile = ProfileService.profile
	_dir = "user://test_coop_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))
	ProfileService.dir = _dir
	ProfileService.profile = ProfileService.new_profile()
	_saved_settings = {"mode": MatchSettings.mode, "seed": MatchSettings.seed, "hero": MatchSettings.hero,
		"difficulty": MatchSettings.difficulty, "mutators": MatchSettings.mutators, "resume": MatchSettings.resume,
		"players": MatchSettings.players, "team_mode": MatchSettings.team_mode}
	MatchSettings.mode = "complete"
	MatchSettings.seed = SEED
	MatchSettings.hero = "fantassin"
	MatchSettings.difficulty = "normal"
	MatchSettings.mutators = "off"
	MatchSettings.resume = {}
	MatchSettings.players = players
	MatchSettings.team_mode = team_mode


## Rend les réglages et le profil (à appeler dans after_test, après la libération de l'arène).
func end() -> void:
	if _dir == "":
		return   # begin() n'a pas été appelé : rien à rendre
	for key: String in _saved_settings:
		MatchSettings.set(key, _saved_settings[key])
	ProfileService.dir = _saved_dir
	ProfileService.profile = _saved_profile
	for f in DirAccess.get_files_at(_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir))
	_dir = ""


## Attend que le serveur ait inscrit `count` héros (au plus `max_frames` images). Renvoie vrai si c'est le cas.
static func wait_heroes(tree: SceneTree, server: Node, count: int, max_frames := 30) -> bool:
	for i in max_frames:
		if (server.call("heroes") as Array).size() >= count:
			return true
		await tree.physics_frame
	return (server.call("heroes") as Array).size() >= count
