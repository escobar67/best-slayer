extends SceneTree
## Sculpte, texture et anime les ennemis que le jeu Godot dessine en primitives (Soigneur, Volant) → GLB pour Unreal.
##
## Le jeu Godot n'a pas de GLB pour eux : `enemy_shapes.gd > _soigneur / _volant` empile des boîtes et des sphères et
## les scripts des ennemis les bougent à la main. Mêmes proportions ici (tête, bâton, lanterne, pivots des ailes,
## envergure, couleurs), avec de vraies formes et six clips calculés d'après `soigneur.gd > _process` et
## `volant.gd > _animate`.
##
## Parti pris (La Fonderie) : le Soigneur est un ancien fondeur, tablier de cuir, mantelet d'écailles de fer, masque de
## coulée sans visage, et sa lanterne garde une goutte de nacre en fusion. Le Volant est une gargouille de tuyauterie :
## ailes de cuir tendues sur des tubes de cuivre noircis, écailles rivetées sur le dos.
##
## Usage (racine du dépôt) :
##   godot --headless --path . -s unreal/tools/export_enemy_shapes_glb.gd -- <soigneur|volant> <sortie.glb>

const FPS := 30.0
const NACRE := Color("#E8FFF6")
const EMBER := Color("#E0331F")
## Couleurs du jeu (enemy_shapes.gd, scènes des ennemis)
const TINTS := {
	"soigneur": Color(0.21, 0.23, 0.27),
	"volant": Color(0.17, 0.14, 0.15),
	"iron": Color(0.2, 0.19, 0.21),
	"copper": Color(0.33, 0.215, 0.15),
	"horn": Color(0.22, 0.175, 0.14),
	"leather": Color(0.17, 0.125, 0.1),
	"wing": Color(0.17, 0.085, 0.075),
}

var _b: RefCounted
var _tint := Color.WHITE
var _bones: Array[Dictionary] = []   # {name, parent, at (repère du modèle, Godot)}


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() < 2 or not TINTS.has(args[0]):
		push_error("Usage : -s unreal/tools/export_enemy_shapes_glb.gd -- <soigneur|volant> <sortie.glb>")
		quit(2)
		return
	quit(_export(args[0], args[1]))


func _export(id: String, out_path: String) -> int:
	_b = load("res://unreal/tools/enemy_shape_builder.gd").new()
	_tint = TINTS[id]
	var enemies: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/enemies.json"))
	var data: Dictionary = enemies["types"][id]
	if id == "soigneur":
		_soigneur()
	else:
		_volant(data, float(data["look"]["visual_scale"]))

	var index := {}
	for i in _bones.size():
		index[_bones[i]["name"]] = i
	var mesh: ArrayMesh = _b.build(index, _paint, 2.2)
	mesh.resource_name = id
	mesh.surface_get_material(0).resource_name = "M_" + id

	var model := Node3D.new()
	model.name = id.capitalize()
	root.add_child(model)
	var skeleton := Skeleton3D.new()
	skeleton.name = "Squelette"
	model.add_child(skeleton)
	skeleton.owner = model
	for bone in _bones:
		var i := skeleton.add_bone(bone["name"])
		var at: Vector3 = _turn(bone["at"])
		if bone["parent"] != "":
			var parent: int = index[bone["parent"]]
			skeleton.set_bone_parent(i, parent)
			at -= _turn(_bones[parent]["at"])
		skeleton.set_bone_rest(i, Transform3D(Basis.IDENTITY, at))
	skeleton.reset_bone_poses()
	var body := MeshInstance3D.new()
	body.name = "Corps"
	body.mesh = mesh
	skeleton.add_child(body)
	body.owner = model
	body.skin = skeleton.create_skin_from_rest_transforms()
	body.skeleton = NodePath("..")

	var player := AnimationPlayer.new()
	player.name = "Clips"
	model.add_child(player)
	player.owner = model
	var library := AnimationLibrary.new()
	var clips := _soigneur_clips(data) if id == "soigneur" else _volant_clips(data, data["look"])
	for clip: String in clips:
		library.add_animation(clip, _bake(clips[clip], skeleton))
	player.add_animation_library("", library)

	var doc := GLTFDocument.new()
	var state := GLTFState.new()
	var err := doc.append_from_scene(model, state)
	if err == OK:
		err = doc.write_to_filesystem(state, out_path)
	var triangles := mesh.surface_get_array_index_len(0) / 3
	model.free()
	if err != OK:
		push_error("Export GLB en échec (%d) : %s" % [err, out_path])
		return 1
	print("%s exporté : %s (%d triangles, %d os, %d clips)" % [id, out_path, triangles, _bones.size(), clips.size()])
	return 0


static func _turn(p: Vector3) -> Vector3:
	return Vector3(-p.x, p.y, -p.z)


func _bone(name: String, parent: String, at: Vector3) -> void:
	_bones.append({"name": name, "parent": parent, "at": at})


## Clip : {len, loop, pose: (t en s) → {os: {r: Vector3 en radians, p: Vector3 en m, s: échelle}}}, repère du jeu Godot.
func _bake(clip: Dictionary, skeleton: Skeleton3D) -> Animation:
	var anim := Animation.new()
	anim.length = clip["len"]
	anim.loop_mode = Animation.LOOP_LINEAR if clip["loop"] else Animation.LOOP_NONE
	var pose: Callable = clip["pose"]
	var frames := maxi(roundi(float(clip["len"]) * FPS), 1)
	for i in _bones.size():
		var path := NodePath("Squelette:" + str(_bones[i]["name"]))
		var turn := anim.add_track(Animation.TYPE_ROTATION_3D)
		var move := anim.add_track(Animation.TYPE_POSITION_3D)
		anim.track_set_path(turn, path)
		anim.track_set_path(move, path)
		var rest := skeleton.get_bone_rest(i).origin
		for f in frames + 1:
			var t := minf(f / FPS, anim.length) if f < frames else anim.length
			var all: Dictionary = pose.call(t)
			var key: Dictionary = all.get(_bones[i]["name"], {})
			var q := Quaternion.from_euler(key.get("r", Vector3.ZERO))
			anim.rotation_track_insert_key(turn, t, Quaternion(-q.x, q.y, -q.z, q.w).normalized())
			anim.position_track_insert_key(move, t, rest + _turn(key.get("p", Vector3.ZERO)))
	return anim


# --- Soigneur ---------------------------------------------------------------------------------------------------------

