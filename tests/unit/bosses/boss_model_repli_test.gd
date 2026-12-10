extends GdUnitTestSuite
## Modèles Tripo des boss branchés (2026-12-10, design/art/squelettes-boss-tripo.md) : `BossModel.scene_path` prend
## `model.scene` (nouveau GLB) s'il existe, sinon `model.scene_repli` (ancien GLB riggé), sinon "".

const BossModel := preload("res://src/gameplay/bosses/boss_model.gd")
const GameData := preload("res://src/core/game_data.gd")

const TRIPO := "res://assets/models/bosses/bos_mere_crachat_tripo.glb"
const ANCIEN := "res://assets/models/bosses/bos_mere_crachat_rig.glb"
const ABSENT := "res://assets/models/bosses/absent.glb"


func test_scene_path_prend_le_nouveau_modele_puis_le_repli() -> void:
	assert_str(BossModel.scene_path({"scene": TRIPO, "scene_repli": ANCIEN})).is_equal(TRIPO)
	assert_str(BossModel.scene_path({"scene": ABSENT, "scene_repli": ANCIEN})).is_equal(ANCIEN)
	assert_str(BossModel.scene_path({"scene": ABSENT})).is_equal("")


func test_les_trois_boss_tripo_sont_branches() -> void:
	var all: Dictionary = GameData.get_domain("bosses")
	for id: String in ["mere_crachat", "grand_recycleur", "astrarique"]:
		var cfg: Dictionary = (all[id] as Dictionary)["model"]
		assert_str(BossModel.scene_path(cfg)).is_equal("res://assets/models/bosses/bos_%s_tripo.glb" % id)
	var robot: Dictionary = (all["contremaitre"] as Dictionary)["model"]
	assert_str(BossModel.scene_path(robot)).is_equal("res://assets/models/bosses/bos_contremaitre_robot.glb")
