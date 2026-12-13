extends GdUnitTestSuite
## Chaîne du Contremaître mort (chaine_au_sol.gd) : elle tombe, se couche sur le sol sans le traverser, garde la
## longueur de ses maillons (retour de Juan David, 2026-12-11 : « la chaîne passe à travers le sol »).

const ChaineAuSol := preload("res://src/vfx/chaine_au_sol.gd")
const GameData := preload("res://src/core/game_data.gd")


func _hanging_rope(cfg: Dictionary) -> SkeletonModifier3D:
	var rope: SkeletonModifier3D = auto_free(ChaineAuSol.new())
	rope.set("ground_y", 0.0)
	var pts := PackedVector3Array()
	for i in 6:   # chaîne qui pend en biais d'un poing à 2,6 m, le crochet juste au-dessus du sol
		pts.append(Vector3(0.1 * i, 2.6 - 0.49 * i, 0.0))
	rope.call("start_from", pts, cfg)
	return rope


func test_a_hanging_chain_ends_lying_on_the_floor_not_through_it() -> void:
	var cfg: Dictionary = GameData.get_domain("bosses")["contremaitre"]["model"]["shatter"]["chain_ground"]
	var rope := _hanging_rope(cfg)
	for i in 240:   # 4 s à 60 i/s, le poing descend au sol avec le corps
		rope.call("step", Vector3(0.0, maxf(2.6 - i * 0.04, 0.3), 0.0), 1.0 / 60.0)
	var pts: PackedVector3Array = rope.call("joint_positions")
	for i in range(1, pts.size()):
		assert_float(pts[i].y).is_greater_equal(float(cfg["radius"]) - 0.001)
	# Les derniers maillons sont couchés au sol
	assert_float(pts[pts.size() - 1].y).is_less(float(cfg["radius"]) + 0.05)
	assert_float(pts[pts.size() - 2].y).is_less(float(cfg["radius"]) + 0.05)


func test_links_keep_their_length() -> void:
	var rope := _hanging_rope({"gravity": 14.0, "drag": 0.5, "radius": 0.08, "friction": 0.6, "iterations": 10})
	for i in 120:
		rope.call("step", Vector3(0.4 * sin(i * 0.1), 2.6, 0.0), 1.0 / 60.0)
	var pts: PackedVector3Array = rope.call("joint_positions")
	for i in pts.size() - 1:
		assert_float(pts[i].distance_to(pts[i + 1])).is_equal_approx(0.5, 0.05)


func test_the_robot_has_every_chain_bone() -> void:
	var model_cfg: Dictionary = GameData.get_domain("bosses")["contremaitre"]["model"]
	var model := (load(str(model_cfg["scene"])) as PackedScene).instantiate()
	add_child(model)
	var sk := model.find_child("Skeleton3D", true, false) as Skeleton3D
	var rope := ChaineAuSol.install(sk, ["chaine_1", "chaine_2", "chaine_3", "chaine_4", "crochet"], {}, 0.0)
	assert_object(rope).is_not_null()
	model.queue_free()
