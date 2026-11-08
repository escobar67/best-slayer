# Story 1-3 : compatibilité des versions (CA-06, partie logique)
extends GdUnitTestSuite

const GameData := preload("res://src/core/game_data.gd")


func before_test() -> void:
	GameData.reset()
	GameData.load_all()


func after_test() -> void:
	GameData.reset()


func test_same_version_and_hash_is_compatible() -> void:
	var r := GameData.is_compatible(GameData.data_version, GameData.content_hash)
	assert_bool(r["ok"]).is_true()


func test_different_version_is_refused_with_reason() -> void:
	var r := GameData.is_compatible(GameData.data_version + 1, GameData.content_hash)
	assert_bool(r["ok"]).is_false()
	assert_str(r["reason"]).contains("data_version")


func test_different_hash_is_refused_with_reason() -> void:
	var r := GameData.is_compatible(GameData.data_version, "0000")
	assert_bool(r["ok"]).is_false()
	assert_str(r["reason"]).contains("content_hash")


func test_empty_hash_is_refused() -> void:
	var r := GameData.is_compatible(GameData.data_version, "")
	assert_bool(r["ok"]).is_false()