func _soigneur() -> void:
	var grip := Vector3(0.46, 1.16, -0.18)
	_bone("root", "", Vector3.ZERO)
	_bone("hips", "root", Vector3(0, 0.92, 0))
	_bone("robe_front", "hips", Vector3(0, 0.9, -0.1))
	_bone("robe_back", "hips", Vector3(0, 0.9, 0.1))
	_bone("chest", "hips", Vector3(0, 1.18, 0))
	_bone("head", "chest", Vector3(0, 1.52, 0.02))
	_bone("arm_l", "chest", Vector3(-0.21, 1.4, 0))
	_bone("forearm_l", "arm_l", Vector3(-0.31, 1.14, -0.03))
	_bone("arm_r", "chest", Vector3(0.21, 1.4, 0))
	_bone("forearm_r", "arm_r", Vector3(0.36, 1.2, -0.02))
	_bone("Staff", "forearm_r", grip)
	_bone("Lantern", "Staff", Vector3(0.46, 2.58, -0.18))

	var skirt := func(p: Vector3, _u: float, _v: float) -> Dictionary:
		var free := smoothstep(0.95, 0.25, p.y)
		var front := smoothstep(0.16, -0.16, p.z)
		return {"hips": maxf(1.0 - free, 0.001), "robe_front": free * front + 0.0001, "robe_back": free * (1.0 - front) + 0.0001}
	var trunk := func(p: Vector3, _u: float, _v: float) -> Dictionary:
		var up := smoothstep(0.95, 1.25, p.y)
		return {"hips": 1.0 - up + 0.0001, "chest": up + 0.0001}

	# Robe du dessous : colonne étroite, plis profonds qui s'ouvrent vers le bas (rayon 0,36 m comme le jeu)
	var folds := func(a: float, v: float) -> float:
		var low := 1.0 - v
		return 1.0 + low * low * (0.13 * sin(a * 7.0 + 0.6) + 0.07 * sin(a * 11.0 + 2.1) + 0.035 * sin(a * 19.0))
	_b.tube([Vector3(0, 0.012, 0.0), Vector3(0, 0.3, 0.005), Vector3(0, 0.62, 0.0), Vector3(0, 0.95, 0), Vector3(0, 1.2, 0)],
			[Vector2(0.34, 0.31), Vector2(0.285, 0.26), Vector2(0.225, 0.2), Vector2(0.18, 0.145), Vector2(0.19, 0.14)],
			"cloth", skirt, {"seg": 56, "rings": 18, "up": Vector3.BACK, "mod": folds, "flat": true})
	# Manteau ouvert devant, ourlet brûlé irrégulier
	var coat := func(u: float, v: float) -> Vector3:
		var thick := 0.0
		var k := u * 2.0
		if k > 1.0:
			k = 2.0 - k
			thick = 0.014
		var a := lerpf(-PI * 0.80, PI * 0.80, k) + PI * 0.5   # 0 = dos (+Z), ouverture devant
		var hem := 0.27 + 0.05 * sin(k * 23.0) + 0.035 * sin(k * 51.0 + 1.0) + 0.05 * absf(k - 0.5)
		var y := lerpf(1.42, hem, v)
		var flare := smoothstep(1.05, 0.2, y)
		var r := lerpf(0.2, 0.355, flare) + 0.012 * sin(v * 9.0)
		r *= 1.0 + flare * (0.12 * sin(k * 34.0) + 0.06 * sin(k * 57.0 + 1.3))
		r -= thick
		return Vector3(cos(a) * r * 1.06, y, sin(a) * r * (0.92 if y < 1.1 else lerpf(0.92, 0.76, (y - 1.1) / 0.32)))
	_b.grid(88, 16, coat, "coat", func(p: Vector3, u: float, v: float) -> Dictionary:
		return skirt.call(p, u, v) if p.y < 0.95 else trunk.call(p, u, v))
	# Torse, ceinture large, tablier de fondeur en cuir avec ses brûlures
	_b.tube([Vector3(0, 1.1, 0), Vector3(0, 1.3, 0.0), Vector3(0, 1.45, 0.01), Vector3(0, 1.56, 0.0)],
			[Vector2(0.185, 0.14), Vector2(0.215, 0.145), Vector2(0.18, 0.12), Vector2(0.075, 0.075)], "cloth", trunk,
			{"seg": 20, "up": Vector3.BACK})
	_b.tube([Vector3(0, 0.94, 0), Vector3(0, 0.99, 0), Vector3(0, 1.04, 0)], [Vector2(0.212, 0.182), Vector2(0.222, 0.19), Vector2(0.212, 0.178)],
			"leather", "hips", {"seg": 28, "rings": 4, "up": Vector3.BACK, "flat": true})
	_b.plate(Vector3(0, 0.66, -0.285), Basis(Vector3.RIGHT, 0.115) * Basis(Vector3.UP, PI), Vector3(0.34, 0.72, 0.022), 0.16, 0.18,
			"leather", "robe_front", {"seg": 24, "rows": 12, "density": 1.2})
	_b.plate(Vector3(0, 1.18, -0.165), Basis(Vector3.RIGHT, -0.03) * Basis(Vector3.UP, PI), Vector3(0.27, 0.36, 0.022), 0.14, -0.12,
			"leather", "chest", {"seg": 20, "rows": 8})
	_b.ball(Vector3(0, 0.99, -0.205), Vector3(0.05, 0.05, 0.018), "copper", "hips", {"seg": 14})
	# Trois ampoules de nacre à la ceinture : il porte de quoi soigner
	for i in 3:
		var x := -0.17 - i * 0.033
		var z := -0.155 + i * 0.05
		var top := 0.93 - (i % 2) * 0.02
		_b.tube([Vector3(x, top - 0.15, z), Vector3(x, top - 0.09, z), Vector3(x, top - 0.03, z)], [0.02, 0.024, 0.017], "nacre_dim", "robe_front", {"seg": 9})
		_b.tube([Vector3(x, top - 0.035, z), Vector3(x, top + 0.012, z)], [0.021, 0.017], "copper", "robe_front", {"seg": 9, "rings": 2})
	# Mantelet : deux rangs d'écailles de fer rivetées qui tombent des épaules (0,62 m de large comme le jeu)
	for row in 2:
		var count := 16 if row == 0 else 13
		for i in count:
			var a := TAU * i / count + row * 0.24
			var ring := Vector2(0.285, 0.2) if row == 0 else Vector2(0.2, 0.145)
			var y := 1.35 if row == 0 else 1.455
			var front := maxf(-sin(a), 0.0)
			var at := Vector3(cos(a) * ring.x, y - 0.05 * front * (1 - row), sin(a) * ring.y)
			var out := Vector3(cos(a), 0, sin(a) * 1.25).normalized()
			var lean := 0.36 if row == 0 else 0.72
			var basis := Basis(Vector3.UP, atan2(out.x, out.z)) * Basis(Vector3.RIGHT, -lean)
			var side := absf(cos(a))
			_b.plate(at, basis, Vector3(0.145, 0.22 if row == 0 else 0.19, 0.02), 0.17, 0.55, "iron", "chest", {"seg": 12, "rows": 5})
			if side > 0.05 or row == 0:
				_b.ball(at + basis * Vector3(0, 0.055, 0.022), Vector3.ONE * 0.011, "copper", "chest", {"seg": 6, "rows": 4})
	# Capuche : pointe haute cassée vers l'arrière, visage noyé d'ombre
	var hood := func(u: float, v: float) -> Vector3:
		# v : du bord du visage vers la pointe ; u : tour, doublé pour l'épaisseur du bord
		var a := u * TAU
		var centers := [Vector3(0, 1.625, -0.165), Vector3(0, 1.645, -0.2), Vector3(0, 1.665, -0.1), Vector3(0, 1.69, 0.02), Vector3(0, 1.78, 0.115), Vector3(0, 1.9, 0.165), Vector3(0, 2.03, 0.2)]
		var sizes := [Vector2(0.085, 0.125), Vector2(0.135, 0.19), Vector2(0.17, 0.215), Vector2(0.178, 0.205), Vector2(0.125, 0.14), Vector2(0.06, 0.068), Vector2(0.004, 0.004)]
		var t := v * 6.0
		var c: Vector3 = _b._spline(centers, t)
		var s: Vector2 = _b._size(sizes, t)
		var lean := lerpf(0.12, 1.25, smoothstep(2.4, 5.0, t))   # l'anneau se couche quand la pointe monte
		var ring := Vector3(cos(a) * s.x, sin(a) * s.y, 0)
		ring.x *= 1.0 - 0.32 * smoothstep(0.0, 1.0, sin(a))      # arête du dessus : la capuche fait un toit
		ring *= 1.0 + 0.03 * sin(a * 9.0) * smoothstep(1.5, 3.0, t)
		return c + Basis(Vector3.RIGHT, -lean) * ring
	_b.grid(30, 20, hood, "coat", "head", 1.2)
	# Masque de coulée : fer bombé, une seule fente verticale où passe la nacre
	_b.plate(Vector3(0, 1.625, -0.172), Basis(Vector3.RIGHT, 0.05) * Basis(Vector3.UP, PI), Vector3(0.17, 0.265, 0.03), 0.34, 0.5, "iron", "head", {"seg": 22, "rows": 12, "density": 1.6})
	_b.plate(Vector3(0, 1.65, -0.2235), Basis(Vector3.RIGHT, 0.05) * Basis(Vector3.UP, PI), Vector3(0.02, 0.15, 0.014), 0.0, 0.5, "nacre", "head", {"seg": 8, "rows": 4})
	_b.tube([Vector3(0, 1.45, 0), Vector3(0, 1.58, -0.02)], [0.075, 0.08], "void", "head", {"seg": 10, "rings": 3})

	# Bras gauche tendu vers les alliés, bras droit au bâton ; manches qui tombent
	_sleeve([Vector3(-0.17, 1.4, 0.0), Vector3(-0.27, 1.27, 0.01), Vector3(-0.31, 1.14, -0.03), Vector3(-0.315, 1.02, -0.13)], "arm_l", "forearm_l", 1.14)
	_hand(Vector3(-0.316, 0.985, -0.175), Vector3(-0.02, -0.5, -0.8), "forearm_l", -1.0)
	_sleeve([Vector3(0.17, 1.4, 0.0), Vector3(0.295, 1.3, 0.01), Vector3(0.37, 1.2, -0.02), Vector3(0.425, 1.165, -0.125)], "arm_r", "forearm_r", 1.2)
	for i in 4:
		var y := 1.115 + i * 0.03
		_b.tube([Vector3(0.412, y, -0.165), Vector3(0.44, y + 0.004, -0.225), Vector3(0.49, y + 0.006, -0.215), Vector3(0.502, y + 0.004, -0.17)],
				[0.015, 0.016, 0.015, 0.012], "glove", "Staff", {"seg": 8, "rings": 7})
	_b.ball(Vector3(0.432, 1.16, -0.165), Vector3(0.034, 0.058, 0.044), "glove", "Staff")

	# Bâton : perche de coulée en fer, bois brûlé à la prise, crosse qui porte la lanterne
	_b.tube([Vector3(0.46, 0.0, -0.18), Vector3(0.46, 0.05, -0.18), Vector3(0.46, 0.2, -0.18)], [0.006, 0.026, 0.034], "iron", "Staff", {"seg": 8, "rings": 5})
	_b.tube([Vector3(0.46, 0.18, -0.18), Vector3(0.462, 1.2, -0.182), Vector3(0.46, 2.28, -0.18)], [0.028, 0.027, 0.024], "wood", "Staff", {"seg": 10, "rings": 14})
	for y: float in [0.2, 0.95, 1.42, 2.1, 2.27]:
		_b.tube([Vector3(0.46, y - 0.022, -0.18), Vector3(0.46, y, -0.18), Vector3(0.46, y + 0.022, -0.18)], [0.032, 0.037, 0.032], "copper", "Staff", {"seg": 10, "rings": 3, "flat": true})
	_b.tube([Vector3(0.33, 2.33, -0.18), Vector3(0.38, 2.355, -0.18), Vector3(0.46, 2.32, -0.18), Vector3(0.54, 2.355, -0.18), Vector3(0.59, 2.33, -0.18)],
			[0.007, 0.018, 0.026, 0.018, 0.007], "iron", "Staff", {"seg": 8, "rings": 12})
	var lamp := Vector3(0.46, 2.58, -0.18)
	_b.tube([lamp + Vector3(0, -0.24, 0), lamp + Vector3(0, -0.2, 0), lamp + Vector3(0, -0.165, 0)], [0.03, 0.1, 0.112], "iron", "Staff", {"seg": 12, "rings": 4})
	for i in 6:
		var d := Vector3(cos(TAU * i / 6.0), 0, sin(TAU * i / 6.0))
		_b.tube([lamp + d * 0.1 + Vector3(0, -0.18, 0), lamp + d * 0.168 + Vector3(0, -0.06, 0), lamp + d * 0.162 + Vector3(0, 0.07, 0), lamp + d * 0.075 + Vector3(0, 0.185, 0)],
				[0.012, 0.011, 0.011, 0.012], "copper", "Staff", {"seg": 6, "rings": 9})
	_b.tube([lamp + Vector3(0, 0.15, 0), lamp + Vector3(0, 0.17, 0), lamp + Vector3(0, 0.215, 0), lamp + Vector3(0, 0.25, 0), lamp + Vector3(0, 0.28, 0)],
			[0.128, 0.118, 0.062, 0.024, 0.005], "iron", "Staff", {"seg": 14, "rings": 9, "flat": true})
	# Goutte de nacre en fusion (rayon 0,13 m comme le jeu)
	_b.tube([lamp + Vector3(0, -0.125, 0), lamp + Vector3(0, -0.09, 0), lamp + Vector3(0, -0.035, 0), lamp + Vector3(0, 0.025, 0), lamp + Vector3(0, 0.085, 0), lamp + Vector3(0, 0.135, 0)], [0.04, 0.09, 0.118, 0.095, 0.045, 0.012], "nacre", "Lantern",
			{"seg": 18, "rings": 20, "density": 1.4})


