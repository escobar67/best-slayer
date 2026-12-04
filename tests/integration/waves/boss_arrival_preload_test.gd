extends GdUnitTestSuite
## Arrivée d'un boss (à-coups de 110 à 215 ms, mesure du 2026-12-04) : au moment de l'entrée, le gestionnaire de vagues
## tient le modèle 3D du boss, que `BossModel.scene_for` retrouve alors en cache au lieu de le charger d'un coup.
## Ces tests tournent sans écran : le chargement en tâche de fond y est coupé (`LoadPolicy`), ils vérifient donc la
## tenue des ressources, pas l'absence d'à-coup. Celle-ci se mesure avec rendu : `tools/perf/mesure_arrivee_boss.gd`.

const BossPreload := preload("res://src/gameplay/waves/boss_preload.gd")
const GameData := preload("res://src/core/game_data.gd")
const WaveManager := preload("res://src/gameplay/waves/wave_manager.gd")

var arena: Node
var wm: Node3D


func before_test() -> void:
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager") as Node3D


func after_test() -> void:
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func test_spawn_boss_holds_its_model_in_cache() -> void:
	# Arrange
	var model_path := BossPreload.model_path("contremaitre", GameData.get_domain("bosses"))
	# Act
	wm.call("_spawn_boss", "contremaitre", 1.0, 1.0, 1)
	await get_tree().process_frame
	# Assert : le modèle est tenu par le gestionnaire (il reste en cache pour les boss suivants)
	var held: Dictionary = wm.get("_boss_scenes")
	assert_bool(held.has(model_path)).override_failure_message(str(held.keys())).is_true()
	assert_object(wm.get("boss")).is_not_null()


func test_model_ready_unknown_boss_loads_nothing() -> void:
	# Arrange : un identifiant sans modèle déclaré
	# Act
	wm.call("_boss_model_ready", "inconnu")
	# Assert
	var held: Dictionary = wm.get("_boss_scenes")
	assert_int(held.size()).is_equal(0)


func test_real_data_every_boss_model_is_listed_and_exists() -> void:
	var data := GameData.get_domain("bosses")
	var paths := BossPreload.paths(WaveManager.BOSSES, data)
	for id: String in WaveManager.BOSSES:
		var model := BossPreload.model_path(id, data)
		assert_str(model).override_failure_message(id + " : modèle non déclaré").is_not_empty()
		assert_bool(paths.has(model)).override_failure_message(id).is_true()
		assert_bool(ResourceLoader.exists(model)).override_failure_message(model).is_true()
