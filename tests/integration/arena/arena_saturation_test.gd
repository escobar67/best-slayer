extends GdUnitTestSuite
## Audit du 2026-12-04, point 14. Partie 1 : la désaturation progressive de la Cour (`arena_look.gd > _process`)
## écrasait le plafond `saturation_cap` de l'étalonnage commun (`arena_grade.json > profiles > day`) ; elle reste bornée
## par ce plafond. Partie 2 : elle passait par `Environment.adjustment_saturation`, donc désaturait aussi les VFX, les
## télégraphes et les codes couleur ; elle passe maintenant par le paramètre global de shader `decor_saturation`, lu par
## les seuls matériaux du décor. L'Environment n'est plus désaturé.

const ArenaGrade := preload("res://src/levels/arena/arena_grade.gd")
const DAY_SCENE := "res://src/levels/arena/arena_jour.tscn"
const NIGHT_SCENE := "res://src/levels/arena/arena.tscn"

var arena: Node3D


func _load(path: String) -> void:
	MatchSettings.mutators = "off"
	arena = (load(path) as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame


func after_test() -> void:
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _env() -> Environment:
	return (arena.get_node("WorldEnvironment") as WorldEnvironment).environment


## Remplace le temps de partie lu par ArenaLook (seul `elapsed` est lu sur le WaveManager).
func _clock(seconds: float) -> Node:
	var s := GDScript.new()
	s.source_code = "extends Node\nvar elapsed := %.1f\n" % seconds
	s.reload()
	var n := Node.new()
	n.set_script(s)
	arena.add_child(n)
	arena.get_node("ArenaLook").set("_waves", n)
	return n


func _decor_sat() -> float:
	return float(arena.get_node("ArenaLook").get("_decor_sat"))


func test_day_court_environment_is_never_desaturated() -> void:
	await _load(DAY_SCENE)
	for t: float in [0.0, 750.0, 1500.0]:
		_clock(t)
		await get_tree().process_frame
		assert_float(_env().adjustment_saturation).is_equal_approx(1.0, 0.0001)


func test_day_court_decor_follows_the_ramp_under_the_cap() -> void:
	await _load(DAY_SCENE)
	var ramp := ArenaGrade.desaturation()
	var p := ArenaGrade.profile("day")
	var cap := float(p["saturation_cap"])
	for t: float in [0.0, 750.0, 1500.0, 3000.0]:
		_clock(t)
		await get_tree().process_frame
		assert_float(_decor_sat()).is_equal_approx(ArenaGrade.saturation_at(t, ramp, p), 0.001)
		assert_float(_decor_sat()).is_less_equal(cap + 0.0001)
	# 25 min : fin de la rampe (données inchangées)
	assert_float(_decor_sat()).is_equal_approx(float(ramp["end"]), 0.001)


func test_night_court_decor_reaches_the_ramp_end_and_environment_stays_saturated() -> void:
	await _load(NIGHT_SCENE)
	var ramp := ArenaGrade.desaturation()
	_clock(0.0)
	await get_tree().process_frame
	assert_float(_decor_sat()).is_equal_approx(float(ramp["start"]), 0.001)
	_clock(1500.0)
	await get_tree().process_frame
	assert_float(_decor_sat()).is_equal_approx(float(ramp["end"]), 0.001)
	assert_float(_env().adjustment_saturation).is_equal_approx(1.0, 0.0001)


func test_video_setting_change_does_not_desaturate_the_environment() -> void:
	await _load(DAY_SCENE)
	_clock(1500.0)
	var look := arena.get_node("ArenaLook")
	look.set("_applied_key", "")   # force la réécriture de l'éclairage, comme un changement de réglage vidéo
	look.call("apply_look")
	await get_tree().process_frame
	await get_tree().process_frame
	assert_float(_env().adjustment_saturation).is_equal_approx(1.0, 0.0001)
	assert_float(_decor_sat()).is_equal_approx(float(ArenaGrade.desaturation()["end"]), 0.001)


func test_leaving_the_court_forgets_the_decor_saturation() -> void:
	await _load(NIGHT_SCENE)
	_clock(1500.0)
	await get_tree().process_frame
	var look := arena.get_node("ArenaLook")
	arena.remove_child(look)   # `_exit_tree` : le hub et les autres arènes repartent en pleine couleur
	assert_float(float(look.get("_decor_sat"))).is_less(0.0)
	look.free()