func _sleeve(points: Array, upper: String, lower: String, elbow: float) -> void:
	var weights := func(p: Vector3, _u: float, _v: float) -> Dictionary:
		var k := smoothstep(elbow + 0.07, elbow - 0.05, p.y)
		return {upper: 1.0 - k + 0.0001, lower: k + 0.0001}
	var wrinkle := func(a: float, v: float) -> float:
		return 1.0 + 0.05 * sin(v * 26.0 + a) + 0.05 * v * sin(a * 5.0)
	_b.tube(points, [Vector2(0.078, 0.07), Vector2(0.07, 0.065), Vector2(0.078, 0.07), Vector2(0.075, 0.1)], "coat", weights,
			{"seg": 16, "rings": 14, "mod": wrinkle, "flat": true})
	var last: Vector3 = points[points.size() - 1]
	var dir := (last - (points[points.size() - 2] as Vector3)).normalized()
	_b.tube([last - dir * 0.05, last + dir * 0.03], [0.034, 0.03], "glove", lower, {"seg": 10, "rings": 3})


func _hand(at: Vector3, toward: Vector3, bone: String, side: float) -> void:
	var dir := toward.normalized()
	var across := Vector3(1, 0, 0)
	var palm := dir.cross(across).normalized()
	_b.tube([at - dir * 0.02, at + dir * 0.035, at + dir * 0.075], [Vector2(0.032, 0.02), Vector2(0.042, 0.022), Vector2(0.036, 0.018)], "glove", bone, {"seg": 10, "up": palm})
	for i in 4:
		var base := at + dir * 0.07 + across * ((i - 1.5) * 0.021)
		var curl := palm * (-0.012 - 0.006 * i)
		_b.tube([base, base + dir * 0.045 + across * ((i - 1.5) * 0.006), base + dir * (0.085 - 0.006 * absf(i - 1.5)) + curl], [0.0115, 0.0105, 0.007], "glove", bone, {"seg": 7, "rings": 5})
	_b.tube([at + across * 0.032 * -side, at + dir * 0.035 + across * 0.062 * -side, at + dir * 0.07 + across * 0.068 * -side], [0.013, 0.012, 0.008], "glove", bone, {"seg": 7, "rings": 5})


