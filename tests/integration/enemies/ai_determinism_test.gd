extends GdUnitTestSuite
## Couvre : GDD IA ennemie CA-12 (R9) — même graine, mêmes entrées → mêmes décisions ; aucun hasard global dans
## src/gameplay/enemies/. Story ia-006.

const Rng := preload("res://src/core/rng.gd")
const EnemyTestArena := preload("res://tests/integration/enemies/fixtures/enemy_test_arena.gd")

const SEED := 20261110
const TICKS := 240
## Composition fixe : types, positions, Élites (l'Élite sans affixe en reçoit un tiré dans « spawns »)
const ROSTER := [
	["rouillard", Vector3(0, 0, -4), false],
	["rouillard", Vector3(3, 0, -3), false],
	["rouillard", Vector3(-3, 0, -3), true],
	["cracheur", Vector3(0, 0, -10), false],
	["cracheur", Vector3(8, 0, -6), false],
	["bastion", Vector3(-5, 0, 2), false],
	["petard", Vector3(6, 0, 4), false],
]


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


## Joue la composition et renvoie le journal des décisions : changements de phase (ennemi, phase, tick de vie),
## affixes, sens d'orbite, et état final du flux enemy_ai.
func _play(seed_value: int) -> Array:
	Rng.authority_override = 1
	Rng.begin_match(seed_value)
	var arena: Node3D = EnemyTestArena.new()
	add_child(arena)
	await arena.ticks(2)
	var log: Array = []
	var enemies: Array = []
	for i in ROSTER.size():
		var row: Array = ROSTER[i]
		var e: Node3D = arena.spawn(row[0], row[1], row[2], "")
		enemies.append(e)
		log.append(["affix", i, str(e.get("affix"))])
		e.connect("ai_phase_changed", func(p: int, _t: int) -> void: log.append(["phase", i, p, int(e.get("ticks_alive"))]))
	for i in enemies.size():
		if enemies[i].get("_strafe_sign") != null:
			log.append(["strafe", i, float(enemies[i].get("_strafe_sign"))])
	await arena.ticks(TICKS)
	log.append(["enemy_ai_state", Rng.stream("enemy_ai").get_state()])
	arena.queue_free()
	await get_tree().process_frame
	return log


func test_same_seed_same_decisions() -> void:
	var a := await _play(SEED)
	var b := await _play(SEED)
	assert_int(a.size()).is_greater(ROSTER.size() * 2)  # il s'est passé quelque chose
	assert_array(b).is_equal(a)


func test_no_global_randomness_in_enemies_folder() -> void:
	var re := RegEx.create_from_string(
			"\\b(randf|randi|randf_range|randi_range|randomize|shuffle|pick_random)\\s*\\(|RandomNumberGenerator\\.new")
	var offenders: Array[String] = []
	for f in DirAccess.get_files_at("res://src/gameplay/enemies"):
		if not f.ends_with(".gd"):
			continue
		for line in FileAccess.get_file_as_string("res://src/gameplay/enemies/" + f).split("\n"):
			if not line.strip_edges().begins_with("#") and re.search(line) != null:
				offenders.append("%s : %s" % [f, line.strip_edges()])
	assert_array(offenders).is_empty()
