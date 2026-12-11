extends GdUnitTestSuite
## Grappin du Contremaître lancé avec la chaîne de son modèle (grappin_chaine.gd, retour de Juan David 2026-12-10) :
## la chaîne part du poing, le crochet du modèle arrive au point visé, des maillons copiés comblent la distance.

const GrappinChaine := preload("res://src/gameplay/bosses/grappin_chaine.gd")
const GameData := preload("res://src/core/game_data.gd")
const ROBOT := "res://assets/models/bosses/bos_contremaitre_robot.glb"


func _robot() -> Node3D:
	var model: Node3D = auto_free((load(ROBOT) as PackedScene).instantiate())
	add_child(model)
	return model


func _cfg() -> Dictionary:
	return (GameData.get_domain("bosses").get("contremaitre", {}) as Dictionary).get("grappin_chaine", {})


func test_le_crochet_du_modele_atteint_le_point_vise() -> void:
	var model := _robot()
	var g: Node = GrappinChaine.install(model, _cfg())
	assert_object(g).is_not_null()
	var sk := model.find_child("Skeleton3D", true, false) as Skeleton3D
	var hand: Vector3 = g.call("hand_world")
	var target := hand + Vector3(0.0, -1.0, 10.0)
	g.call("reach", target)
	g.call("_process_modification_with_delta", 0.016)
	var hook := sk.global_transform * sk.get_bone_global_pose(sk.find_bone("crochet")).origin
	var reach := float(_cfg().get("hook_reach", 0.3)) * sk.global_transform.basis.get_scale().x
	assert_float(hook.distance_to(target)).is_less_equal(reach + 0.01)
	assert_int(int(g.call("extra_links"))).is_greater(10)
	# La chaîne part toujours du poing
	assert_vector(sk.global_transform * sk.get_bone_global_pose(sk.find_bone("chaine_1")).origin).is_equal_approx(hand, Vector3.ONE * 0.01)


func test_le_retour_cache_les_maillons_et_rend_la_chaine_vivante() -> void:
	var model := _robot()
	var spring := SkeletonModifier3D.new()
	(model.find_child("Skeleton3D", true, false) as Skeleton3D).add_child(spring)
	var g: Node = GrappinChaine.install(model, _cfg(), spring)
	g.call("reach", (g.call("hand_world") as Vector3) + Vector3(0.0, 0.0, 8.0))
	assert_bool(spring.active).is_false()
	g.call("_process_modification_with_delta", 0.016)
	g.call("retract")
	assert_int(int(g.call("extra_links"))).is_equal(0)
	# Relancée deux images plus tard, depuis la pose animée (pas depuis la chaîne tendue)
	assert_bool(spring.active).is_false()
	g.call("_process_modification_with_delta", 0.016)
	g.call("_process_modification_with_delta", 0.016)
	assert_bool(spring.active).is_true()
	assert_bool(bool(g.call("is_thrown"))).is_false()


func test_le_maillon_copie_vient_du_modele() -> void:
	var model := _robot()
	var sk := model.find_child("Skeleton3D", true, false) as Skeleton3D
	var mesh := GrappinChaine.link_mesh(sk, sk.find_bone(str(_cfg().get("link_bone", "chaine_3"))))
	assert_int(mesh.get_surface_count()).is_greater(0)
	# Un maillon tient dans le pas de la chaîne (repère de l'os), pas tout le bras
	assert_float(mesh.get_aabb().size.length()).is_less(1.0)
