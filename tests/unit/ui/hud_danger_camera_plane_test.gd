extends GdUnitTestSuite
## Flèches de danger hors écran : un ennemi pile dans le plan de la caméra (profondeur 0) ne doit pas être projeté à
## l'écran — `Camera3D.unproject_position` y émet « p.d == 0 » (erreur moteur vue au hasard dans `coop_bots_test`
## en suite complète, 2026-12-02). Il ne reçoit simplement pas de flèche pour cette image.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const HudDanger := preload("res://src/ui/hud_danger.gd")

var catcher: Fixture.ErrorCatcher


func before_test() -> void:
	catcher = Fixture.ErrorCatcher.new()
	OS.add_logger(catcher)


func after_test() -> void:
	OS.remove_logger(catcher)


func test_enemy_on_the_camera_plane_raises_no_engine_error() -> void:
	# Arrange : caméra active, héros à 4 m devant elle, ennemi exactement à la position de la caméra
	var root3d: Node3D = auto_free(Node3D.new())
	add_child(root3d)
	var cam := Camera3D.new()
	root3d.add_child(cam)
	cam.global_position = Vector3(0.0, 3.0, 8.0)
	cam.make_current()
	var hero := Node3D.new()
	root3d.add_child(hero)
	hero.global_position = Vector3(0.0, 0.0, 4.0)
	var enemy := Node3D.new()
	enemy.add_to_group("enemy")
	root3d.add_child(enemy)
	enemy.global_position = cam.global_position
	var hud: Control = auto_free(HudDanger.new())
	add_child(hud)
	hud.set("_player", hero)
	# Act
	hud.call("_process", 0.016)
	# Assert
	assert_array(catcher.errors).is_empty()
	assert_array(hud.get("_arrows") as Array).is_empty()
