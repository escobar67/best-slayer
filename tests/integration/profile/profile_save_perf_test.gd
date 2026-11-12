extends GdUnitTestSuite
## Couvre : GDD Profil & sauvegarde CA-14 — une écriture de profil < 50 ms et jamais pendant une vague active ;
## l'indicateur de sauvegarde (autoload SaveIndicator) réagit à l'écriture.
## Story : production/epics/profil-et-sauvegarde/story-004-settings-et-icone-de-sauvegarde.md

const Arena := preload("res://src/levels/arena/arena.tscn")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rng := preload("res://src/core/rng.gd")

var arena: Node3D


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func test_full_profile_save_under_50ms() -> void:
	var t := Time.get_ticks_usec()
	assert_bool(ProfileService.save("perf")).is_true()
	assert_int(Time.get_ticks_usec() - t).is_less(50000)


func test_no_profile_write_during_active_wave() -> void:
	arena = Arena.instantiate()
	add_child(arena)
	await get_tree().physics_frame
	var director: Node3D = arena.get_node("WaveManager")
	var hero: Node3D = arena.get_node("Player")
	var writes: Array = []
	var on_saved := func(r: String) -> void: writes.append(r)
	ProfileService.saved.connect(on_saved)
	director.current_wave = 1
	director._enter(director.Phase.WAVE)
	director._spawn_enemy({"type": "tank", "elite": false, "affix": ""}, Vector3(6, 0, 6))
	var enemy := director.get_child(director.get_child_count() - 1) as Node3D
	for i in 30:
		if is_instance_valid(enemy):
			Combat.hit(enemy, 1.0, hero.global_position, 0.0, {"team": "hero", "source": hero})
		await get_tree().physics_frame
	ProfileService.saved.disconnect(on_saved)
	assert_array(writes).is_empty()


func test_save_indicator_shows_icon_after_write() -> void:
	var indicator: Node = get_tree().root.get_node("SaveIndicator")
	ProfileService.save("test")
	assert_bool(bool(indicator.get("model").call("icon_visible"))).is_true()
