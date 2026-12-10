extends Node3D
## Mort en éclats d'un boss (2026-12-10, demande de Juan David pour l'Astrarique : « exploser en mille morceaux, pas
## en feu, une explosion de type Faille qui va avec ses couleurs »). Présentation seule (ADR-0005) : rien ne touche la
## simulation, aucun tirage de hasard de jeu (les directions viennent d'un hachage du rang du morceau).
##
## Le maillage du modèle est découpé en vrais morceaux rigides (un par os de `pieces`, le reste forme le corps) : un
## os déplacé seul étirait la peau en grande nappe. Chaque triangle suit l'attache dominante de ses sommets, rattachée
## au morceau de son plus proche ancêtre listé. Le découpage tourne dans un fil de travail dès la mort (`prepare`),
## pendant le spasme du clip `death` ; à l'éclatement (`burst`, `at_s` secondes plus tard, boss_model.gd) :
## - le modèle animé est caché, les morceaux partent : vitesse vers l'extérieur et vers le haut, rotation, gravité,
##   rebonds au sol, puis restent couchés ;
## - le corps (`body_bone`, avec le cœur) tombe lourdement : impact au sol (son, poussière, secousse) ;
## - des éclats (métal bronze et cristal violet lumineux) jaillissent du cœur et retombent ;
## - souffle de la Faille en planches animées (`fx`), éclair de lumière violette, secousse.
## Les morceaux restent posés au sol, sans s'enfoncer (Juan David, 2026-12-10 : « vrais débris physiques »), chacun
## sur une cicatrice de Faille violette lumineuse (`assets/shaders/fx_rift_scar.gdshader`) ; ils partent avec l'arène.
## Réglages : bosses.json > <boss> > model > shatter.
##
## Exemple :
##   var shatter := BossShatter.install(modele, cfg_shatter)   # à la mort : lance le découpage
##   shatter.burst()          # au sommet du spasme

const Fx := preload("res://src/core/fx.gd")
const SCAR_SHADER := preload("res://assets/shaders/fx_rift_scar.gdshader")

## Valeurs par défaut (un bloc partiel garde un rendu correct).
const DEFAULTS := {
	"at_s": 1.3, "color": "#A45CFF", "metal_color": "#4A3A2C",
	"pieces": [], "body_bone": "hover",
	"piece_speed": [3.0, 7.0], "piece_up": [3.0, 7.5], "piece_spin_deg": [200.0, 720.0],
	"body_up": 1.5, "gravity": 16.0, "bounce": 0.32, "friction": 0.55,
	"shards": 120, "glow_share": 0.35, "shard_size": [0.08, 0.26], "shard_speed": [4.0, 12.0],
	"shard_up": [2.0, 9.0], "glow_energy": 4.0, "glow_fade_s": 2.5,
	"fx": "boss_shatter", "fx_size": 2.0, "flash_energy": 10.0, "flash_range": 16.0, "flash_s": 0.7,
	"shake": 0.9, "land_shake": 0.6, "sound": "impact_faille", "sound_2": "rift_close", "land_sound": "boss_slam",
	"scar_energy": 1.2, "scar_body_m": 3.2, "scar_piece_k": 0.9, "scar_pulse_hz": 0.35, "scar_fade_s": 0.6,
}

var cfg := DEFAULTS.duplicate()
## Hauteur du sol (m, monde) sous la dépouille.
var ground_y := 0.0
var _model: Node3D
var _skeleton: Skeleton3D
var _skinned: Array = []   # MeshInstance3D du modèle (cachés à l'éclatement)
var _surfaces: Array = []   # {material, bind_bone}
var _task := -1
var _split: Array = []   # résultat du fil, par surface (split_surface)
var _group_bone: Array = []   # groupe -> os du squelette (0 = corps)
var _active := false
var _pieces: Array = []   # {node, xf (monde), pos, vel, axis, spin, rest_m, body, landed, rest}
var _shards: Array = []   # MultiMeshInstance3D (métal, cristal)
var _shard_state: Array = []   # par maillage : Array de {pos, vel, rest, basis, size, axis, spin}
var _glow_mat: StandardMaterial3D
var _glow_left := 0.0
var _scar_n := 0


