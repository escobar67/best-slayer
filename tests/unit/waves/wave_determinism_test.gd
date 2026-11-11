extends GdUnitTestSuite
## Story vagues-006 — GDD Vagues & apparitions R14 (hasard à graine). CA-13 : même graine → mêmes vagues ;
## aucun appel de hasard global dans src/gameplay/waves/.

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const WaveScript := preload("res://src/gameplay/waves/wave_manager.gd")
const SpawnPlacer := preload("res://src/gameplay/waves/spawn_placer.gd")

const SEED := 314159
const WAVES := 10
const GROUPS_PER_WAVE := 6
const HEROES := [Vector3(0.0, 0.0, 0.0), Vector3(6.0, 0.0, 2.0)]
const WAVES_DIR := "res://src/gameplay/waves"


func _floor(_p: Vector3) -> bool:
	return true


## Joue 10 vagues hors scène : type de vague, file (Élites et affixes compris), positions des groupes.
func _play() -> Array:
	var director: Node3D = auto_free(WaveScript.new())
	var cfg: Dictionary = GameData.get_domain("arena_waves")
	director.set("cfg", cfg)
	director.set("enemy_cfg", GameData.get_domain("enemies"))
	Rng.begin_match(SEED)
	var log: Array = []
	for w in range(1, WAVES + 1):
		var special: String = director.call("_pick_special", w)
		var queue: Array = director.call("compose_wave", w, special, HEROES.size())
		var spots: Array = []
		for g in GROUPS_PER_WAVE:
			spots.append(SpawnPlacer.pick(HEROES[g % HEROES.size()], HEROES, [], cfg, Rng.stream("spawns"), _floor))
		log.append({"wave": w, "special": special, "queue": queue, "spots": spots})
	return log


func test_same_seed_same_inputs_same_ten_waves() -> void:
	var first := _play()
	var second := _play()
	assert_int(first.size()).is_equal(WAVES)
	assert_array(second).is_equal(first)


func test_waves_folder_has_no_global_randomness() -> void:
	var re := RegEx.create_from_string("\\b(randf|randi|randf_range|randi_range|randomize|shuffle|pick_random)\\s*\\(|RandomNumberGenerator\\.new")
	var offenders: Array = []
	for f in DirAccess.get_files_at(WAVES_DIR):
		if not f.ends_with(".gd"):
			continue
		var lines := FileAccess.get_file_as_string(WAVES_DIR + "/" + f).split("\n")
		for i in lines.size():
			if not lines[i].strip_edges().begins_with("#") and re.search(lines[i]) != null:
				offenders.append("%s:%d" % [f, i + 1])
	assert_array(offenders).is_empty()
