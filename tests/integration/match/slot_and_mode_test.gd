extends GdUnitTestSuite
## Plan multijoueur E02b : emplacements stables, mode d'équipe explicite, héros local.

const PlayerScene := preload("res://src/gameplay/player/player.tscn")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")

var root: Node3D
var server: Node
var _saved_dir := ""
var _saved_profile := {}
var _dir := ""


func before_test() -> void:
	# Profil isolé (comme solo_golden_test.gd) : start() écrit le marqueur de partie en cours dans le dossier du profil
	_saved_dir = ProfileService.dir
	_saved_profile = ProfileService.profile
	_dir = "user://test_slot_mode_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))
	ProfileService.dir = _dir
	ProfileService.profile = ProfileService.new_profile()
	root = Node3D.new()
	add_child(root)
	server = MatchServerScript.new()
	server.name = "MatchServer"
	root.add_child(server)


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(root):
		root.queue_free()
	await get_tree().process_frame
	ProfileService.dir = _saved_dir
	ProfileService.profile = _saved_profile
	for f in DirAccess.get_files_at(_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir))


func _hero(local := true, wanted_slot := 0) -> Node3D:
	var p: Node3D = PlayerScene.instantiate()
	p.set("is_local", local)
	p.set("slot", wanted_slot)
	root.add_child(p)
	return p


func test_slots_follow_registration_and_stay_stable_when_a_hero_leaves() -> void:
	# Arrange
	var a := _hero()
	var b := _hero(false)
	var c := _hero(false)
	await get_tree().physics_frame
	# Act
	for h in [a, b, c]:
		server.register_hero(h)
	# Assert
	assert_array([a.get("slot"), b.get("slot"), c.get("slot")]).is_equal([1, 2, 3])
	# Le héros 2 part : les autres gardent leur emplacement, et l'emplacement 2 est vide
	server.call("heroes").erase(b)
	assert_object(server.hero_in_slot(3)).is_same(c)
	assert_object(server.hero_in_slot(2)).is_null()


func test_hero_keeps_its_wanted_slot_when_free() -> void:
	var a := _hero(true, 3)
	var b := _hero(false, 3)
	await get_tree().physics_frame
	server.register_hero(a)
	server.register_hero(b)
	assert_int(int(a.get("slot"))).is_equal(3)
	assert_int(int(b.get("slot"))).is_equal(1)  # 3 est pris : le plus petit libre


func test_team_mode_decides_solo_not_the_number_of_heroes() -> void:
	var a := _hero()
	await get_tree().physics_frame
	var cfg: Dictionary = GameData.get_domain("arena_waves")
	server.start("complete", cfg, 4242, "coop")
	# Un seul héros inscrit, mais une partie coop : pas de pause du solo
	assert_int(server.call("heroes").size()).is_equal(1)
	assert_bool(server.is_solo()).is_false()
	server.set_paused(true)
	assert_bool(get_tree().paused).is_false()
	server.start("complete", cfg, 4242)
	assert_bool(server.is_solo()).is_true()
	assert_str(server.team_mode).is_equal("solo")


func test_unknown_team_mode_falls_back_to_solo() -> void:
	_hero()
	await get_tree().physics_frame
	server.start("complete", GameData.get_domain("arena_waves"), 4242, "battle_royale")
	assert_str(server.team_mode).is_equal("solo")


func test_local_hero_is_found_even_when_not_first() -> void:
	# Arrange : le premier héros du groupe est distant, le héros local est le second
	var remote := _hero(false)
	var local := _hero(true)
	await get_tree().physics_frame
	# Act
	var found: Node3D = Feedback.local_hero()
	# Assert
	assert_object(found).is_same(local)
	assert_object(found).is_not_same(remote)