## Pose le nœud sous `model` (boss_model.gd) et lance le découpage (null sans squelette). `p_cfg` : bloc `shatter`.
static func install(model: Node3D, p_cfg: Dictionary) -> Node:
	var sk := model.find_children("*", "Skeleton3D", true, false)
	if sk.is_empty():
		return null
	var node: Node3D = load("res://src/vfx/boss_shatter.gd").new()
	node.name = "BossShatter"
	node.call("configure", p_cfg)
	model.add_child(node)
	node.call("prepare", model, sk[0])
	return node


## Fusionne `p_cfg` avec DEFAULTS (clés en `_` ignorées).
func configure(p_cfg: Dictionary) -> void:
	cfg = DEFAULTS.duplicate()
	for key: String in p_cfg:
		if not key.begins_with("_"):
			cfg[key] = p_cfg[key]


## Hachage déterministe 0..1 (rang `i`, canal `k`) : directions et tailles sans tirage de hasard de jeu.
static func h(i: int, k: int) -> float:
	var x := sin(float(i) * 12.9898 + float(k) * 78.233) * 43758.5453
	return x - floor(x)


## Vitesse de départ d'un morceau situé à `offset` (m, monde) du cœur : vers l'extérieur (horizontal) et vers le
## haut, dans les bornes `speed` et `up` ; un morceau pile au-dessus du cœur part dans une direction tirée de `seed`.
static func launch_velocity(offset: Vector3, seed: int, speed: Array, up: Array) -> Vector3:
	var flat := Vector3(offset.x, 0.0, offset.z)
	if flat.length() < 0.05:
		var a := h(seed, 1) * TAU
		flat = Vector3(cos(a), 0.0, sin(a))
	var out := flat.normalized().rotated(Vector3.UP, (h(seed, 2) - 0.5) * 0.9)
	var s := lerpf(float(speed[0]), float(speed[1]), h(seed, 3))
	var u := lerpf(float(up[0]), float(up[1]), h(seed, 4))
	return out * s + Vector3.UP * u


## Un pas de chute (logique pure, testée) : gravité, rebond amorti et frottement au sol. `state` = {pos, vel, rest}
## modifié en place ; renvoie vrai à chaque contact avec le sol (`floor_y` = sol + rayon de repos).
static func step(state: Dictionary, delta: float, gravity: float, floor_y: float, bounce: float, friction: float) -> bool:
	if bool(state.get("rest", false)):
		return false
	var vel: Vector3 = state["vel"]
	var pos: Vector3 = state["pos"]
	vel.y -= gravity * delta
	pos += vel * delta
	var hit := false
	if pos.y <= floor_y:
		pos.y = floor_y
		hit = vel.y < 0.0
		vel.y = -vel.y * bounce
		vel.x *= friction
		vel.z *= friction
		if absf(vel.y) < 0.6 and Vector2(vel.x, vel.z).length() < 0.3:
			vel = Vector3.ZERO
			state["rest"] = true
	state["pos"] = pos
	state["vel"] = vel
	return hit


## Morceau (groupe) de chaque os : 1 + rang de l'os dans `piece_bones` s'il y est, sinon celui de son plus proche
## ancêtre listé, sinon 0 (le corps). `parents[i]` = parent de l'os i (-1 à la racine). Logique pure, testée.
static func groups_of(parents: PackedInt32Array, piece_bones: Array) -> PackedInt32Array:
	var out := PackedInt32Array()
	out.resize(parents.size())
	for b in parents.size():
		var g := 0
		var cur := b
		while cur >= 0:
			var at := piece_bones.find(cur)
			if at >= 0:
				g = at + 1
				break
			cur = parents[cur]
		out[b] = g
	return out