func _soigneur_clips(data: Dictionary) -> Dictionary:
	var windup: float = data["windup"]
	var tail: float = float(data["active"]) + float(data["recover"])
	# Le jeu glisse sans marcher : robe traînante, buste penché, bâton planté un pas sur deux
	var idle := func(t: float) -> Dictionary:
		var w := t / 2.6 * TAU
		return {
			"hips": {"p": Vector3(0, 0.012 * sin(w), 0)},
			"chest": {"r": Vector3(-0.05 + 0.02 * sin(w), 0, 0.012 * sin(w))},
			"head": {"r": Vector3(-0.06 - 0.02 * sin(w - 0.6), 0.10 * sin(w), 0)},
			"arm_l": {"r": Vector3(0.05 * sin(w - 0.4), 0, -0.03)},
			"forearm_l": {"r": Vector3(0.16 + 0.05 * sin(w - 0.8), 0, 0)},
			"robe_front": {"r": Vector3(0.02 * sin(w), 0, 0)},
			"robe_back": {"r": Vector3(-0.025 * sin(w - 0.5), 0, 0)},
			"Lantern": {"p": Vector3(0, 0.04 * sin(w), 0)},
		}
	var move := func(t: float) -> Dictionary:
		var w := t / 0.9 * TAU
		var plant := maxf(0.0, sin(w))
		return {
			"root": {"p": Vector3(0, 0.02 * absf(sin(w)), 0)},
			"hips": {"r": Vector3(-0.1, 0.07 * sin(w), 0.03 * sin(w))},
			"chest": {"r": Vector3(-0.12, -0.1 * sin(w), -0.03 * sin(w))},
			"head": {"r": Vector3(0.1, 0.04 * sin(w), 0)},
			"arm_l": {"r": Vector3(-0.3 * sin(w) - 0.1, 0, -0.06)},
			"forearm_l": {"r": Vector3(0.35 - 0.15 * sin(w), 0, 0)},
			"arm_r": {"r": Vector3(0.26 * sin(w), 0, 0), "p": Vector3(0, 0.05 * plant, 0)},
			"Staff": {"r": Vector3(-0.2 * sin(w) + 0.16, 0, 0)},
			"robe_front": {"r": Vector3(0.18 * sin(w) + 0.03, 0, 0.03 * sin(w))},
			"robe_back": {"r": Vector3(-0.17 - 0.1 * sin(w * 2.0), 0, -0.05 * sin(w))},
			"Lantern": {"p": Vector3(0, 0.025 * sin(w * 2.0), 0.03 * sin(w))},
		}
	# Préparation : il lève la lanterne au-dessus de la mêlée et ouvre la main vers ses alliés
	var lift := func(k: float, shake: float) -> Dictionary:
		return {
			"hips": {"p": Vector3(0, 0.03 * k, 0)},
			"chest": {"r": Vector3(0.17 * k, -0.16 * k, 0)},
			"head": {"r": Vector3(0.22 * k, 0.12 * k, 0)},
			"arm_r": {"r": Vector3(0.35 * k, 0, 0.2 * k), "p": Vector3(0, 0.16 * k, -0.02 * k)},
			"forearm_r": {"r": Vector3(0.3 * k, 0, 0)},
			"Staff": {"r": Vector3(-0.72 * k + shake, 0.0, -0.26 * k)},
			"arm_l": {"r": Vector3(0.75 * k, 0, -0.75 * k)},
			"forearm_l": {"r": Vector3(0.55 * k, 0, -0.2 * k)},
			"robe_front": {"r": Vector3(0.1 * k, 0, 0)},
			"robe_back": {"r": Vector3(-0.14 * k + shake, 0, 0)},
			"Lantern": {"p": Vector3(0, 0.03 * k + shake * 0.5, 0)},
		}
	var prepare := func(t: float) -> Dictionary:
		var k := ease(clampf(t / (windup * 0.6), 0.0, 1.0), 0.35)
		var charge := clampf(t / windup, 0.0, 1.0)
		return lift.call(k, 0.018 * charge * sin(t * 42.0))
	# Impulsion : le bâton frappe le sol d'un coup sec, la robe se soulève, puis il se redresse
	var pulse := func(t: float) -> Dictionary:
		var down := smoothstep(0.0, 0.1, t)
		var back := smoothstep(0.35, tail, t)
		var k := 1.0 - down
		var pose: Dictionary = lift.call(k, 0.0)
		var hit := down * (1.0 - back)
		pose["hips"] = {"p": Vector3(0, 0.03 * k - 0.05 * hit, 0)}
		pose["chest"] = {"r": Vector3(0.17 * k - 0.3 * hit, -0.16 * k, 0)}
		pose["head"] = {"r": Vector3(0.22 * k + 0.05 * hit, 0.12 * k, 0)}
		var puff := hit * exp(-t * 3.0)
		pose["robe_front"] = {"r": Vector3(0.1 * k + 0.4 * puff, 0, 0)}
		pose["robe_back"] = {"r": Vector3(-0.14 * k - 0.5 * puff, 0, 0)}
		pose["Lantern"] = {"p": Vector3(0, -0.035 * puff * cos(t * 26.0), 0)}
		pose["Staff"] = {"r": Vector3(-0.72 * k + 0.26 * hit, 0, -0.26 * k), "p": Vector3(0, 0.05 * hit, 0)}
		return pose
	var hit := func(t: float) -> Dictionary:
		var k := smoothstep(0.0, 0.05, t) * (1.0 - smoothstep(0.08, 0.36, t))
		return {
			"hips": {"r": Vector3(0.14 * k, 0.12 * k, 0), "p": Vector3(0, -0.03 * k, 0.05 * k)},
			"chest": {"r": Vector3(0.3 * k, 0.22 * k, 0.08 * k)},
			"head": {"r": Vector3(-0.35 * k, -0.2 * k, 0.1 * k)},
			"arm_l": {"r": Vector3(0.5 * k, 0, -0.5 * k)},
			"Staff": {"r": Vector3(-0.25 * k, 0, -0.12 * k)},
			"robe_front": {"r": Vector3(0.25 * k, 0, 0)},
			"robe_back": {"r": Vector3(0.12 * k, 0, 0)},
			"Lantern": {"p": Vector3(0.05 * k, 0, 0.04 * k)},
		}
	# Mort : les genoux lâchent, il s'affaisse dans sa robe, le bâton bascule et la lanterne tombe devant lui
	var death := func(t: float) -> Dictionary:
		var kneel := smoothstep(0.0, 0.4, t)
		var fall := ease(clampf((t - 0.35) / 0.55, 0.0, 1.0), 2.2)
		var drop := ease(clampf((t - 0.15) / 0.75, 0.0, 1.0), 2.4)
		return {
			"root": {"p": Vector3(0, 0.38 * fall, 0.1 * fall), "r": Vector3(-1.36 * fall, 0, 0.1 * fall)},
			"hips": {"p": Vector3(0, -0.4 * kneel * (1.0 - fall), 0)},
			"chest": {"r": Vector3(-0.35 * kneel + 0.2 * fall, 0.2 * kneel, 0)},
			"head": {"r": Vector3(-0.5 * kneel + 0.35 * fall, 0.25 * fall, 0)},
			"arm_l": {"r": Vector3(0.5 * kneel, 0, -0.5 * kneel)},
			"arm_r": {"r": Vector3(0.2 * kneel, 0, 0.35 * kneel)},
			"Staff": {"r": Vector3(0.1 * kneel, 0, -0.55 * drop), "p": Vector3(0.08 * drop, 0.0, 0.0)},
			"robe_front": {"r": Vector3(0.75 * kneel - 0.6 * fall, 0, 0)},
			"robe_back": {"r": Vector3(-0.75 * kneel + 0.55 * fall, 0, 0)},
		}
	return {
		"idle": {"len": 2.6, "loop": true, "pose": idle},
		"move": {"len": 0.9, "loop": true, "pose": move},
		"attack_windup": {"len": windup, "loop": false, "pose": prepare},
		"attack": {"len": tail, "loop": false, "pose": pulse},
		"hit": {"len": 0.37, "loop": false, "pose": hit},
		"death": {"len": 1.1, "loop": false, "pose": death},
	}


# --- Volant -----------------------------------------------------------------------------------------------------------

