extends GdUnitTestSuite
## Préchargement des boss (à-coups à l'arrivée, mesure du 2026-12-04) : la liste à charger en tâche de fond contient
## la scène ET le modèle 3D de chaque boss, sans doublon.

const BossPreload := preload("res://src/gameplay/waves/boss_preload.gd")


func test_paths_scene_then_model_for_each_boss() -> void:
	# Arrange
	var scenes := {"a": "res://a.tscn", "b": "res://b.tscn"}
	var data := {"a": {"model": {"scene": "res://a_rig.glb"}}, "b": {"model": {"scene": "res://b_rig.glb"}}}
	# Act
	var paths := BossPreload.paths(scenes, data)
	# Assert
	assert_array(paths).contains_exactly(["res://a.tscn", "res://a_rig.glb", "res://b.tscn", "res://b_rig.glb"])


func test_paths_boss_without_model_gives_scene_only() -> void:
	var paths := BossPreload.paths({"a": "res://a.tscn"}, {"a": {"hp": 10}, "_meta": "x"})
	assert_array(paths).contains_exactly(["res://a.tscn"])


func test_paths_shared_model_listed_once() -> void:
	var data := {"a": {"model": {"scene": "res://m.glb"}}, "b": {"model": {"scene": "res://m.glb"}}}
	var paths := BossPreload.paths({"a": "res://a.tscn", "b": "res://b.tscn"}, data)
	assert_array(paths).contains_exactly(["res://a.tscn", "res://m.glb", "res://b.tscn"])


func test_model_path_malformed_entries_give_empty() -> void:
	assert_str(BossPreload.model_path("a", {"a": 3})).is_empty()
	assert_str(BossPreload.model_path("a", {"a": {"model": "x"}})).is_empty()
	assert_str(BossPreload.model_path("absent", {})).is_empty()



func test_model_paths_lists_each_declared_model_once() -> void:
	# Arrange : un boss sans modèle, deux qui partagent le même, une entrée de réglage
	var data := {"a": {"model": {"scene": "res://a.glb"}}, "b": {"hp": 3}, "c": {"model": {"scene": "res://a.glb"}},
		"d": {"model": {"scene": "res://d.glb"}}, "stagger": 0.5}
	# Act
	var paths := BossPreload.model_paths(data)
	# Assert
	assert_array(paths).contains_exactly(["res://a.glb", "res://d.glb"])