## Découpe une surface (fil de travail) : chaque triangle va au groupe de l'attache dominante de ses sommets (celle
## d'au moins deux sommets, sinon celle du premier) ; ses sommets sont exprimés dans l'espace de cette attache (pose
## de liaison), pour être replacés d'un seul produit matriciel par attache à l'éclatement.
## `bind_group[j]` = groupe de l'attache j, `bind_pose[j]` = sa pose de liaison. Renvoie {groupe: {binds: {attache:
## {verts, normals, uvs}}, order: [Vector2i(attache, rang)]}}.
static func split_surface(arrays: Array, bind_group: PackedInt32Array, bind_pose: Array) -> Dictionary:
	var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	var normals: PackedVector3Array = arrays[Mesh.ARRAY_NORMAL] if arrays[Mesh.ARRAY_NORMAL] != null else PackedVector3Array()
	var uvs: PackedVector2Array = arrays[Mesh.ARRAY_TEX_UV] if arrays[Mesh.ARRAY_TEX_UV] != null else PackedVector2Array()
	var index: PackedInt32Array = arrays[Mesh.ARRAY_INDEX] if arrays[Mesh.ARRAY_INDEX] != null else PackedInt32Array()
	var bones: PackedInt32Array = arrays[Mesh.ARRAY_BONES] if arrays[Mesh.ARRAY_BONES] != null else PackedInt32Array()
	var weights: PackedFloat32Array = arrays[Mesh.ARRAY_WEIGHTS] if arrays[Mesh.ARRAY_WEIGHTS] != null else PackedFloat32Array()
	var out := {}
	if verts.is_empty() or bones.is_empty():
		return out
	var per := bones.size() / verts.size()
	var dom := PackedInt32Array()
	dom.resize(verts.size())
	for v in verts.size():
		var best := 0
		var best_w := -1.0
		for k in per:
			if weights[v * per + k] > best_w:
				best_w = weights[v * per + k]
				best = bones[v * per + k]
		dom[v] = best
	var tri_count := index.size() / 3 if not index.is_empty() else verts.size() / 3
	var remap := {}
	for t in tri_count:
		var a := index[t * 3] if not index.is_empty() else t * 3
		var b := index[t * 3 + 1] if not index.is_empty() else t * 3 + 1
		var c := index[t * 3 + 2] if not index.is_empty() else t * 3 + 2
		var bind := dom[a] if dom[a] == dom[b] or dom[a] == dom[c] else (dom[b] if dom[b] == dom[c] else dom[a])
		var g := bind_group[bind] if bind < bind_group.size() else 0
		if not out.has(g):
			out[g] = {"binds": {}, "order": []}
		var grp: Dictionary = out[g]
		if not (grp["binds"] as Dictionary).has(bind):
			grp["binds"][bind] = {"verts": PackedVector3Array(), "normals": PackedVector3Array(),
					"uvs": PackedVector2Array()}
		var seg: Dictionary = grp["binds"][bind]
		var pose: Transform3D = bind_pose[bind] if bind < bind_pose.size() else Transform3D.IDENTITY
		for id: int in [a, b, c]:
			var key := Vector3i(g, bind, id)
			if not remap.has(key):
				remap[key] = (seg["verts"] as PackedVector3Array).size()
				seg["verts"].append(pose * verts[id])
				seg["normals"].append(pose.basis * normals[id] if not normals.is_empty() else Vector3.UP)
				seg["uvs"].append(uvs[id] if not uvs.is_empty() else Vector2.ZERO)
			grp["order"].append(Vector2i(bind, int(remap[key])))
	return out


