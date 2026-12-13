extends GdUnitTestSuite
## Couvre : squelettes des 3 boss Tripo (2026-12-09, design/art/squelettes-boss-tripo.md ; GDD Boss scriptés).
## Les GLB rigués par `tools/blender/rig_boss_tripo.py` portent leurs clips (`anime_boss_tripo.py`, 2026-12-10) et
## sont branchés sur les boss (`bosses.json > model > scene`) : ce test verrouille ce que ces clips supposent. Chaque GLB s'importe avec un Skeleton3D, le maillage est
## peint sur ce squelette, les os dont se servent les attaques existent, et la taille au repos est celle de l'ancien
## modèle (pour garder `bosses.json > <boss> > model > scale`).

const RIGS := {
	"astrarique": {
		"path": "res://assets/models/bosses/bos_astrarique_tripo.glb",
		"height": 2.78,
		"bones": ["root", "hover", "core", "crown", "ring", "moon_F", "moon_B", "moon_L", "moon_R",
				"arm_up_L", "arm_up_R", "plate_up_L", "plate_up_R", "arm_low_L", "arm_low_R",
				"plate_low_L", "plate_low_R", "chain_1", "chain_2", "weight", "petal_1", "petal_10"],
	},
	"mere_crachat": {
		"path": "res://assets/models/bosses/bos_mere_crachat_tripo.glb",
		"height": 2.74,
		"bones": ["root", "pelvis", "spine", "shell", "stack_1", "stack_2", "stack_3", "head", "jaw", "canon",
				"throat", "leg_F_L", "shin_F_L", "foot_F_L", "leg_F_R", "leg_B_L", "shin_B_L", "foot_B_L",
				"leg_B_R", "foot_B_R"],
	},
	"grand_recycleur": {
		"path": "res://assets/models/bosses/bos_grand_recycleur_tripo.glb",
		"height": 3.32,
		"bones": ["root", "hips", "chest", "press", "magnet", "crane", "saw_L", "saw_R", "shoulder_L", "arm_L",
				"fore_L", "claw_up_L", "claw_low_L", "claw_up_R", "claw_low_R", "thigh_L", "shin_L", "foot_L",
				"thigh_R", "foot_R"],
	},
}
const HEIGHT_TOLERANCE := 0.05


func _instance(boss: String) -> Node3D:
	var scene := load(RIGS[boss]["path"]) as PackedScene
	assert_object(scene).override_failure_message("GLB introuvable : %s" % RIGS[boss]["path"]).is_not_null()
	var node := auto_free(scene.instantiate()) as Node3D
	add_child(node)
	return node


func _mesh(node: Node3D) -> MeshInstance3D:
	for mi: MeshInstance3D in node.find_children("*", "MeshInstance3D", true, false):
		if mi.skin != null:
			return mi
	return null


func test_glb_rigue_a_les_os_des_attaques() -> void:
	for boss: String in RIGS:
		var node := _instance(boss)
		var found := node.find_children("*", "Skeleton3D", true, false)
		var sk: Skeleton3D = found[0] if not found.is_empty() else null
		assert_object(sk).override_failure_message("%s : pas de Skeleton3D" % boss).is_not_null()
		for bone: String in RIGS[boss]["bones"]:
			assert_int(sk.find_bone(bone)).override_failure_message("%s : os %s absent" % [boss, bone]) \
					.is_greater_equal(0)


func test_glb_rigue_maillage_porte_des_poids() -> void:
	for boss: String in RIGS:
		var mi := _mesh(_instance(boss))
		assert_object(mi).override_failure_message("%s : aucun maillage à peau" % boss).is_not_null()
		var arrays := mi.mesh.surface_get_arrays(0)
		var weights: PackedFloat32Array = arrays[Mesh.ARRAY_WEIGHTS]
		assert_int(weights.size()).override_failure_message("%s : maillage sans poids" % boss).is_greater(0)


func test_glb_rigue_garde_la_taille_de_l_ancien_modele() -> void:
	for boss: String in RIGS:
		var mi := _mesh(_instance(boss))
		var h := mi.mesh.get_aabb().size.y
		assert_float(h).override_failure_message("%s : hauteur %.3f m, attendu %.2f" % [boss, h, RIGS[boss]["height"]]) \
				.is_between(RIGS[boss]["height"] - HEIGHT_TOLERANCE, RIGS[boss]["height"] + HEIGHT_TOLERANCE)
