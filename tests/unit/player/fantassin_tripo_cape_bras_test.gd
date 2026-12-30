extends GdUnitTestSuite
## Cape du Fantassin Tripo et avant-bras gauche (2026-12-07, retour de Juan David « la cape est collée au bras, elle se
## déforme au niveau du coude ») : `tools/art/patch_fantassin_tripo_glb.py` rend au bassin et au buste le tissu de cape
## peint sur l'avant-bras et la main gauches. Il n'y reste que l'avant-bras et la main eux-mêmes, peints en entier.

const MODEL := preload("res://assets/models/characters/chr_fantassin_tripo.tscn")
const BONES := ["mixamorig_LeftForeArm", "mixamorig_LeftHand"]
## Mesures (2026-12-07) des sommets peints sur l'avant-bras gauche, la main et les doigts. Avant : 7 162 sommets dont
## 4 123 à moitié (cape tirée par l'avant-bras) ; après : 2 948 dont 13. Bornes : peau du bras + marge.
## 2026-12-24 : la peau de l'avant-bras vient du bras droit, avec un vrai pli de coude (226 sommets partagés avec le
## bras, aucun avec la cape : `fantassin_tripo_cape_test.gd`), soit 3 513 sommets. Bornes relevées d'autant.
const MAX_VERTS := 3800
const MAX_PARTIAL := 300
const FOLLOWS := 0.05
const WHOLE := 0.9

var _model: Node3D


func before_test() -> void:
	_model = MODEL.instantiate() as Node3D
	add_child(_model)


func after_test() -> void:
	_model.queue_free()


func test_only_the_forearm_itself_follows_the_left_forearm() -> void:
	var mi: MeshInstance3D = null
	for node: MeshInstance3D in _model.find_children("*", "MeshInstance3D", true, false):
		if node.skin != null:
			mi = node
			break
	assert_object(mi).is_not_null()
	var sk := _model.find_child("Skeleton3D", true, false) as Skeleton3D
	var watched := []
	for b in mi.skin.get_bind_count():
		var name := String(mi.skin.get_bind_name(b))
		if name == "":
			name = sk.get_bone_name(mi.skin.get_bind_bone(b))
		if name.begins_with("mixamorig_LeftHand") or name == "mixamorig_LeftForeArm":
			watched.append(b)
	assert_int(watched.size()).is_greater(BONES.size())
	var arrays := mi.mesh.surface_get_arrays(0)
	var bones := arrays[Mesh.ARRAY_BONES] as PackedInt32Array
	var weights := arrays[Mesh.ARRAY_WEIGHTS] as PackedFloat32Array
	var count := (arrays[Mesh.ARRAY_VERTEX] as PackedVector3Array).size()
	var per := bones.size() / count
	var follows := 0
	var partial := 0
	for v in count:
		var w := 0.0
		for k in per:
			if bones[v * per + k] in watched:
				w += weights[v * per + k]
		if w > FOLLOWS:
			follows += 1
			if w < WHOLE:
				partial += 1
	assert_int(follows).is_less(MAX_VERTS)
	assert_int(partial).is_less(MAX_PARTIAL)