## Lance le découpage du modèle `model` (squelette `sk`) dans un fil de travail.
func prepare(model: Node3D, sk: Skeleton3D) -> void:
	_model = model
	_skeleton = sk
	var piece_bones: Array = []
	for n: String in cfg["pieces"]:
		piece_bones.append(sk.find_bone(n))
	var parents := PackedInt32Array()
	for b in sk.get_bone_count():
		parents.append(sk.get_bone_parent(b))
	var groups := groups_of(parents, piece_bones)
	_group_bone = [maxi(sk.find_bone(str(cfg["body_bone"])), 0)]
	for b: int in piece_bones:
		_group_bone.append(maxi(b, 0))
	var jobs: Array = []
	for mi: Node in sk.find_children("*", "MeshInstance3D", true, false):
		var inst := mi as MeshInstance3D
		if inst.skin == null or not (inst.mesh is ArrayMesh) or not inst.visible:
			continue
		_skinned.append(inst)
		var bind_group := PackedInt32Array()
		var bind_pose: Array = []
		var bind_bone := PackedInt32Array()
		for j in inst.skin.get_bind_count():
			var bone := inst.skin.get_bind_bone(j)
			if bone < 0:
				bone = sk.find_bone(inst.skin.get_bind_name(j))
			bind_bone.append(bone)
			bind_group.append(groups[bone] if bone >= 0 else 0)
			bind_pose.append(inst.skin.get_bind_pose(j))
		for s in inst.mesh.get_surface_count():
			_surfaces.append({"material": inst.get_active_material(s), "bind_bone": bind_bone})
			jobs.append([inst.mesh.surface_get_arrays(s), bind_group, bind_pose])
	_split.resize(jobs.size())
	if jobs.is_empty():
		return
	_task = WorkerThreadPool.add_group_task(func(i: int) -> void:
		_split[i] = split_surface(jobs[i][0], jobs[i][1], jobs[i][2]), jobs.size())


## Fait éclater le boss (une seule fois).
func burst() -> void:
	if _active or _skeleton == null or not is_inside_tree():
		return
	_active = true
	if _task >= 0:
		WorkerThreadPool.wait_for_group_task_completion(_task)
		_task = -1
	var sk := _skeleton
	var center := _bone_world(int(_group_bone[0])).origin
	var chunks := _build_chunks()
	if not chunks.is_empty():
		for inst: MeshInstance3D in _skinned:
			inst.visible = false
	for g: int in chunks:
		var mi := chunks[g] as MeshInstance3D
		var xf := mi.global_transform
		var body := g == 0
		var aabb := mi.mesh.get_aabb()
		var scale_k := xf.basis.get_scale().y
		var seed := 31 + g * 7
		var spin := deg_to_rad(lerpf(float(cfg["piece_spin_deg"][0]), float(cfg["piece_spin_deg"][1]), h(seed, 5)))
		var mid := xf * aabb.get_center()
		_pieces.append({"node": mi, "xf": xf, "pos": xf.origin, "rest": false, "body": body, "landed": false,
				"vel": Vector3.UP * float(cfg["body_up"]) if body
						else launch_velocity(mid - center, seed, cfg["piece_speed"], cfg["piece_up"]),
				"axis": Vector3(1.0, 0.0, 0.3).normalized() if body
						else Vector3(h(seed, 6) - 0.5, h(seed, 7) - 0.5, h(seed, 8) - 0.5).normalized(),
				"spin": deg_to_rad(30.0) if body else spin,
				"size": aabb.size.length() * scale_k,
				# Repos : le bas du corps touche le sol ; un morceau se couche à une fraction de sa taille
				"rest_m": maxf(-aabb.position.y * scale_k, 0.2) if body
						else maxf(aabb.size.length() * scale_k * 0.12, 0.06)})
	var color := Color(str(cfg["color"]))
	_spawn_shards(center, color)
	_flash(center, color)
	Fx.flipbook(_fx_parent(), str(cfg["fx"]), center, Vector3.UP, color, float(cfg["fx_size"]))
	Fx.ring(_fx_parent(), Vector3(center.x, ground_y + 0.05, center.z), 5.0, Color(color, 0.9), 0.5)
	_shake(float(cfg["shake"]))
	_sound(str(cfg["sound"]), center)
	_sound(str(cfg["sound_2"]), center)