func _volant(data: Dictionary, size: float) -> void:
	var c: float = data["center_offset"]
	_bone("root", "", Vector3.ZERO)
	_bone("Frame", "root", Vector3(0, c, 0))
	_bone("Head", "Frame", Vector3(0, c + 0.08, -0.4))
	_bone("Tail", "Frame", Vector3(0, c - 0.02, 0.42))
	_bone("TailTip", "Tail", Vector3(0, c - 0.12, 0.8))
	for side: float in [-1.0, 1.0]:
		var s := "L" if side < 0.0 else "R"
		var root_at := Vector3(0.2 * side, c + 0.12, -0.12)
		_bone("Wing" + s, "Frame", root_at)
		_bone("WingTip" + s, "Wing" + s, root_at + Vector3(1.0 * side, 0.58, 0.1))
		_bone("Leg" + s, "Frame", Vector3(0.13 * side, c - 0.13, 0.14))

	# Corps ramassé : poitrail profond, taille creusée, échine relevée
	_b.tube([Vector3(0, c + 0.06, -0.42), Vector3(0, c + 0.02, -0.26), Vector3(0, c - 0.02, -0.04), Vector3(0, c + 0.01, 0.2), Vector3(0, c, 0.44)],
			[Vector2(0.13, 0.13), Vector2(0.23, 0.215), Vector2(0.255, 0.225), Vector2(0.17, 0.15), Vector2(0.075, 0.07)], "hide", "Frame",
			{"seg": 28, "rings": 18, "mod": func(a: float, v: float) -> float:
				return 1.0 + 0.045 * pow(maxf(sin(v * 34.0), 0.0), 2.0) * (1.0 - maxf(sin(a), 0.0)) + 0.05 * pow(maxf(sin(a), 0.0), 6.0)})
	# Quille ventrale de cuivre
	_b.tube([Vector3(0, c - 0.13, -0.34), Vector3(0, c - 0.235, -0.16), Vector3(0, c - 0.225, 0.06), Vector3(0, c - 0.14, 0.26)],
			[Vector2(0.03, 0.025), Vector2(0.07, 0.035), Vector2(0.06, 0.032), Vector2(0.02, 0.015)], "copper", "Frame", {"seg": 12, "square": 0.5})
	# Carapace : écailles de fer qui se chevauchent, de la nuque à la croupe, rivets de cuivre
	for i in 6:
		var k := i / 5.0
		var z := lerpf(-0.3, 0.36, k)
		var w := lerpf(0.34, 0.2, k * k)
		var y := c + 0.225 - 0.07 * k * k - 0.03 * pow(1.0 - k, 4.0)
		var basis := Basis(Vector3.RIGHT, -PI * 0.5 + 0.2 - 0.05 * i)
		_b.plate(Vector3(0, y, z), basis, Vector3(w, 0.2, 0.026), 0.24, 0.3, "iron", "Frame", {"seg": 20, "rows": 6})
		for side: float in [-1.0, 1.0]:
			_b.ball(Vector3(w * 0.3 * side, y + 0.012, z - 0.03), Vector3.ONE * 0.013, "copper", "Frame", {"seg": 6, "rows": 4})
	for i in 6:
		var z := -0.27 + i * 0.115
		var h := 0.17 - absf(i - 1.5) * 0.026
		_b.tube([Vector3(0, c + 0.2 - 0.013 * i, z - 0.02), Vector3(0, c + 0.2 - 0.013 * i + h * 0.6, z + 0.03), Vector3(0, c + 0.2 - 0.013 * i + h, z + 0.12)],
				[Vector2(0.018, 0.04), Vector2(0.014, 0.026), 0.003], "horn", "Frame", {"seg": 8, "rings": 6})

	# Tête : crâne étroit, bec crochu, mâchoire, arcade de fer, cornes en arrière
	_b.tube([Vector3(0, c + 0.05, -0.36), Vector3(0, c + 0.1, -0.48), Vector3(0, c + 0.13, -0.6), Vector3(0, c + 0.115, -0.74)],
			[Vector2(0.13, 0.125), Vector2(0.115, 0.11), Vector2(0.13, 0.12), Vector2(0.075, 0.075)], "hide", "Head", {"seg": 18, "rings": 12})
	_b.tube([Vector3(0, c + 0.15, -0.68), Vector3(0, c + 0.15, -0.82), Vector3(0, c + 0.115, -0.97), Vector3(0, c + 0.03, -1.07), Vector3(0, c - 0.05, -1.075)],
			[Vector2(0.078, 0.062), Vector2(0.062, 0.055), Vector2(0.042, 0.042), Vector2(0.021, 0.024), 0.003], "horn", "Head", {"seg": 14, "rings": 16, "square": 0.25})
	_b.tube([Vector3(0, c + 0.055, -0.62), Vector3(0, c + 0.03, -0.78), Vector3(0, c + 0.03, -0.9), Vector3(0, c + 0.05, -0.965)],
			[Vector2(0.066, 0.03), Vector2(0.046, 0.024), Vector2(0.026, 0.017), 0.003], "horn", "Head", {"seg": 10, "rings": 9})
	_b.plate(Vector3(0, c + 0.225, -0.62), Basis(Vector3.RIGHT, -PI * 0.5 - 0.22) * Basis(Vector3.BACK, PI), Vector3(0.2, 0.27, 0.024), 0.24, 0.55, "iron", "Head", {"seg": 18, "rows": 7})
	for side: float in [-1.0, 1.0]:
		# Arcade fuyante au-dessus de l'œil : regard mauvais, l'œil reste visible de trois quarts
		_b.tube([Vector3(0.05 * side, c + 0.175, -0.8), Vector3(0.105 * side, c + 0.205, -0.7), Vector3(0.14 * side, c + 0.235, -0.57)],
				[Vector2(0.012, 0.012), Vector2(0.024, 0.02), Vector2(0.01, 0.01)], "iron", "Head", {"seg": 8, "rings": 7})
		_b.ball(Vector3(0.098 * side, c + 0.165, -0.695), Vector3(0.022, 0.024, 0.04), "ember", "Head", {"seg": 10, "rows": 6, "basis": Basis(Vector3.RIGHT, 0.3), "density": 1.6})
		_b.tube([Vector3(0.08 * side, c + 0.2, -0.57), Vector3(0.125 * side, c + 0.31, -0.46), Vector3(0.17 * side, c + 0.375, -0.28), Vector3(0.175 * side, c + 0.465, -0.13)],
				[0.044, 0.036, 0.023, 0.003], "horn", "Head", {"seg": 11, "rings": 14, "mod": func(_a: float, v: float) -> float: return 1.0 + 0.09 * sin(v * 60.0) * (1.0 - v)})
		_b.tube([Vector3(0.115 * side, c + 0.13, -0.53), Vector3(0.2 * side, c + 0.15, -0.44), Vector3(0.235 * side, c + 0.215, -0.32)],
				[0.03, 0.02, 0.003], "horn", "Head", {"seg": 9, "rings": 8})
		_leg(side, c)
		_wing(side, c)

	# Queue en fouet, dard de cuivre
	var whip := func(p: Vector3, _u: float, _v: float) -> Dictionary:
		var k := smoothstep(0.62, 0.92, p.z)
		return {"Tail": 1.0 - k + 0.0001, "TailTip": k + 0.0001}
	_b.tube([Vector3(0, c, 0.36), Vector3(0, c - 0.03, 0.56), Vector3(0, c - 0.11, 0.8), Vector3(0, c - 0.16, 1.04), Vector3(0, c - 0.13, 1.24)],
			[0.082, 0.062, 0.044, 0.03, 0.019], "hide", whip, {"seg": 14, "rings": 24, "mod": func(a: float, v: float) -> float:
				return 1.0 + 0.09 * pow(maxf(sin(v * 62.0), 0.0), 3.0) * maxf(sin(a), 0.0)})
	_b.tube([Vector3(0, c - 0.135, 1.18), Vector3(0, c - 0.12, 1.28), Vector3(0, c - 0.09, 1.38), Vector3(0, c - 0.02, 1.53)],
			[Vector2(0.026, 0.024), Vector2(0.105, 0.017), Vector2(0.06, 0.013), Vector2(0.003, 0.003)], "copper", "TailTip", {"seg": 16, "rings": 20})

	# Taille en jeu (enemies.json > look > volant > visual_scale), autour du centre du corps comme volant.gd > _animate :
	# cuite ici parce qu'Unreal agrandirait depuis les pieds et décentrerait le corps dans sa capsule
	var middle := Vector3(0, c, 0)
	for part: Dictionary in _b.parts:
		var pos: PackedVector3Array = part["pos"]
		for i in pos.size():
			pos[i] = middle + (pos[i] - middle) * size
		part["pos"] = pos
	for bone in _bones:
		if bone["name"] != "root":
			bone["at"] = middle + (bone["at"] - middle) * size


func _leg(side: float, c: float) -> void:
	var bone := "LegL" if side < 0.0 else "LegR"
	var hip := Vector3(0.13 * side, c - 0.11, 0.14)
	var knee := Vector3(0.17 * side, c - 0.215, 0.06)
	var ankle := Vector3(0.155 * side, c - 0.285, 0.19)
	_b.tube([hip, (hip + knee) * 0.5 + Vector3(0.012 * side, 0, 0), knee], [Vector2(0.07, 0.085), Vector2(0.056, 0.066), 0.034], "hide", bone, {"seg": 12, "rings": 8})
	_b.tube([knee, (knee + ankle) * 0.5, ankle], [0.034, 0.026, 0.024], "hide", bone, {"seg": 10, "rings": 6})
	for k in 4:
		var spread := (k - 1) * 0.5 if k < 3 else PI
		var dir := Vector3(sin(spread) * side, 0, -cos(spread))
		var reach := 0.12 if k < 3 else 0.07
		_b.tube([ankle, ankle + dir * reach * 0.55 + Vector3(0, -0.012, 0), ankle + dir * reach + Vector3(0, -0.035, 0)], [0.022, 0.018, 0.014], "hide", bone, {"seg": 8, "rings": 5})
		_b.tube([ankle + dir * reach * 0.92 + Vector3(0, -0.028, 0), ankle + dir * (reach + 0.045) + Vector3(0, -0.042, 0), ankle + dir * (reach + 0.062) + Vector3(0, -0.078, 0)],
				[0.015, 0.011, 0.002], "horn", bone, {"seg": 8, "rings": 6})


