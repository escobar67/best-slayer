extends GdUnitTestSuite
## Audit du 2026-12-04, point 14 : la désaturation progressive de la Cour (`arena_look.gd > _process`) réécrivait
## chaque image `adjustment_saturation` avec sa rampe (1,0 au début), écrasant le plafond `saturation_cap` posé par
## l'étalonnage commun (`arena_grade.json > profiles > day`). La saturation appliquée doit rester bornée par ce plafond.

const ArenaGrade := preload("res://src/levels/arena/arena_grade.gd")
const DAY_SCENE := "res://src/levels/arena/arena_jour.tscn"

var arena: Node3D


func before_test() -> void:
	MatchSettings.mutators = "off"
	arena = (load(DAY_SCENE) as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame


func after_test() -> void:
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _env() -> Environment:
	return (arena.get_node("WorldEnvironment") as WorldEnvironment).environment


func test_day_court_saturation_stays_under_the_grade_cap_every_frame() -> void:
	var cap := float(ArenaGrade.profile("day")["saturation_cap"])
	# Plusieurs images : la rampe de `_process` tourne après l'étalonnage et ne doit pas le défaire
	for i in 3:
		await get_tree().process_frame
		assert_float(_env().adjustment_saturation).is_less_equal(cap + 0.0001)


func test_day_court_cap_survives_a_video_setting_change() -> void:
	var cap := float(ArenaGrade.profile("day")["saturation_cap"])
	var look := arena.get_node("ArenaLook")
	look.set("_applied_key", "")   # force la réécriture de l'éclairage, comme un changement de réglage vidéo
	look.call("apply_look")
	await get_tree().process_frame
	await get_tree().process_frame
	assert_float(_env().adjustment_saturation).is_less_equal(cap + 0.0001)