## Nombre de morceaux en vol ou au sol (tests, mesures).
func piece_count() -> int:
	return _pieces.size()


func _process(delta: float) -> void:
	if not _active:
		return
	var gravity := float(cfg["gravity"])
	var bounce := float(cfg["bounce"])
	var friction := float(cfg["friction"])
	var moving := false
	for p: Dictionary in _pieces:
		if bool(p["rest"]):
			continue
		moving = true
		var hit := step(p, delta, gravity, ground_y + float(p["rest_m"]), bounce, friction)
		var xf: Transform3D = p["xf"]
		xf.basis = Basis(p["axis"], float(p["spin"]) * delta) * xf.basis
		if hit:
			p["spin"] = float(p["spin"]) * 0.45
		xf.origin = p["pos"]
		p["xf"] = xf
		(p["node"] as Node3D).global_transform = xf
		if hit and bool(p["body"]) and not bool(p["landed"]):
			p["landed"] = true
			_land(xf.origin)
		if bool(p["rest"]) and not bool(p["body"]):
			scar(xf.origin, float(p["size"]) * float(cfg["scar_piece_k"]))
	# Tout est posé et les éclats éteints : plus rien à calculer, les débris restent tels quels
	if not _step_shards(delta, gravity, bounce, friction) and not moving:
		set_process(false)


## Pose une cicatrice de Faille au sol sous `at` (rayon `radius` m) : apparition douce, puis lueur qui pulse et reste.
func scar(at: Vector3, radius: float) -> MeshInstance3D:
	if radius <= 0.05 or not is_inside_tree():
		return null
	var quad := QuadMesh.new()
	quad.size = Vector2.ONE * radius * 2.0
	quad.orientation = PlaneMesh.FACE_Y
	var mat := ShaderMaterial.new()
	mat.shader = SCAR_SHADER
	mat.set_shader_parameter("tint", Color(str(cfg["color"])))
	mat.set_shader_parameter("energy", float(cfg["scar_energy"]))
	mat.set_shader_parameter("pulse_hz", float(cfg["scar_pulse_hz"]))
	mat.set_shader_parameter("seed", h(_scar_n, 21) * 10.0)
	mat.set_shader_parameter("fade", 0.0)
	var mi := MeshInstance3D.new()
	mi.mesh = quad
	mi.material_override = mat
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mi.name = "Cicatrice%d" % _scar_n
	mi.top_level = true
	add_child(mi)
	# Légèrement au-dessus du sol, un cran par marque : deux marques qui se chevauchent ne scintillent pas
	mi.global_position = Vector3(at.x, ground_y + 0.02 + 0.002 * float(_scar_n % 8), at.z)
	mi.rotate_y(h(_scar_n, 22) * TAU)
	_scar_n += 1
	mi.create_tween().tween_property(mat, "shader_parameter/fade", 1.0, float(cfg["scar_fade_s"]))
	return mi