## Aile de gargouille (épaule, coude, poignet et bouts de doigts du jeu), bras et doigts en tubes de cuivre, membrane
## épaisse qui se gonfle entre les doigts.
func _wing(side: float, c: float) -> void:
	var s := "L" if side < 0.0 else "R"
	var base := Vector3(0.2 * side, c + 0.12, -0.12)
	var elbow := base + Vector3(0.5 * side, 0.36, 0.04)
	var wrist := base + Vector3(1.0 * side, 0.58, 0.1)
	var tips: Array[Vector3] = [base + Vector3(1.78 * side, 0.22, 0.16), base + Vector3(1.56 * side, -0.38, 0.22), base + Vector3(1.06 * side, -0.72, 0.26)]
	var tail_root := base + Vector3(0.1 * side, -0.32, 0.2)
	var weights := func(p: Vector3, _u: float, _v: float) -> Dictionary:
		# L'aile se plie en éventail autour du poignet : le bras garde son os, chaque doigt suit un peu plus la main
		var angle := rad_to_deg(atan2(p.y - wrist.y, (p.x - wrist.x) * side))
		var k := 0.0 if angle > 110.0 else (0.35 if angle > 15.0 else smoothstep(-140.0, -40.0, angle))
		return {"Wing" + s: 1.0 - k + 0.0001, "WingTip" + s: k + 0.0001}
	_b.tube([base + Vector3(-0.06 * side, -0.05, 0), base + Vector3(0.2 * side, 0.2, 0.0), elbow], [Vector2(0.075, 0.085), Vector2(0.055, 0.062), 0.044], "hide", weights, {"seg": 14, "rings": 10})
	_b.tube([elbow, (elbow + wrist) * 0.5 + Vector3(0, 0.035, 0), wrist], [0.04, 0.032, 0.036], "copper", weights, {"seg": 10, "rings": 8})
	_b.ball(elbow, Vector3(0.056, 0.056, 0.056), "copper", weights, {"seg": 12})
	_b.ball(wrist, Vector3(0.05, 0.05, 0.05), "copper", weights, {"seg": 12})
	_b.tube([wrist, wrist + Vector3(0.03 * side, 0.12, -0.05), wrist + Vector3(0.12 * side, 0.2, -0.13)], [0.034, 0.022, 0.003], "horn", weights, {"seg": 9, "rings": 8})
	var bends: Array[Vector3] = []
	for t: Vector3 in tips:
		# Doigts arqués : la membrane tire dessus
		var mid := wrist.lerp(t, 0.52) + Vector3(0.05 * side, 0.075, -0.05)
		bends.append(mid)
		_b.tube([wrist, mid, t], [0.026, 0.02, 0.008], "copper", weights, {"seg": 8, "rings": 12})
		_b.ball(mid, Vector3.ONE * 0.029, "copper", weights, {"seg": 8, "rows": 6})
		_b.tube([t - (t - mid).normalized() * 0.03, t + (t - mid).normalized() * 0.05, t + (t - mid).normalized() * 0.1 + Vector3(0, -0.03, 0.02)], [0.013, 0.01, 0.002], "horn", weights, {"seg": 7, "rings": 5})
	# Bras → corps, puis un voile par paire de doigts. `lead`/`trail` : bords ; feston creusé vers le poignet.
	_sail(func(u: float) -> Vector3: return _b._spline([base + Vector3(0.02 * side, 0.02, 0.02), elbow, wrist], u * 2.0),
			func(u: float) -> Vector3: return tail_root.lerp(tips[2], u), wrist, 0.2, weights, bends[2], wrist, tips[2], side)
	for i: int in [1, 0]:
		_sail(func(_u: float) -> Vector3: return wrist, func(u: float) -> Vector3: return tips[i + 1].lerp(tips[i], u), wrist, 0.2, weights,
				bends[i], wrist, tips[i], side, bends[i + 1])


## Un pan de membrane : deux peaux à 9 mm. Le bord `u = 1` (et `u = 0` si `bend0`) suit l'arc du doigt.
func _sail(top: Callable, low: Callable, hub: Vector3, dip: float, weights: Callable, bend1: Vector3, a1: Vector3, b1: Vector3, side: float, bend0 := Vector3.INF) -> void:
	var at := func(uu: float, v: float) -> Vector3:
		var back := uu > 0.5
		var u := uu * 2.0 if not back else 2.0 - uu * 2.0
		var edge: Vector3 = low.call(u)
		edge = edge.lerp(hub, dip * sin(u * PI))
		var start: Vector3 = top.call(u)
		var p := start.lerp(edge, v)
		# Arc des doigts porté jusqu'au bord du pan
		var arc1 := 4.0 * v * (1.0 - v) * (bend1 - (a1 + b1) * 0.5)
		p += arc1 * pow(u, 3.0)
		if bend0 != Vector3.INF:
			p += 4.0 * v * (1.0 - v) * (bend0 - (start + (low.call(0.0) as Vector3)) * 0.5) * pow(1.0 - u, 3.0)
		p.z += 0.13 * sin(u * PI) * sin(clampf(v * 1.15, 0.0, 1.0) * PI * 0.62) + 0.008 * sin(v * 30.0 + u * 9.0) * sin(u * PI)
		var rim := minf(1.0, 12.0 * minf(minf(u, 1.0 - u), minf(v, 1.0 - v)))
		p.z += (0.0045 if back else -0.0045) * maxf(rim, 0.02)
		return p
	_b.grid(32, 14, at, "wing", weights, 0.85)


