extends GdUnitTestSuite
## Couvre : GDD Méta-progression UI Requirements, Game Feel (récompense à la fin de partie), Core Rule 4 ;
## décision « unlock_all_heroes » : clé à true = 4 héros jouables, clé à false = Vestiaire verrouillé avec le défi.
## Story : production/epics/meta-progression/story-004-ecran-de-fin-hub-vestiaire.md

const GameData := preload("res://src/core/game_data.gd")
const M := preload("res://src/core/meta_model.gd")
const L := preload("res://src/core/launch_model.gd")
const Rng := preload("res://src/core/rng.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")

var _saved_hero := ""
var _saved_dir := ""
var _saved_profile := {}
var _dir := ""


## Le profil réel n'est jamais écrit : dossier de test injecté dans l'autoload.
func before_test() -> void:
	_saved_hero = MatchSettings.hero
	_saved_dir = ProfileService.dir
	_saved_profile = ProfileService.profile
	_dir = "user://test_meta_ui_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))
	ProfileService.dir = _dir
	ProfileService.profile = ProfileService.new_profile()
	MatchSettings.hero = "fantassin"


func after_test() -> void:
	Rng.authority_override = -1
	Engine.time_scale = 1.0
	get_tree().paused = false
	MatchSettings.hero = _saved_hero
	ProfileService.dir = _saved_dir
	ProfileService.profile = _saved_profile
	for f in DirAccess.get_files_at(_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir))


func _hub() -> Node:
	var hub: Node = auto_free((load("res://src/levels/hub/hub.tscn") as PackedScene).instantiate())
	add_child(hub)
	return hub


## Entrées du Vestiaire calculées comme le hub, avec une configuration `cfg` (clé du verrou choisie par le test).
func _entries(cfg: Dictionary) -> Array[Dictionary]:
	var heroes := {}
	for id: String in Roster.IDS:
		heroes[id] = M.with_hero_lock(Roster.data(id), id, ProfileService.profile.get("unlocks", []), cfg)
	return L.locker_entries(heroes, func(id: String) -> bool:
		return L.hero_available(heroes[id], ProfileService.is_unlocked(id)))


func _cfg(unlock_all: bool) -> Dictionary:
	var cfg: Dictionary = GameData.get_domain("meta").duplicate(true)
	cfg["unlock_all_heroes"] = unlock_all
	return cfg


func test_shipped_key_keeps_every_hero_playable_in_the_hub() -> void:
	assert_bool(bool(GameData.get_domain("meta")["unlock_all_heroes"])).is_true()   # réglage livré, documenté
	var hub := _hub()
	await await_idle_frame()
	for e: Dictionary in hub.call("locker_entries"):
		assert_bool(bool(e["unlocked"])).override_failure_message("héros verrouillé : " + str(e["id"])).is_true()
	assert_str(str(hub.call("choose_hero", "severe"))).is_equal("severe")


func test_key_off_locks_heroes_and_shows_their_challenge() -> void:
	var by_id := {}
	for e in _entries(_cfg(false)):
		by_id[e["id"]] = e
	assert_bool(bool(by_id["fantassin"]["unlocked"])).is_true()
	for id: String in ["breche", "severe", "demain_9"]:
		assert_bool(bool(by_id[id]["unlocked"])).is_false()
		assert_str(str(by_id[id]["condition"])).is_equal(M.hero_challenge_label(id, _cfg(false)))
		assert_str(str(by_id[id]["condition"])).is_not_empty()
	assert_str(L.pick_hero(_entries(_cfg(false)), "severe", "fantassin")).is_equal("fantassin")
	assert_str(M.allowed_hero("severe", ProfileService.profile["unlocks"], _cfg(false))).is_equal("fantassin")


func test_key_off_unlocked_hero_becomes_playable_after_its_challenge() -> void:
	ProfileService.begin_match(3, "arena_solo_complete", "fantassin")
	ProfileService.record_match("lost", 200.0, 10, 2, 3, "fantassin", 0, {"wave": 2, "bosses_killed": 0})   # Brèche : terminer une partie
	var by_id := {}
	for e in _entries(_cfg(false)):
		by_id[e["id"]] = e
	assert_bool(bool(by_id["breche"]["unlocked"])).is_true()
	assert_bool(bool(by_id["severe"]["unlocked"])).is_false()


func test_records_panel_shows_mastery_and_title_can_be_equipped() -> void:
	ProfileService.profile["titles"] = ["title_recrue"]
	ProfileService.profile["meta"]["pm"] = 150
	var hub := _hub()
	await await_idle_frame()
	var row: Node = hub.find_child("MetaSummaryRow", true, false)
	assert_str((row.get_node("Rank") as Label).text).contains("Rang de maîtrise 1")
	(row.get_node("Open") as Button).pressed.emit()   # Tableau des records → panneau Maîtrise
	assert_str(str(hub.get("_open_panel"))).is_equal("mastery")
	var section: Node = hub.find_child("MetaHubSection", true, false)
	assert_object(section).is_not_null()
	assert_str((section.get("rank_label") as Label).text).contains("Rang de maîtrise 1")
	assert_int((section.get("objectives_label") as Label).text.split("\n").size()).is_equal(3)
	(section.get("title_button") as Button).pressed.emit()
	assert_str(str(ProfileService.profile["meta"]["title"])).is_equal("title_recrue")
	assert_str((section.get("title_label") as Label).text).contains("Recrue de la Cour")


func test_title_not_owned_cannot_be_equipped() -> void:
	ProfileService.equip_title("title_astre_mort")
	assert_str(str(ProfileService.profile["meta"]["title"])).is_empty()


func test_end_screen_shows_pm_rank_and_unlock_banner_only_at_match_end() -> void:
	var arena: Node = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	var wm: Node = arena.get_node("WaveManager")
	var hud: Node = arena.get_node("HUD")
	assert_object(hud.get("end_screen")).is_null()   # rien pendant le combat
	var server: Node = wm.get("server")
	server.run_stats.note_wave(6)
	server.call("win")
	await get_tree().process_frame
	var screen: Control = hud.get("end_screen")
	var panel: Control = screen.get("meta_panel")
	assert_bool(panel.visible).is_true()
	# Écran refait le 2026-12-10 : le gain s'écrit en grand (« +30 »), le titre de section dit « Maîtrise »
	assert_str((panel.get("headline_label") as Label).text).starts_with("+")
	assert_str((panel.get("lines_label") as Label).text).contains("◆ ")
	assert_str((panel.get("banner_label") as Label).text).contains("Débloqué : ")
	assert_str((panel.get("banner_label") as Label).text).contains("Brèche")
	assert_str((panel.get("rank_label") as Label).text).contains("Rang")
	arena.queue_free()
	await get_tree().process_frame
