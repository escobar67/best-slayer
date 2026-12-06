extends GdUnitTestSuite
## Préchauffage de l'invité (`ReplicaWorld.prewarm`, mesure du 2026-12-06) : le modèle 3D de chaque boss
## (`bos_<id>_rig.glb`, chargé par le `_ready` du boss) reste en mémoire après le préchauffage. Avant, il était libéré
## avec l'instance de préchauffage et rechargé à l'apparition du premier boss : l'invité figeait 320 à 480 ms.

const GameData := preload("res://src/core/game_data.gd")
const ReplicaWorld := preload("res://src/net/replica_world.gd")
const BossPreload := preload("res://src/gameplay/waves/boss_preload.gd")
const Rng := preload("res://src/core/rng.gd")


func before_test() -> void:
	Rng.begin_match(1)   # les scènes montrées tirent leurs flux à `_ready`, comme dans une vraie partie
	Rng.authority_override = 0   # invité : aucune autorité


func after_test() -> void:
	Rng.authority_override = -1


func test_prewarm_keeps_every_boss_model_loaded() -> void:
	# Arrange : une racine de monde vide dans l'arbre
	var root: Node3D = auto_free(Node3D.new())
	get_tree().root.add_child(root)
	var world: RefCounted = ReplicaWorld.new()
	world.set("root", root)
	var models := BossPreload.model_paths(GameData.get_domain("bosses"))
	# Act
	await world.call("prewarm")
	for i in 3:
		await get_tree().process_frame   # les instances de préchauffage sont libérées
	# Assert
	assert_array(models).is_not_empty()
	for path: String in models:
		assert_bool(ResourceLoader.has_cached(path)).override_failure_message("modèle libéré : " + path).is_true()
	root.queue_free()
	world = null