func _volant_clips(data: Dictionary, look: Dictionary) -> Dictionary:
	var hz: float = look.get("wing_beat_hz", 2.2)
	var amp := deg_to_rad(look.get("wing_amp_deg", 34.0))
	var windup: float = data["windup"]
	# Le bout de l'aile suit l'épaule en retard : l'aile fouette au lieu de pivoter d'un bloc
	var wings := func(pose: Dictionary, flap: float, lag: float, sweep: float) -> void:
		for s: float in [-1.0, 1.0]:
			var n := "L" if s < 0.0 else "R"
			pose["Wing" + n] = {"r": Vector3(0, -s * sweep, s * flap)}
			pose["WingTip" + n] = {"r": Vector3(0, -s * sweep * 0.6, s * lag)}
	var flight := func(t: float, beat: float, size: float, bias: float, pitch: float) -> Dictionary:
		var w := t * beat * TAU
		var pose := {
			"Frame": {"r": Vector3(pitch + 0.03 * sin(w - 0.9), 0, 0), "p": Vector3(0, -0.05 * sin(w), 0)},
			"Head": {"r": Vector3(-pitch * 0.7 - 0.05 * sin(w - 0.5), 0, 0)},
			"Tail": {"r": Vector3(-0.1 * sin(w - 0.8), 0.18 * sin(w * 0.5), 0)},
			"TailTip": {"r": Vector3(-0.2 * sin(w - 1.6), 0.26 * sin(w * 0.5 - 0.8), 0)},
			"LegL": {"r": Vector3(0.12 * sin(w - 0.6) - 0.1, 0, 0)},
			"LegR": {"r": Vector3(0.12 * sin(w - 0.8) - 0.1, 0, 0)},
		}
		wings.call(pose, sin(w) * size + bias, sin(w - 1.1) * size * 0.75, 0.05 * cos(w))
		return pose
	var orbit := func(t: float) -> Dictionary: return flight.call(t, hz, amp, deg_to_rad(6.0), -0.08)
	var reared := func(t: float, k: float) -> Dictionary:
		var w := t * hz * 2.6 * TAU
		var pose := {
			"Frame": {"r": Vector3(0.4 * k, 0, 0)},
			"Head": {"r": Vector3(-0.55 * k, 0, 0.03 * k * sin(w))},
			"Tail": {"r": Vector3(0.35 * k, 0.1 * sin(w * 0.25), 0)},
			"TailTip": {"r": Vector3(0.5 * k, 0, 0)},
			"LegL": {"r": Vector3(-0.55 * k, 0, 0)}, "LegR": {"r": Vector3(-0.55 * k, 0, 0)},
		}
		wings.call(pose, lerpf(0.1, deg_to_rad(48.0), k) + sin(w) * deg_to_rad(6.0) * k, deg_to_rad(14.0) * k + sin(w - 1.0) * 0.09 * k, deg_to_rad(-12.0) * k)
		return pose
	var prepare := func(t: float) -> Dictionary: return reared.call(t, ease(clampf(t / (windup * 0.45), 0.0, 1.0), 0.4))
	# Piqué ailes repliées, tenu jusqu'au sol (sa durée dépend de la distance) ; écrasement, sol et remontée sont des
	# clips à part, choisis d'après l'étape de l'ennemi (BSVolantRules::BodyClip) : ils durent ce que durent les règles
	var dive := func(_t: float) -> Dictionary:
		var pose := {
			"Frame": {"r": Vector3(-0.75, 0, 0)}, "Head": {"r": Vector3(0.45, 0, 0)},
			"Tail": {"r": Vector3(0.12, 0, 0)}, "TailTip": {"r": Vector3(0.1, 0, 0)},
			"LegL": {"r": Vector3(0.9, 0, 0)}, "LegR": {"r": Vector3(0.9, 0, 0)},
		}
		wings.call(pose, deg_to_rad(8.0), deg_to_rad(-26.0), deg_to_rad(42.0))
		return pose
	var sprawl := func(t: float, jolt: float) -> Dictionary:
		var w := t * hz * 0.35 * TAU
		var bump := exp(-t * 7.0) * sin(t * 20.0) * jolt
		var pose := {
			"Frame": {"r": Vector3(0.12 - 0.3 * bump, 0, 0.04 * sin(w)), "p": Vector3(0, 0.03 * bump, 0)},
			"Head": {"r": Vector3(-0.3 + 0.12 * sin(w * 2.0), 0.22 * sin(w), 0)},
			"Tail": {"r": Vector3(0.06, 0.2 * sin(w), 0)}, "TailTip": {"r": Vector3(0.1, 0.4 * sin(w - 1.0), 0)},
			"LegL": {"r": Vector3(0.1, 0, 0)}, "LegR": {"r": Vector3(0.1, 0, 0)},
		}
		wings.call(pose, deg_to_rad(-9.0) + sin(w) * deg_to_rad(3.0) - 0.12 * bump, deg_to_rad(12.0) + 0.08 * sin(w - 1.0), deg_to_rad(-6.0))
		# Au sol les voiles se couchent vers l'arrière au lieu de traverser les dalles
		for n: String in ["L", "R"]:
			pose["Wing" + n]["r"] += Vector3(-0.95 - 0.05 * sin(w), 0, 0)
		return pose
	var rise := func(t: float) -> Dictionary: return flight.call(t, hz * 1.8, amp * 1.1, deg_to_rad(10.0), 0.2)
	var attack := func(t: float) -> Dictionary: return _mix(reared.call(windup, 1.0), dive.call(t), smoothstep(0.0, 0.1, t))
	var crash := func(t: float) -> Dictionary: return _mix(dive.call(t), sprawl.call(t, 1.0), smoothstep(0.0, 0.09, t))
	# Frappé au sol : le corps se tasse et la tête part, les ailes restent couchées
	var ground_hit := func(t: float) -> Dictionary:
		var k := smoothstep(0.0, 0.04, t) * (1.0 - smoothstep(0.07, 0.3, t))
		var pose: Dictionary = sprawl.call(0.0, 0.0)
		for add: Array in [["Frame", Vector3(0.06, 0.16, 0.05)], ["Head", Vector3(0.45, -0.5, 0.15)], ["Tail", Vector3(-0.35, 0.3, 0)],
				["WingL", Vector3(-0.06, 0, -0.16)], ["WingR", Vector3(-0.06, 0, 0.12)]]:
			pose[add[0]]["r"] += add[1] * k
		return pose
	var hit := func(t: float) -> Dictionary:
		var k := smoothstep(0.0, 0.05, t) * (1.0 - smoothstep(0.08, 0.34, t))
		var pose := {
			"Frame": {"r": Vector3(0.35 * k, 0.15 * k, 0.28 * k), "p": Vector3(0, -0.05 * k, 0.07 * k)},
			"Head": {"r": Vector3(0.4 * k, -0.35 * k, 0)}, "Tail": {"r": Vector3(-0.45 * k, 0.2 * k, 0)}, "TailTip": {"r": Vector3(-0.5 * k, 0, 0)},
			"LegL": {"r": Vector3(-0.6 * k, 0, 0)}, "LegR": {"r": Vector3(-0.3 * k, 0, 0)},
		}
		wings.call(pose, deg_to_rad(6.0) + 0.5 * k, -0.45 * k, 0.35 * k)
		return pose
	# Mort : les ailes lâchent, il part en vrille et s'écrase sur le flanc
	var death := func(t: float) -> Dictionary:
		var k := ease(clampf(t / 0.5, 0.0, 1.0), 1.8)
		var land := exp(-maxf(t - 0.5, 0.0) * 8.0) * sin(maxf(t - 0.5, 0.0) * 22.0)
		var pose := {
			"Frame": {"r": Vector3(-0.12 * k, 0.5 * k, 0.42 * k), "p": Vector3(0, 0.05 * k + 0.05 * land, 0)},
			"Head": {"r": Vector3(-0.35 * k, 0.5 * k, 0.2 * land)},
			"Tail": {"r": Vector3(-0.1 * k, -0.4 * k, 0)}, "TailTip": {"r": Vector3(0, -0.7 * k, 0)},
			"LegL": {"r": Vector3(0.7 * k, 0, 0)}, "LegR": {"r": Vector3(-0.5 * k, 0, 0)},
			"WingL": {"r": Vector3(-1.2 * k, 0.35 * k, -0.42 * k + 0.1 * land)}, "WingTipL": {"r": Vector3(0, 0.1 * k, 0.55 * k)},
			"WingR": {"r": Vector3(-1.3 * k, -0.5 * k, -0.62 * k - 0.1 * land)}, "WingTipR": {"r": Vector3(0, -0.1 * k, -0.35 * k)},
		}
		return pose
	return {
		"idle": {"len": 2.0 / hz, "loop": true, "pose": orbit},
		"move": {"len": 2.0 / hz, "loop": true, "pose": func(t: float) -> Dictionary: return flight.call(t, hz, amp, deg_to_rad(6.0), -0.2)},
		"attack_windup": {"len": windup, "loop": false, "pose": prepare},
		"attack": {"len": 0.3, "loop": false, "pose": attack},
		"land": {"len": 0.5, "loop": false, "pose": crash},
		"grounded": {"len": 1.0 / (hz * 0.35), "loop": true, "pose": func(t: float) -> Dictionary: return sprawl.call(t, 0.0)},
		"grounded_hit": {"len": 0.32, "loop": false, "pose": ground_hit},
		"climb": {"len": 2.0 / (hz * 1.8), "loop": true, "pose": rise},
		"hit": {"len": 0.37, "loop": false, "pose": hit},
		"death": {"len": 1.0, "loop": false, "pose": death},
	}


static func _mix(a: Dictionary, b: Dictionary, k: float) -> Dictionary:
	var out := {}
	for name: String in b:
		var from: Dictionary = a.get(name, {})
		var to: Dictionary = b[name]
		out[name] = {"r": (from.get("r", Vector3.ZERO) as Vector3).lerp(to.get("r", Vector3.ZERO), k),
				"p": (from.get("p", Vector3.ZERO) as Vector3).lerp(to.get("p", Vector3.ZERO), k)}
	return out


