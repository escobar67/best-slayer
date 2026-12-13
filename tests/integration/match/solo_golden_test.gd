extends GdUnitTestSuite
## Test d'or du solo (plan multijoueur, étape E00 : `design/multijoueur/plan-de-realisation.md`).
## Une partie solo à graine fixe, mutateurs coupés, Fantassin piloté par le bot déterministe `scripted_input.gd`,
## jouée dans la vraie scène d'arène pendant SIM_TICKS ticks ; son résultat est comparé à une référence enregistrée.
## Il prouve que le DÉROULÉ d'une partie solo reste identique pendant les refontes de J0/J1 (MatchServer.start,
## submit_input, N héros…), ce que les tests unitaires ne prouvent pas.
##
## Compare : MatchServer.snapshot() (tick, kills, réapparitions, relances, forge et portefeuille, run_stats, mutateurs),
## éliminations, dégâts infligés, vague et phase, offres tirées (ids des objets, carte prise), niveau, XP, PV,
## inventaire et position finale du héros au centimètre, ennemis vivants.
##
## Mettre à jour la référence (écart VOULU uniquement, commit séparé qui dit pourquoi) :
##   BS_UPDATE_GOLDEN=1 godot --headless -s -d --remote-debug tcp://127.0.0.1:0 \
##     res://addons/gdUnit4/bin/GdUnitCmdTool.gd -a res://tests/integration/match --ignoreHeadlessMode
##   (Windows PowerShell : $env:BS_UPDATE_GOLDEN = "1" ; puis la commande de tests/README.md ; puis
##    Remove-Item Env:BS_UPDATE_GOLDEN)
##
## Une référence PAR SYSTÈME (fixtures/solo_golden_fantassin.<os>.json, d'après OS.get_name()) : la physique (Jolt) et
## les calculs flottants ne sont pas garantis identiques au bit près entre Linux et Windows ; une position qui diffère
## d'un millimètre change ensuite les contacts, les coups et toute la partie. Chaque système compare donc à sa propre
## référence. Si celle du système courant manque, le test ne compare pas : il affiche un avertissement et passe (les
## vérifications de base restent faites), pour ne pas casser la suite sur un poste qui ne l'a pas encore enregistrée.
##
## Durée : la simulation avance au rythme réel du moteur (60 ticks/s) : SIM_TICKS = 60 s simulées ≈ 60 s de test.
## On n'accélère pas : Engine.time_scale et physics_ticks_per_second changeraient le pas (1/60 s) de la simulation.

const Rng := preload("res://src/core/rng.gd")
const ScriptedInput := preload("res://src/gameplay/player/scripted_input.gd")
const ARENA := "res://src/levels/arena/arena.tscn"
const FIXTURE_DIR := "res://tests/integration/match/fixtures"
const FIXTURE_PREFIX := "solo_golden_fantassin"
const UPDATE_ENV := "BS_UPDATE_GOLDEN"
## Graine fixe de la partie (n'importe quelle valeur non nulle ; 0 = graine aléatoire).
const SEED := 20261121
const HERO := "fantassin"
## Ticks simulés (60 par seconde).
const SIM_TICKS := 3600
## Ticks d'affilée en pause sans écran d'amélioration ouvert avant d'abandonner (pause inattendue).
const STUCK_PAUSE_LIMIT := 120

var arena: Node
var server: Node
var director: Node
var hero: Node3D
var levelup: Node
var bot: RefCounted
var offers: Array = []
var _stuck_paused := 0
var _stuck := false
var _done := false
var _saved_settings := {}
var _saved_dir := ""
var _saved_profile := {}
var _dir := ""