## Morceaux rigides (MeshInstance3D par groupe) placés à la pose de l'éclatement.
func _build_chunks() -> Dictionary:
	var sk := _skeleton
	var chunks := {}
	for si in _surfaces.size():
		var surf: Dictionary = _surfaces[si]
		var bind_bone: PackedInt32Array = surf["bind_bone"]
		var parts: Dictionary = _split[si] if _split[si] is Dictionary else {}
		for g: int in parts:
			var grp: Dictionary = parts[g]
			var group_inv := sk.get_bone_global_pose(int(_group_bone[g])).affine_inverse()
			var v := PackedVector3Array()
			var n := PackedVector3Array()
			var uv := PackedVector2Array()
			var offset := {}
			for bind: int in grp["binds"]:
				var seg: Dictionary = grp["binds"][bind]
				var bone := bind_bone[bind] if bind < bind_bone.size() else 0
				var m := group_inv * sk.get_bone_global_pose(maxi(bone, 0))
				offset[bind] = v.size()
				v.append_array(m * (seg["verts"] as PackedVector3Array))
				n.append_array(Transform3D(m.basis, Vector3.ZERO) * (seg["normals"] as PackedVector3Array))
				uv.append_array(seg["uvs"])
			var idx := PackedInt32Array()
			for o: Vector2i in grp["order"]:
				idx.append(int(offset[o.x]) + o.y)
			if idx.is_empty():
				continue
			var arrays := []
			arrays.resize(Mesh.ARRAY_MAX)
			arrays[Mesh.ARRAY_VERTEX] = v
			arrays[Mesh.ARRAY_NORMAL] = n
			arrays[Mesh.ARRAY_TEX_UV] = uv
			arrays[Mesh.ARRAY_INDEX] = idx
			if not chunks.has(g):
				var mi := MeshInstance3D.new()
				mi.mesh = ArrayMesh.new()
				mi.name = "Morceau%d" % g
				mi.top_level = true
				add_child(mi)
				mi.global_transform = _bone_world(int(_group_bone[g]))
				chunks[g] = mi
			var mesh := (chunks[g] as MeshInstance3D).mesh as ArrayMesh
			mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
			mesh.surface_set_material(mesh.get_surface_count() - 1, surf["material"])
	return chunks


# --- Éclats ---------------------------------------------------------------------------------------------------------

func _spawn_shards(center: Vector3, color: Color) -> void:
	var total := int(float(cfg["shards"]) * [0.35, 0.7, 1.0][clampi(_quality(), 0, 2)])
	var glow_n := int(float(total) * float(cfg["glow_share"]))
	var metal := StandardMaterial3D.new()
	metal.albedo_color = Color(str(cfg["metal_color"]))
	metal.metallic = 0.7
	metal.roughness = 0.45
	_glow_mat = StandardMaterial3D.new()
	_glow_mat.albedo_color = color.darkened(0.35)
	_glow_mat.emission_enabled = true
	_glow_mat.emission = color
	_glow_mat.emission_energy_multiplier = float(cfg["glow_energy"])
	_glow_left = float(cfg["glow_fade_s"])
	var counts := [total - glow_n, glow_n]
	var mats := [metal, _glow_mat]
	for g in 2:
		var mesh := PrismMesh.new()
		mesh.size = Vector3(0.6, 1.0, 0.35)
		mesh.material = mats[g]
		var mm := MultiMesh.new()
		mm.transform_format = MultiMesh.TRANSFORM_3D
		mm.mesh = mesh
		mm.instance_count = int(counts[g])
		var mmi := MultiMeshInstance3D.new()
		mmi.multimesh = mm
		mmi.name = "Eclats%d" % g
		mmi.top_level = true
		add_child(mmi)
		mmi.global_transform = Transform3D.IDENTITY
		var states: Array = []
		for i in mm.instance_count:
			var seed := 1000 + g * 500 + i
			var size := lerpf(float(cfg["shard_size"][0]), float(cfg["shard_size"][1]), h(seed, 9))
			var off := Vector3(h(seed, 10) - 0.5, h(seed, 11) - 0.5, h(seed, 12) - 0.5) * 1.2
			var b := Basis(Vector3(h(seed, 13) - 0.5, h(seed, 14), h(seed, 15) - 0.5).normalized(), h(seed, 16) * TAU)
			var s := {"pos": center + off, "rest": false, "basis": b.scaled(Vector3.ONE * size), "size": size,
					"vel": launch_velocity(off, seed, cfg["shard_speed"], cfg["shard_up"]),
					"axis": Vector3(h(seed, 17) - 0.5, h(seed, 18) - 0.5, h(seed, 19) - 0.5).normalized(),
					"spin": lerpf(4.0, 14.0, h(seed, 20))}
			states.append(s)
			mm.set_instance_transform(i, Transform3D(s["basis"], s["pos"]))
		_shards.append(mmi)
		_shard_state.append(states)


