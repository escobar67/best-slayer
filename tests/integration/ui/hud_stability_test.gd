extends GdUnitTestSuite
## Couvre : audit AAA 2026-12-09, constat 26 (stabilité) : erreurs moteur relevées dans le journal de la suite complète
## et qui touchent la partie, pas seulement les tests.
## - hud_extra.gd : un boss libéré juste après sa mort (fin de partie, changement de scène) faisait échouer l'appel
##   différé « _boss_died » (« Cannot convert argument 2 from Object to Object ») : la carte de mort n'était jamais traitée.
## - hud_gates.gd : une porte de vague dans le plan de la caméra faisait lever « Condition p.d == 0 » à unproject_position.

var arena: Node
var wm: Node


func before_test() -> void:
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager")


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _find(script_path: String) -> Node:
	var script := load(script_path)
	for n in arena.find_children("*", "", true, false):
		if n.get_script() == script:
			return n
	return null


func test_boss_freed_right_after_dying_still_gets_its_death_card() -> void:
	# Arrange
	wm.set("_boss_is_final", false)
	wm.call("_spawn_boss", "grand_recycleur", 1.0, 1.0, 1)
	await get_tree().physics_frame
	await get_tree().process_frame
	var boss := wm.get("boss") as Node3D
	assert_object(boss).is_not_null()
	var show := _find("res://src/ui/hud_extra.gd").get("_boss_show") as Node
	# Act : le boss meurt puis disparaît avant la fin de la frame
	boss.call("_die", true)
	boss.free()
	await get_tree().process_frame
	await get_tree().process_frame
	# Assert : l'appel différé a bien eu lieu, sans le boss
	assert_str(str(show.get("last_card"))).is_equal("death")


func test_gate_in_the_camera_plane_gets_an_edge_arrow() -> void:
	# Arrange : une porte dont le milieu (2 m au-dessus de son pied) tombe pile sur la caméra
	var cam := arena.get_viewport().get_camera_3d()
	assert_object(cam).is_not_null()
	var script := GDScript.new()
	script.source_code = "extends Node3D\nvar color := Color.WHITE\nvar announcing := false\n"
	script.reload()
	var gate := Node3D.new()
	gate.set_script(script)
	gate.add_to_group(&"wave_gate")
	arena.add_child(gate)
	gate.global_position = cam.global_position - Vector3.UP * 2.0
	var gates := _find("res://src/ui/hud_gates.gd")
	# Act
	gates.call("_process", 0.0)
	# Assert : traitée comme hors écran, avec son repère au bord. L'erreur moteur elle-même n'est pas capturable par
	# GdUnit4 : avant le correctif, ce cas écrit « Condition "p.d == 0" » dans reports/test-log.txt (vérifié à la main).
	assert_int((gates.get("_arrows") as Array).size()).is_greater_equal(1)
	gate.free()
