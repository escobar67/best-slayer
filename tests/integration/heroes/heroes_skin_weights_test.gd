extends GdUnitTestSuite
## Couvre : GDD Héros & compétences (présentation des héros) — articulations des modèles (2026-11-22).
## Verrouille ce que `tools/blender/heros_splash/articuler_heros.py` garantit : les manches et les bras se plient
## (des sommets partagés entre le buste et le bras, entre le bras et l'avant-bras), les plaques d'armure suivent un
## seul os (elles ne se tordent pas) et aucun sommet ne dépend de plus de quatre os.
## Avant ce chantier, chaque membre était un tube rigide : aucune épaule ne se pliait.
## Depuis le corps MakeHuman (`corps_mh.py`, `relier_pose.py`) : le maillage est lié bras baissés, pas bras en croix.

const Roster := preload("res://src/gameplay/player/hero_roster.gd")
## Ce fichier verrouille la sortie d'`articuler_heros.py` (anciens modèles, restés sources de la cuisson des clips
## Tripo) : il lit `Roster.LEGACY_MODELS`. Les modèles Tripo (2026-12-07) ont leurs propres tests
## (`heroes_tripo_models_test.gd`).
const HEROES := ["breche", "severe", "demain_9"]
## Nombre minimal de sommets partagés par articulation et par côté.
const SHARED_MIN := 40
const RIGID_MATERIAL := "plaques"


## Poids de chaque sommet à peau du héros : [{nom d'os: poids}], et matériau de sa surface.
func _skin(hero: String) -> Array:
	var model := (load(Roster.LEGACY_MODELS[hero]) as PackedScene).instantiate() as Node3D
	add_child(model)
	auto_free(model)
	var out := []
	for mi: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		if mi.skin == null:
			continue
		for s in mi.mesh.get_surface_count():
			var arrays := mi.mesh.surface_get_arrays(s)
			var bones: PackedInt32Array = arrays[Mesh.ARRAY_BONES]
			var weights: PackedFloat32Array = arrays[Mesh.ARRAY_WEIGHTS]
			var count: int = (arrays[Mesh.ARRAY_VERTEX] as PackedVector3Array).size()
			var per := bones.size() / count
			var material := mi.mesh.surface_get_material(s)
			var material_name := material.resource_name if material != null else ""
			for v in count:
				var w := {}
				for k in per:
					var weight := weights[v * per + k]
					if weight > 0.0:
						var bone := String(mi.skin.get_bind_name(bones[v * per + k]))
						w[bone] = w.get(bone, 0.0) + weight
				out.append({"w": w, "material": material_name})
	return out


func _shared(skin: Array, child: String, parents: Array) -> int:
	var n := 0
	for vertex: Dictionary in skin:
		var w: Dictionary = vertex.w
		var mine: float = w.get(child, 0.0)
		if mine < 0.1 or mine > 0.9:
			continue
		for parent: String in parents:
			if w.get(parent, 0.0) > 0.05:
				n += 1
				break
	return n


func test_shoulders_and_elbows_bend_instead_of_turning_as_one_block() -> void:
	for hero: String in HEROES:
		var skin := _skin(hero)
		for side in ["Left", "Right"]:
			var shoulder := _shared(skin, side + "Arm", ["Spine2", side + "Shoulder"])
			assert_int(shoulder).override_failure_message(
				"%s : épaule %s rigide (%d sommets partagés entre le buste et le bras)" % [hero, side, shoulder]
			).is_greater_equal(SHARED_MIN)
			var elbow := _shared(skin, side + "ForeArm", [side + "Arm"])
			assert_int(elbow).override_failure_message(
				"%s : coude %s rigide (%d sommets partagés entre le bras et l'avant-bras)" % [hero, side, elbow]
			).is_greater_equal(SHARED_MIN)


func test_armor_plates_follow_a_single_bone() -> void:
	for hero: String in HEROES:
		var bent := 0
		var plates := 0
		for vertex: Dictionary in _skin(hero):
			if not String(vertex.material).contains(RIGID_MATERIAL):
				continue
			plates += 1
			var top := 0.0
			for weight: float in (vertex.w as Dictionary).values():
				top = maxf(top, weight)
			if top < 0.99:
				bent += 1
		assert_int(plates).override_failure_message("%s : aucune surface « %s » trouvée" % [hero, RIGID_MATERIAL]).is_greater(0)
		assert_int(bent).override_failure_message("%s : %d sommets de plaque suivent plusieurs os" % [hero, bent]).is_equal(0)


func test_no_vertex_depends_on_more_than_four_bones() -> void:
	for hero: String in HEROES:
		var worst := 0
		for vertex: Dictionary in _skin(hero):
			worst = maxi(worst, (vertex.w as Dictionary).size())
		assert_int(worst).override_failure_message("%s : un sommet dépend de %d os" % [hero, worst]).is_less_equal(4)


## Hauteur dont le coude descend sous l'épaule dans la pose de liaison, en part de la longueur du bras (0 = bras en croix).
const BOUND_ARM_DROP_MIN := 0.45


func test_arms_are_bound_lowered_not_in_t_pose() -> void:
	# Une épaule liée bras en croix puis tournée de 80° par les animations s'écrase : le corps est lié dans la pose
	# naturelle (bras à ~50° sous l'horizontale). La pose de repos du squelette, elle, reste bras en croix.
	for hero: String in HEROES:
		var model := (load(Roster.LEGACY_MODELS[hero]) as PackedScene).instantiate() as Node3D
		add_child(model)
		auto_free(model)
		var skin: Skin = null
		for mi: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
			if mi.skin != null:
				skin = mi.skin
		assert_object(skin).is_not_null()
		var bound := {}
		for i in skin.get_bind_count():
			bound[String(skin.get_bind_name(i))] = skin.get_bind_pose(i).affine_inverse().origin
		for side in ["Left", "Right"]:
			var arm: Vector3 = bound[side + "ForeArm"] - bound[side + "Arm"]
			var drop := -arm.y / arm.length()
			assert_float(drop).override_failure_message(
				"%s : bras %s lié à l'horizontale (descente %.2f)" % [hero, side, drop]
			).is_greater(BOUND_ARM_DROP_MIN)