func before_test() -> void:
	Settings.gameplay["offer_reserve"] = true   # la référence a été enregistrée avec la réserve de niveaux (réglage par défaut)
	# Profil isolé (comme end_screen_test.gd) : la fin de partie ou la méta-progression n'écrivent jamais dans user://
	_saved_dir = ProfileService.dir
	_saved_profile = ProfileService.profile
	_dir = "user://test_solo_golden_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))
	ProfileService.dir = _dir
	ProfileService.profile = ProfileService.new_profile()
	_saved_settings = {"mode": MatchSettings.mode, "seed": MatchSettings.seed, "hero": MatchSettings.hero,
		"difficulty": MatchSettings.difficulty, "mutators": MatchSettings.mutators, "resume": MatchSettings.resume}
	MatchSettings.mode = "complete"
	MatchSettings.seed = SEED
	MatchSettings.hero = HERO
	MatchSettings.difficulty = "normal"
	MatchSettings.mutators = "off"
	MatchSettings.resume = {}
	offers = []
	_stuck_paused = 0
	_stuck = false
	_done = false
	bot = ScriptedInput.new()
	# Démarrage toujours au même endroit de la boucle (début d'une image) : la partie commence au tick suivant
	await get_tree().process_frame
	arena = (load(ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	director = arena.get_node("WaveManager")
	hero = arena.get_node("Player") as Node3D
	levelup = arena.get_node("LevelUpUI")
	# `physics_frame` est émis au début de chaque tick, avant les `_physics_process` : la trame arrive à temps
	get_tree().physics_frame.connect(_on_tick)


func after_test() -> void:
	if get_tree().physics_frame.is_connected(_on_tick):
		get_tree().physics_frame.disconnect(_on_tick)
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	for key: String in _saved_settings:
		MatchSettings.set(key, _saved_settings[key])
	ProfileService.dir = _saved_dir
	ProfileService.profile = _saved_profile
	for f in DirAccess.get_files_at(_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir))


## Début de chaque tick : choix de carte si l'écran d'amélioration a mis la partie en pause, arrêt à SIM_TICKS,
## puis une trame du bot pour le héros.
func _on_tick() -> void:
	if _done or _stuck or not is_instance_valid(server):
		return
	if bool(levelup.get("_open")):
		_pick_first_card()
	if int(server.get("tick")) >= SIM_TICKS or bool(server.call("is_over")):
		_done = true
		get_tree().paused = true   # fige la simulation à ce tick exact pour la lecture du résultat
		return
	if get_tree().paused:
		_stuck_paused += 1
		_stuck = _stuck_paused > STUCK_PAUSE_LIMIT
		return
	_stuck_paused = 0
	if (hero.get("_frame_queue") as Array).is_empty():
		bot.feed(hero)


## Le bot prend toujours la première carte (choix déterministe), par le même chemin que le clic du joueur.
func _pick_first_card() -> void:
	var current: Dictionary = (levelup.get("model") as RefCounted).get("current")
	var offer_id := int(current.get("id", -1))
	var ids: Array = []
	for item: Dictionary in server.get("offers").call("items", offer_id):
		ids.append(str(item.get("id", "")))
	offers.append({"tick": int(server.get("tick")), "id": offer_id,
		"boss": bool(server.get("offers").call("is_boss", offer_id)), "items": ids,
		"picked": ids[0] if not ids.is_empty() else ""})
	levelup.set("_is_unlocked", true)   # le verrou anti-clic est en temps réel : levé, comme dans wave_transition_test
	levelup.call("_pick", 0)


func _result() -> Dictionary:
	var pos := hero.global_position
	var inventory: Array = (hero.get("inventory") as Dictionary).keys()
	inventory.sort()
	var enemies := 0
	for e in get_tree().get_nodes_in_group("enemy"):
		if arena.is_ancestor_of(e):
			enemies += 1
	return {
		"seed": SEED, "hero": HERO, "sim_ticks": SIM_TICKS,
		"snapshot": server.call("snapshot"),
		"kills": int(server.get("kills")),
		"damage_dealt": int(server.get("damage_dealt")),
		"result": str(server.get("result")),
		"phase": int(server.get("phase")),
		"wave": int(director.get("current_wave")),
		"offers": offers,
		"level": int(hero.get("level")),
		"xp": int(hero.get("xp")),
		"health_x100": roundi(float(hero.get("health")) * 100.0),
		"position_cm": [roundi(pos.x * 100.0), roundi(pos.y * 100.0), roundi(pos.z * 100.0)],
		"inventory": inventory,
		"enemies_alive": enemies,
	}


## Passage par JSON : la référence relue et le résultat calculé ont alors les mêmes types (entiers lus en flottants).
static func _normalized(data: Dictionary) -> Dictionary:
	return JSON.parse_string(JSON.stringify(data, "", true)) as Dictionary


static func fixture_path() -> String:
	return "%s/%s.%s.json" % [FIXTURE_DIR, FIXTURE_PREFIX, OS.get_name().to_lower()]


## Liste lisible des écarts clé par clé (premier niveau, et une ligne par sous-clé du snapshot).
static func _differences(expected: Dictionary, actual: Dictionary) -> Array[String]:
	var out: Array[String] = []
	var keys: Array = expected.keys()
	for k: Variant in actual.keys():
		if not keys.has(k):
			keys.append(k)
	keys.sort()
	for k: Variant in keys:
		var e: Variant = expected.get(k)
		var a: Variant = actual.get(k)
		if e == a:
			continue
		if e is Dictionary and a is Dictionary:
			for line in _differences(e, a):
				out.append("%s.%s" % [k, line])
		else:
			out.append("%s : attendu %s, obtenu %s" % [k, JSON.stringify(e), JSON.stringify(a)])
	return out


func test_scripted_solo_match_matches_golden_reference() -> void:
	# Arrange : partie lancée dans before_test (graine SEED, mutateurs « off », Fantassin, bot scripté)
	var started := Time.get_ticks_msec()

	# Act : la simulation tourne jusqu'à SIM_TICKS (ou fin de partie)
	while not _done and not _stuck:
		await get_tree().physics_frame
	var raw := _result()
	var actual := _normalized(raw)
	print("Test d'or du solo : %d ticks simulés en %.1f s réelles" % [int(server.get("tick")),
		(Time.get_ticks_msec() - started) / 1000.0])

	# Assert : la partie a vraiment eu lieu (vrai sur tous les systèmes, avec ou sans référence)
	assert_bool(_stuck).override_failure_message("Partie restée en pause sans écran d'amélioration ouvert").is_false()
	assert_int(int(actual["snapshot"]["tick"])).is_equal(SIM_TICKS)
	assert_int(int(actual["kills"])).override_failure_message("Le bot n'a rien éliminé : scénario vide").is_greater(0)
	assert_array(actual["offers"]).override_failure_message("Aucune offre tirée : scénario trop court").is_not_empty()

	var path := fixture_path()
	if OS.get_environment(UPDATE_ENV) == "1":
		DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(FIXTURE_DIR))
		var file := FileAccess.open(path, FileAccess.WRITE)
		assert_object(file).override_failure_message("Écriture impossible : %s" % path).is_not_null()
		file.store_string(JSON.stringify(raw, "\t", true) + "\n")
		file.close()
		print("Test d'or du solo : référence réécrite (%s=1) → %s" % [UPDATE_ENV, path])
		return
	if not FileAccess.file_exists(path):
		push_warning(("Test d'or du solo : référence absente pour %s (%s) : lancer une fois avec %s=1 puis committer "
			+ "le fichier. Aucune comparaison faite.") % [OS.get_name(), path, UPDATE_ENV])
		return
	var expected := JSON.parse_string(FileAccess.get_file_as_string(path)) as Dictionary
	var diff := _differences(expected, actual)
	assert_array(diff).override_failure_message(("Le déroulé de la partie solo a changé (%s) :\n  %s\n"
		+ "Écart voulu ? relancer avec %s=1 et committer la référence à part.")
		% [path, "\n  ".join(diff), UPDATE_ENV]).is_empty()