## Fait avancer les éclats ; renvoie vrai tant qu'un éclat bouge ou que la lueur baisse.
func _step_shards(delta: float, gravity: float, bounce: float, friction: float) -> bool:
	var busy := false
	for g in _shards.size():
		var mm := (_shards[g] as MultiMeshInstance3D).multimesh
		var states: Array = _shard_state[g]
		for i in states.size():
			var s: Dictionary = states[i]
			if bool(s["rest"]):
				continue
			busy = true
			step(s, delta, gravity, ground_y + float(s["size"]) * 0.3, bounce, friction)
			if not bool(s["rest"]):
				s["basis"] = Basis(s["axis"], float(s["spin"]) * delta) * (s["basis"] as Basis)
			mm.set_instance_transform(i, Transform3D(s["basis"], s["pos"]))
	if _glow_mat != null and _glow_left > 0.0:
		_glow_left = maxf(_glow_left - delta, 0.0)
		var k := _glow_left / maxf(float(cfg["glow_fade_s"]), 0.01)
		_glow_mat.emission_energy_multiplier = float(cfg["glow_energy"]) * (0.15 + 0.85 * k)
		busy = true
	return busy


# --- Outils ---------------------------------------------------------------------------------------------------------

func _bone_world(bone: int) -> Transform3D:
	return _skeleton.global_transform * _skeleton.get_bone_global_pose(maxi(bone, 0))


## Parent des effets ponctuels : le nœud des dépouilles (parent du modèle), sinon ce nœud.
func _fx_parent() -> Node:
	return _model.get_parent() if _model != null and _model.get_parent() != null else self


func _land(at: Vector3) -> void:
	var foot := Vector3(at.x, ground_y + 0.05, at.z)
	Fx.ground_hit(_fx_parent(), foot, 3.2, Color(str(cfg["metal_color"])).lightened(0.3), 0.5)
	Fx.flipbook(_fx_parent(), "death", foot + Vector3.UP * 0.25, Vector3.UP, Color(str(cfg["color"])), 1.6)
	_shake(float(cfg["land_shake"]))
	_sound(str(cfg["land_sound"]), at)
	scar(at, float(cfg["scar_body_m"]))


func _flash(at: Vector3, color: Color) -> void:
	var fb := get_tree().root.get_node_or_null("Feedback")
	var k := float(fb.call("flash_strength", false)) if fb != null and fb.has_method("flash_strength") else 1.0
	if k <= 0.0:
		return
	var light := OmniLight3D.new()
	light.light_color = color
	light.omni_range = float(cfg["flash_range"])
	light.light_energy = float(cfg["flash_energy"]) * k
	light.shadow_enabled = false
	light.top_level = true
	add_child(light)
	light.global_position = at + Vector3.UP * 0.5
	var t := light.create_tween()
	t.tween_property(light, "light_energy", 0.0, float(cfg["flash_s"])).set_ease(Tween.EASE_OUT) \
			.set_trans(Tween.TRANS_EXPO)
	t.tween_callback(light.queue_free)


func _shake(amount: float) -> void:
	var fb := get_tree().root.get_node_or_null("Feedback")
	if fb != null and amount > 0.0:
		fb.call("shake", amount)


func _sound(event: String, at: Vector3) -> void:
	var audio := get_tree().root.get_node_or_null("Audio")
	if audio != null and event != "":
		audio.call("play", event, at)


func _quality() -> int:
	var fb := get_tree().root.get_node_or_null("Feedback")
	return int(fb.call("fx_quality")) if fb != null and fb.has_method("fx_quality") else 2


func _exit_tree() -> void:
	if _task >= 0:
		WorkerThreadPool.wait_for_group_task_completion(_task)
		_task = -1