# --- Matières ---------------------------------------------------------------------------------------------------------

func _paint(mat: String, p: Vector3, n: Vector3, shade: float, edge: float, u: float, v: float) -> Dictionary:
	var cloud: float = _b.soft(p)
	var grain: float = _b.soft(p, 9.0)
	var wear := clampf(edge * 5.0 - 0.7 + 0.7 * grain, 0.0, 1.0)
	match mat:
		"cloth", "coat":
			# Laine lourde : trame serrée, suie qui remonte de l'ourlet, piqûres de braise éteintes
			var weave := sin((p.y + (p.x + p.z) * 0.6) * 430.0) * sin((p.y - (p.x + p.z) * 0.6) * 430.0)
			var soot := smoothstep(0.75, 0.05, p.y + 0.12 * cloud)
			var base := _tint * (1.12 if mat == "cloth" else 0.78)
			if mat == "coat":
				base = base.lerp(Color(0.13, 0.15, 0.16), 0.35)
			var c := base * (1.0 + 0.16 * cloud + 0.05 * weave)
			c = c.lerp(Color(0.075, 0.068, 0.065), soot * 0.75)
			var burn := smoothstep(0.62, 0.8, _b.soft(p + Vector3(3.1, 0, 0), 3.0) + soot * 0.35)
			c = c.lerp(Color(0.045, 0.036, 0.032), burn)
			c = c.lerp(base * 1.7, wear * 0.35 * (1.0 - soot))
			return {"c": c, "r": 0.92 - 0.06 * wear, "m": 0.0, "h": 0.00025 * weave + 0.002 * cloud - 0.0015 * burn}
		"leather", "glove":
			var crease: float = 1.0 - smoothstep(0.02, 0.16, _b.cracks(p, 1.3))
			var c: Color = TINTS["leather"] * (1.0 + 0.28 * cloud) * (0.75 if mat == "glove" else 1.0)
			c = c.lerp(c * 0.45, crease * 0.8).lerp(Color(0.33, 0.24, 0.17), wear * 0.55)
			# Coutures le long des bords du tablier
			var hem := absf(minf(absf(u - 0.0), minf(absf(u - 0.5), absf(u - 1.0))) - 0.035)
			var stitch := 0.0
			if mat == "leather":
				stitch = smoothstep(0.006, 0.002, hem) * (1.0 if sin(v * 170.0) > 0.0 else 0.0)
				c = c.lerp(Color(0.42, 0.33, 0.22), stitch * 0.7)
				var splash := smoothstep(0.55, 0.72, _b.soft(p + Vector3(0, 7.0, 0), 2.2))
				c = c.lerp(Color(0.05, 0.04, 0.036), splash * 0.8)
			return {"c": c, "r": 0.62 + 0.2 * crease - 0.14 * wear, "m": 0.0, "h": -0.0016 * crease + 0.0012 * stitch + 0.0012 * grain}
		"iron", "copper":
			var iron := mat == "iron"
			var c: Color = TINTS[mat] * (1.0 + 0.22 * cloud)
			var pit := 1.0 - smoothstep(0.0, 0.12, _b.cracks(p, 1.9))
			var rust := smoothstep(0.1, 0.65, cloud + (1.0 - shade) * 0.9)
			c = c.lerp(Color(0.21, 0.105, 0.06) if iron else Color(0.115, 0.085, 0.07), rust * (0.55 if iron else 0.65))
			c = c.lerp(Color(0.5, 0.49, 0.5) if iron else Color(0.62, 0.42, 0.29), wear * 0.7)
			var scratch := smoothstep(0.93, 1.0, sin((p.x * 1.7 + p.y * 2.3 + p.z) * 130.0 + cloud * 14.0)) * (0.5 + 0.5 * grain)
			c = c.lerp(c * 1.7, scratch * 0.35)
			return {"c": c, "r": clampf(0.46 + 0.32 * rust - 0.18 * wear + 0.1 * grain, 0.2, 0.95), "m": clampf(0.88 - 0.6 * rust + 0.2 * wear, 0.0, 1.0), "h": -0.001 * pit - 0.0008 * scratch + 0.0007 * grain}
		"wood":
			var line := sin(atan2(p.x - 0.46, p.z + 0.18) * 9.0 + p.y * 3.0 + cloud * 5.0)
			var c := Color(0.17, 0.12, 0.085) * (1.0 + 0.3 * line + 0.2 * cloud)
			return {"c": c, "r": 0.78, "m": 0.0, "h": 0.0018 * line}
		"horn":
			var ring := sin(v * 70.0 + cloud * 4.0)
			var c: Color = TINTS["horn"] * (0.85 + 0.16 * ring + 0.2 * cloud)
			c = c.lerp(Color(0.45, 0.37, 0.28), smoothstep(0.55, 1.0, v) * 0.35 + wear * 0.4)
			return {"c": c, "r": 0.44 + 0.1 * ring, "m": 0.05, "h": 0.0014 * ring}
		"hide":
			# Peau de cuir épais : écailles serrées, ventre plus clair, dos noirci
			var cell: float = _b.cracks(p, 1.15)
			var seam := 1.0 - smoothstep(0.03, 0.2, cell)
			var c := _tint * (0.95 + 0.5 * smoothstep(0.1, 0.7, cell) + 0.22 * cloud)
			c = c.lerp(Color(0.25, 0.13, 0.105), clampf(-n.y, 0.0, 1.0) * 0.5)
			c = c.lerp(c * 0.4, seam * 0.75).lerp(Color(0.36, 0.28, 0.26), wear * 0.35)
			return {"c": c, "r": 0.66 - 0.16 * smoothstep(0.2, 0.7, cell) + 0.2 * seam, "m": 0.0, "h": 0.004 * smoothstep(0.02, 0.3, cell)}
		"wing":
			# Veines qui rayonnent du bord d'attaque, à peine rougies : la préparation les allume par l'effet du piqué
			var k := (u * 2.0 if u <= 0.5 else 2.0 - u * 2.0)
			var vein := 0.0
			for i in 4:
				var line := (i + 0.5) / 4.0 + 0.045 * sin(v * 5.0 + i * 2.0) + 0.05 * cloud
				vein = maxf(vein, smoothstep(0.016 * (1.15 - v), 0.002 * (1.15 - v), absf(k - line)))
				var fork := line + (v - 0.45) * (0.13 if i % 2 == 0 else -0.13)
				if v > 0.45:
					vein = maxf(vein, 0.7 * smoothstep(0.012, 0.002, absf(k - fork)))
			var c: Color = TINTS["wing"] * (1.0 + 0.35 * cloud + 0.1 * grain)
			c = c.lerp(Color(0.075, 0.045, 0.05), smoothstep(0.7, 0.0, v) * 0.7)
			c = c.lerp(Color(0.3, 0.13, 0.095), smoothstep(0.72, 1.0, v) * 0.55)
			c = c.lerp(Color(0.27, 0.065, 0.05), vein * 0.6)
			return {"c": c, "r": 0.74 - 0.1 * vein, "m": 0.0, "h": 0.003 * vein + 0.0014 * grain, "e": EMBER * (vein * 0.09)}
		"nacre", "nacre_dim":
			var swirl := 0.5 + 0.5 * sin(p.y * 46.0 + cloud * 9.0 + atan2(p.x - 0.46, p.z + 0.18) * 2.0)
			var c := NACRE.lerp(Color(0.55, 0.78, 0.86), (1.0 - swirl) * 0.7).lerp(Color(1.0, 0.9, 0.93), maxf(cloud, 0.0) * 0.4)
			return {"c": c, "r": 0.2, "m": 0.0, "h": 0.0015 * swirl, "e": c * (lerpf(0.28, 0.75, swirl) if mat == "nacre" else 0.13)}
		"ember":
			var core := clampf(1.0 - absf(v - 0.5) * 1.4, 0.0, 1.0)
			return {"c": Color(0.9, 0.25, 0.12), "r": 0.3, "m": 0.0, "h": 0.0, "e": (EMBER * 0.55).lerp(Color(0.95, 0.17, 0.06), core * core * 0.45)}
	return {"c": Color(0.02, 0.02, 0.022), "r": 0.95, "m": 0.0, "h": 0.0}
