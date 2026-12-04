extends GdUnitTestSuite
## Couvre : plantage de l'invité au chargement (harnais, 2026-11-22 : « Initializing already initialized RID » puis
## signal 11 dans la construction du décor). Sans écran, le rendu factice ne supporte pas des maillages créés dans deux
## fils : aucun chargement en arrière-plan ne doit tourner pendant que l'arène construit son décor (`LoadPolicy`).

const LoadPolicy := preload("res://src/core/load_policy.gd")
const WaveManagerScript := preload("res://src/gameplay/waves/wave_manager.gd")
const BossPreload := preload("res://src/gameplay/waves/boss_preload.gd")
const GameData := preload("res://src/core/game_data.gd")

var arena: Node


func after_test() -> void:
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func test_headless_run_never_loads_in_background() -> void:
	# Arrange / Act / Assert : les tests tournent sans écran
	assert_str(DisplayServer.get_name()).is_equal("headless")
	assert_bool(LoadPolicy.threaded_allowed()).is_false()


func test_arena_does_not_load_boss_scenes_in_background_without_a_screen() -> void:
	# Arrange
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	# Act : l'arène est posée, son décor construit, ses `_ready` et appels différés passés
	add_child(arena)
	await get_tree().process_frame
	await get_tree().process_frame
	# Assert : aucun chargement de boss en arrière-plan n'a été demandé, ni scène ni modèle 3D (les GLB créent des
	# maillages, précisément ce que le rendu factice ne supporte pas dans un autre fil)
	for path: String in BossPreload.paths(WaveManagerScript.BOSSES, GameData.get_domain("bosses")):
		assert_int(ResourceLoader.load_threaded_get_status(path)).is_equal(ResourceLoader.THREAD_LOAD_INVALID_RESOURCE)
