extends GdUnitTestSuite
## Intégration : suspension solo entre deux vagues et reprise (GDD Profil & sauvegarde R10 – R12, F4 ;
## CA-08, CA-09, CA-10). La vague suivant la reprise doit être identique à celle d'une partie non suspendue.
## Story : production/epics/profil-et-sauvegarde/story-003-suspension-solo.md

const Arena := preload("res://src/levels/arena/arena.tscn")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")

var arena: Node3D
var server: Node
var director: Node3D
var hero: Node3D


func before_test() -> void:
	MatchSettings.seed = 8593334250505234209   # graine 64 bits : au-delà de la précision d'un flottant JSON
	await _start_arena()


func _start_arena() -> void:
	arena = Arena.instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	server = arena.get_node("MatchServer")
	director = arena.get_node("WaveManager")
	hero = arena.get_node("Player")


func after_test() -> void:
	MatchSettings.seed = 0
	MatchSettings.resume = {}
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	if ProfileService.has_suspend():
		ProfileService.take_suspend(-1, "")


## Place la partie à la pause qui suit la vague `w`, niveau 9 et 4 objets (scénario CA-09).
func _at_break_after(w: int) -> void:
	var items := ItemDB.items_for_hero(ItemDB.data(), str(hero.get("hero_id")))
	for i in 4:
		hero.call("add_item", items[i])
	hero.call("load_state", {"level": 9, "items": []})
	# Les vagues 1..w ont consommé les flux : leurs états (entiers 64 bits) doivent survivre au fichier
	for i in 5 * w:
		Rng.stream("waves").int_range(0, 99)
		Rng.stream("spawns").float01()
	director.current_wave = w
	director._enter(director.Phase.BREAK)


func _next_wave_plan(w: int) -> Array:
	var special: String = director._pick_special(w)
	return [special, director.compose_wave(w, special, 1)]


func test_can_suspend_only_between_waves() -> void:  # CA-08
	director._enter(director.Phase.PREP)
	assert_bool(director.can_suspend()).is_true()
	director.current_wave = 1
	director._enter(director.Phase.WAVE)
	assert_bool(director.can_suspend()).is_false()
	assert_bool(director.suspend()).is_false()
	director._enter(director.Phase.BREAK)
	assert_bool(director.can_suspend()).is_true()


func test_resumed_wave_seven_matches_uninterrupted_match() -> void:  # CA-09
	_at_break_after(6)
	var level: int = hero.get("level")
	var item_count: int = (hero.get("picked_items") as Array).size()
	assert_bool(director.suspend()).is_true()
	var expected := _next_wave_plan(7)   # ce que la partie non suspendue aurait joué
	var saved: Dictionary = ProfileService.take_suspend(GameData.data_version, GameData.content_hash)
	assert_dict(saved).is_not_empty()
	assert_bool(ProfileService.has_suspend()).is_false()
	arena.queue_free()
	await get_tree().process_frame
	MatchSettings.resume = saved
	await _start_arena()
	assert_int(director.current_wave).is_equal(6)
	assert_int(director.phase).is_equal(director.Phase.BREAK)
	assert_int(hero.get("level")).is_equal(level)
	assert_int((hero.get("picked_items") as Array).size()).is_equal(item_count)
	assert_int(server.streak).is_equal(0)   # F4 : série de kills remise à zéro
	assert_array(_next_wave_plan(7)).is_equal(expected)


func test_resumed_match_crash_counts_as_abandon() -> void:  # CA-10
	_at_break_after(2)
	assert_bool(director.suspend()).is_true()
	var saved: Dictionary = ProfileService.take_suspend(GameData.data_version, GameData.content_hash)
	arena.queue_free()
	await get_tree().process_frame
	MatchSettings.resume = saved
	await _start_arena()
	# La partie reprise est de nouveau « en cours » : un plantage maintenant = abandon au relancement
	assert_bool(FileAccess.file_exists(ProfileService.path("match_in_progress.json"))).is_true()
	assert_bool(ProfileService.has_suspend()).is_false()
	var abandoned := int(ProfileService.profile["stats"]["abandoned"])
	ProfileService._check_abandon()
	assert_int(int(ProfileService.profile["stats"]["abandoned"])).is_equal(abandoned + 1)
