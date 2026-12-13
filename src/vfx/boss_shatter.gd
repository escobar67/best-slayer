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
## Les morceaux restent posés au sol, sans s'enfoncer (Juan David, 2026-12-10 : « vrais débris physiques »), puis
## s'évaporent (`vanish`, 2026-12-11 : aucun corps ne reste toute la partie). Plus de cicatrice peinte au sol sous les débris (Juan David, 2026-12-10 : zones au sol et
## éclairs « en racine » bannis) : seule une vraie lumière violette, faible, reste sous le corps (`residue_*`).
## Mode `keep_body` (Grand Recycleur, 2026-12-10 : « les 2 rouages sont propulsés de son corps, ses deux bras se
## détachent ») : seuls les morceaux listés partent ; le reste du maillage reste skinné et continue le clip `death`
## (chute en arrière), sans les triangles arrachés. Options communes, toutes dans le même bloc :
## - `piece_boost` : multiplicateur de vitesse par os (les rouages partent loin) ;
## - `smoke` : fumée qui s'échappe d'os (moignons, four) pendant une fenêtre de temps ;
## - `crater` : trou au sol (`fx_crater.gdshader`) et onde de choc au choc final ;
## - `lights_off` : toutes les lumières du modèle (émission, surcouche, lampes) clignotent puis s'éteignent ;
## - `chain_ground` : la chaîne retombe et se couche sur le sol en vraie corde (chaine_au_sol.gd, Verlet + sol) ;
## - `puddle` : ventre qui éclate, flaque visqueuse qui s'étale sous le corps (`fx_acid_puddle.gdshader`) ;
## - `vanish` : le corps et ses débris s'évaporent peu à peu (dissolution d'enemy_dissolve.gd, fumée), puis sont libérés.
## Les temps de `smoke`, `crater` et `vanish` partent du début de la mort (pose du nœud).
## Réglages : bosses.json > <boss> > model > shatter.
##
## Exemple :
##   var shatter := BossShatter.install(modele, cfg_shatter)   # à la mort : lance le découpage
##   shatter.burst()          # au sommet du spasme

const Fx := preload("res://src/core/fx.gd")
const CRATER_SHADER := preload("res://assets/shaders/fx_crater.gdshader")
const PUDDLE_SHADER := preload("res://assets/shaders/fx_acid_puddle.gdshader")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const ShockwaveFx := preload("res://src/vfx/shockwave_fx.gd")
const ChaineAuSol := preload("res://src/vfx/chaine_au_sol.gd")
const EnemyDissolve := preload("res://src/vfx/enemy_dissolve.gd")
const GameData := preload("res://src/core/game_data.gd")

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
	"keep_body": false, "piece_boost": {}, "smoke": [], "crater": {}, "puddle": {}, "vanish": {},
	"lights_off": {}, "chain_ground": {},
	"residue_energy": 0.6, "residue_range": 5.0, "residue_fade_s": 2.0,
	# Morceaux en vrais corps rigides (Jolt) : ils se couchent sur une face au lieu de rester sur une pointe
	# (Juan David, 2026-12-13 : « carrément buggé »). Masse totale répartie au volume, en kg.
	"rigid": true, "piece_mass": 400.0, "piece_damp": [0.05, 0.6],
}
## Calque physique propre aux débris : ils ne touchent que leur sol et ne gênent ni héros, ni ennemis, ni tirs.
const DEBRIS_LAYER := 1 << 19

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
var _t := 0.0   # temps depuis la mort (pose du nœud)
var _arrays: Array = []   # tableaux d'origine de chaque surface (mode keep_body)
var _surf_of: Array = []   # surface -> [MeshInstance3D, rang de surface]
var _smoke_left: Array = []
var _crater_done := false
var _puddle_done := false
var _lights: Array = []   # [matériau, énergie d'origine] (lights_off)
var _lights_done := false
var _vanish_mats: Array = []
var _vanish_t := -1.0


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
## {verts, normals, uvs}}, order: [Vector2i(attache, rang)], src: indices d'origine des sommets de ses triangles}}.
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
			out[g] = {"binds": {}, "order": [], "src": []}
		var grp: Dictionary = out[g]
		# Tableau (référence) : un PackedInt32Array lu dans un dictionnaire est une copie, l'ajout serait perdu
		(grp["src"] as Array).append_array([a, b, c])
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
	if (cfg["pieces"] as Array).is_empty():
		_group_bone = [maxi(sk.find_bone(str(cfg["body_bone"])), 0)]
		return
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
			var arrays := inst.mesh.surface_get_arrays(s)
			_arrays.append(arrays)
			_surf_of.append([inst, s])
			jobs.append([arrays, bind_group, bind_pose])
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
	var keep := bool(cfg["keep_body"])
	# Sans morceau listé (Crapaud, Contremaître) : seuls les effets minutés jouent, le maillage reste intact
	var chunks := _build_chunks(keep) if not (cfg["pieces"] as Array).is_empty() else {}
	if keep and not chunks.is_empty():
		_strip_body()
	elif not chunks.is_empty():
		for inst: MeshInstance3D in _skinned:
			inst.visible = false
	for g: int in chunks:
		var mi := chunks[g] as MeshInstance3D
		var xf := mi.global_transform
		var body := g == 0
		var aabb := mi.mesh.get_aabb()
		var scale_k := xf.basis.get_scale().y
		var seed := 31 + g * 7
		var boost := float((cfg["piece_boost"] as Dictionary).get(_skeleton.get_bone_name(int(_group_bone[g])), 1.0))
		var spin := deg_to_rad(lerpf(float(cfg["piece_spin_deg"][0]), float(cfg["piece_spin_deg"][1]), h(seed, 5)))
		var mid := xf * aabb.get_center()
		_pieces.append({"node": mi, "xf": xf, "pos": xf.origin, "rest": false, "body": body, "landed": false,
				"vel": Vector3.UP * float(cfg["body_up"]) if body
						else launch_velocity(mid - center, seed, cfg["piece_speed"], cfg["piece_up"]) * boost,
				"axis": Vector3(1.0, 0.0, 0.3).normalized() if body
						else Vector3(h(seed, 6) - 0.5, h(seed, 7) - 0.5, h(seed, 8) - 0.5).normalized(),
				"spin": deg_to_rad(30.0) if body else spin,
				"size": aabb.size.length() * scale_k,
				# Repos : le bas du corps touche le sol ; un morceau se couche à une fraction de sa taille
				"rest_m": maxf(-aabb.position.y * scale_k, 0.2) if body
						else maxf(aabb.size.length() * scale_k * 0.12, 0.06)})
	if bool(cfg["rigid"]) and not _pieces.is_empty():
		_make_rigid()
	var color := Color(str(cfg["color"]))
	if int(cfg["shards"]) > 0:
		_spawn_shards(center, color)
	if float(cfg["flash_energy"]) > 0.0:
		_flash(center, color)
	if str(cfg["fx"]) != "":
		Fx.flipbook(_fx_parent(), str(cfg["fx"]), center, Vector3.UP, color, float(cfg["fx_size"]))
		Fx.ring(_fx_parent(), Vector3(center.x, ground_y + 0.05, center.z), 5.0, Color(color, 0.9), 0.5)
	_shake(float(cfg["shake"]))
	_sound(str(cfg["sound"]), center)
	_sound(str(cfg["sound_2"]), center)


## Nombre de morceaux en vol ou au sol (tests, mesures).
func piece_count() -> int:
	return _pieces.size()


func _process(delta: float) -> void:
	_t += delta
	var timed := _timed(delta)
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
		if p.has("rb"):
			var rb := p["rb"] as RigidBody3D
			if not is_instance_valid(rb) or rb.sleeping:
				p["rest"] = true
			continue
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
	# Tout est posé et les éclats éteints : plus rien à calculer, les débris restent tels quels
	if not _step_shards(delta, gravity, bounce, friction) and not moving and not timed:
		set_process(false)


## Lueur violette qui reste sous le corps posé (vraie lumière, rien de peint au sol) : elle monte puis se stabilise.
func residue_light(at: Vector3) -> OmniLight3D:
	if not is_inside_tree():
		return null
	var light := OmniLight3D.new()
	light.name = "LueurFaille"
	light.light_color = Color(str(cfg["color"]))
	light.omni_range = float(cfg["residue_range"])
	light.light_energy = 0.0
	light.shadow_enabled = false
	light.top_level = true
	add_child(light)
	light.global_position = Vector3(at.x, ground_y + 0.9, at.z)
	light.create_tween().tween_property(light, "light_energy", float(cfg["residue_energy"]), float(cfg["residue_fade_s"]))
	return light


## Morceaux rigides (MeshInstance3D par groupe) placés à la pose de l'éclatement.
func _build_chunks(skip_body := false) -> Dictionary:
	var sk := _skeleton
	var chunks := {}
	for si in _surfaces.size():
		var surf: Dictionary = _surfaces[si]
		var bind_bone: PackedInt32Array = surf["bind_bone"]
		var parts: Dictionary = _split[si] if _split[si] is Dictionary else {}
		for g: int in parts:
			if skip_body and g == 0:
				continue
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


## Chaque morceau devient un RigidBody3D (enveloppe convexe de son maillage) lancé avec la vitesse et la rotation
## prévues, sur un sol invisible à `ground_y` (calque DEBRIS_LAYER seul). Il roule, bascule et se couche à plat.
func _make_rigid() -> void:
	var floor_body := StaticBody3D.new()
	floor_body.name = "SolDebris"
	floor_body.top_level = true
	floor_body.collision_layer = DEBRIS_LAYER
	floor_body.collision_mask = 0
	var floor_shape := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3(400.0, 2.0, 400.0)
	floor_shape.shape = box
	floor_body.add_child(floor_shape)
	add_child(floor_body)
	floor_body.global_position = Vector3(_model.global_position.x if _model else 0.0, ground_y - 1.0,
			_model.global_position.z if _model else 0.0)
	var mat := PhysicsMaterial.new()
	mat.bounce = float(cfg["bounce"])
	mat.friction = clampf(float(cfg["friction"]) * 1.6, 0.0, 1.0)
	var volumes := []
	var total := 0.0
	for p: Dictionary in _pieces:
		var mi := p["node"] as MeshInstance3D
		var sz := mi.mesh.get_aabb().size * (p["xf"] as Transform3D).basis.get_scale()
		var vol := maxf(sz.x * sz.y * sz.z, 0.001)
		volumes.append(vol)
		total += vol
	for i in _pieces.size():
		var p: Dictionary = _pieces[i]
		var mi := p["node"] as MeshInstance3D
		var xf: Transform3D = p["xf"]
		var scale := xf.basis.get_scale()
		var rb := RigidBody3D.new()
		rb.name = "Corps" + str(mi.name)
		rb.top_level = true
		rb.collision_layer = DEBRIS_LAYER
		rb.collision_mask = DEBRIS_LAYER
		rb.physics_material_override = mat
		rb.mass = maxf(float(cfg["piece_mass"]) * float(volumes[i]) / total, 1.0)
		rb.linear_damp = float(cfg["piece_damp"][0])
		rb.angular_damp = float(cfg["piece_damp"][1])
		rb.gravity_scale = float(cfg["gravity"]) / maxf(float(ProjectSettings.get_setting(
				"physics/3d/default_gravity", 9.8)), 0.1)
		rb.continuous_cd = true
		var shape := CollisionShape3D.new()
		var hull := mi.mesh.create_convex_shape(true, true) as ConvexPolygonShape3D
		if hull == null or hull.points.is_empty():
			continue
		var pts := PackedVector3Array()
		for q: Vector3 in hull.points:
			pts.append(q * scale)   # échelle portée par les points : un corps rigide doit rester à l'échelle 1
		hull.points = pts
		shape.shape = hull
		rb.add_child(shape)
		add_child(rb)
		rb.global_transform = Transform3D(xf.basis.orthonormalized(), xf.origin)
		mi.reparent(rb, false)
		mi.top_level = false   # avant le placement : quitter top_level garde la transformation globale
		mi.transform = Transform3D(Basis.from_scale(scale), Vector3.ZERO)
		rb.linear_velocity = p["vel"]
		rb.angular_velocity = (p["axis"] as Vector3) * float(p["spin"])
		if bool(p["body"]):
			rb.contact_monitor = true
			rb.max_contacts_reported = 1
			rb.body_entered.connect(_on_body_landed.bind(rb), CONNECT_ONE_SHOT)
		p["rb"] = rb


func _on_body_landed(_other: Node, rb: RigidBody3D) -> void:
	if is_instance_valid(rb):
		_land(rb.global_position)


## Mode keep_body : chaque maillage skinné perd les triangles arrachés (il garde sa peau et continue le clip).
func _strip_body() -> void:
	var meshes := {}
	for si in _surfaces.size():
		var inst := _surf_of[si][0] as MeshInstance3D
		var parts: Dictionary = _split[si] if _split[si] is Dictionary else {}
		if not meshes.has(inst):
			meshes[inst] = ArrayMesh.new()
		var idx := PackedInt32Array((parts[0] as Dictionary)["src"]) if parts.has(0) else PackedInt32Array()
		if idx.is_empty():
			continue
		var arrays: Array = (_arrays[si] as Array).duplicate()
		arrays[Mesh.ARRAY_INDEX] = idx
		var src_mesh := inst.mesh as ArrayMesh
		var flags := src_mesh.surface_get_format(int(_surf_of[si][1])) & Mesh.ARRAY_FLAG_USE_8_BONE_WEIGHTS
		var mesh := meshes[inst] as ArrayMesh
		mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays, [], {}, flags)
		mesh.surface_set_material(mesh.get_surface_count() - 1, _surfaces[si]["material"])
	for inst: MeshInstance3D in meshes:
		for i in inst.get_surface_override_material_count():
			inst.set_surface_override_material(i, null)
		inst.mesh = meshes[inst]


## Effets minutés depuis la mort : fumée, cratère et onde de choc, évaporation. Vrai tant qu'il en reste à jouer.
func _timed(delta: float) -> bool:
	var busy := false
	var smokes: Array = cfg["smoke"]
	if _smoke_left.size() != smokes.size():
		_smoke_left.resize(smokes.size())
		_smoke_left.fill(0.0)
	for i in smokes.size():
		var sm: Dictionary = smokes[i]
		var from := float(sm.get("from_s", 0.0))
		var to := from + float(sm.get("for_s", 6.0))
		if _t > to:
			continue
		busy = true
		if _t < from:
			continue
		_smoke_left[i] = float(_smoke_left[i]) - delta
		if float(_smoke_left[i]) <= 0.0:
			_smoke_left[i] = float(sm.get("every_s", 0.3))
			_puff(sm, (_t - from) / maxf(to - from, 0.01))
	var cr: Dictionary = cfg["crater"]
	if not cr.is_empty() and not _crater_done:
		busy = true
		if _t >= float(cr.get("at_s", 2.5)):
			_crater_done = true
			_crater(cr)
	var lo: Dictionary = cfg["lights_off"]
	if not lo.is_empty() and not _lights_done:
		busy = true
		_lights_step(lo)
	var cg: Dictionary = cfg["chain_ground"]
	if not cg.is_empty() and not cg.has("_done") and _t >= float(cg.get("at_s", 0.0)):
		cfg["chain_ground"] = cg.duplicate()
		cfg["chain_ground"]["_done"] = true
		_chain_to_ground(cg)
	var pu: Dictionary = cfg["puddle"]
	if not pu.is_empty() and not _puddle_done:
		busy = true
		if _t >= float(pu.get("at_s", 1.6)):
			_puddle_done = true
			_puddle(pu)
	var va: Dictionary = cfg["vanish"]
	if not va.is_empty():
		busy = true
		_vanish_step(va, delta)
	return busy


func _puff(sm: Dictionary, k: float) -> void:
	var b := _skeleton.find_bone(str(sm.get("bone", ""))) if _skeleton != null else -1
	if b < 0 or not is_inside_tree():
		return
	var xf := _bone_world(b)
	var at := xf * Vector3(sm.get("offset", [0.0, 0.0, 0.0])[0], sm.get("offset", [0.0, 0.0, 0.0])[1],
			sm.get("offset", [0.0, 0.0, 0.0])[2])
	var c := Color(str(sm.get("color", "#2B2523")))
	c.a = float(sm.get("alpha", 0.6)) * (1.0 - 0.6 * clampf(k, 0.0, 1.0))
	FxBursts.emit(_fx_parent(), FxBursts.SMOKE, at, Vector3.UP, c, int(sm.get("count", 2)), float(sm.get("speed", 0.7)),
			float(sm.get("size", 1.0)), float(sm.get("life", 1.6)))
	if float(sm.get("embers", 0.0)) > 0.0:
		FxBursts.emit(_fx_parent(), FxBursts.EMBERS, at, Vector3.UP, Color(str(sm.get("ember_color", "#FF8A2A"))),
				int(sm.get("embers", 0.0)), 0.6, 0.7, 1.0)


## Trou au sol sous l'os `bone` (cratère sombre, fissures qui rougeoient puis refroidissent) et onde de choc.
func _crater(cr: Dictionary) -> void:
	if not is_inside_tree():
		return
	var b := _skeleton.find_bone(str(cr.get("bone", ""))) if _skeleton != null else -1
	var at := _bone_world(b).origin if b >= 0 else global_position
	at.y = ground_y
	var radius := float(cr.get("radius", 4.0))
	var quad := QuadMesh.new()
	quad.size = Vector2.ONE * radius * 2.0
	quad.orientation = PlaneMesh.FACE_Y
	var mat := ShaderMaterial.new()
	mat.shader = CRATER_SHADER
	mat.set_shader_parameter("ember", Color(str(cr.get("ember_color", "#FF6A1A"))))
	mat.set_shader_parameter("heat", float(cr.get("heat", 2.5)))
	mat.set_shader_parameter("seed", h(int(radius * 10.0), 23) * 10.0)
	var mi := MeshInstance3D.new()
	mi.mesh = quad
	mi.material_override = mat
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mi.name = "Cratere"
	mi.top_level = true
	add_child(mi)
	mi.global_position = at + Vector3.UP * 0.015
	mi.create_tween().tween_property(mat, "shader_parameter/heat", float(cr.get("heat_rest", 0.25)),
			float(cr.get("cool_s", 6.0))).set_ease(Tween.EASE_OUT)
	var wave_r := float(cr.get("wave_m", 0.0))
	if wave_r > 0.0:
		var wave := ShockwaveFx.make(_fx_parent(), at, wave_r, float(cr.get("wave_width", 1.4)),
				float(cr.get("wave_height", 0.7)), Color(str(cr.get("ember_color", "#FF6A1A"))))
		var dur := float(cr.get("wave_s", 0.9))
		var last := [0.0]
		wave.create_tween().tween_method(func(k: float) -> void:
			ShockwaveFx.advance(wave, lerpf(radius * 0.5, wave_r, k), k, (k - float(last[0])) * dur)
			last[0] = k, 0.0, 1.0, dur)
		wave.get_tree().create_timer(dur + 0.1).timeout.connect(wave.queue_free)
	Fx.ground_hit(_fx_parent(), at + Vector3.UP * 0.05, radius, Color(str(cr.get("dust_color", "#6B625A"))), 0.6)
	_shake(float(cr.get("shake", 0.8)))
	_sound(str(cr.get("sound", "")), at)


## Le robot se coupe : chaque émission du modèle clignote (`flicker` coupures en `flicker_s`) puis s'éteint en
## `fade_s` ; les lampes (Light3D) du modèle suivent.
func _lights_step(lo: Dictionary) -> void:
	if _model == null:
		return
	var from := float(lo.get("at_s", 0.15))
	if _t < from:
		return
	if _lights.is_empty():
		for node: Node in _model.find_children("*", "GeometryInstance3D", true, false):
			var gi := node as GeometryInstance3D
			var mats: Array = []
			if gi is MeshInstance3D and (gi as MeshInstance3D).mesh != null:
				for i in (gi as MeshInstance3D).mesh.get_surface_count():
					mats.append((gi as MeshInstance3D).get_active_material(i))
			mats.append(gi.material_overlay)
			mats.append(gi.material_override)
			for m: Variant in mats:
				if m is BaseMaterial3D and (m as BaseMaterial3D).emission_enabled:
					_lights.append([m, (m as BaseMaterial3D).emission_energy_multiplier])
		for node: Node in _model.find_children("*", "Light3D", true, false):
			_lights.append([node, (node as Light3D).light_energy])
		if _lights.is_empty():
			_lights_done = true
			return
	var flicker_s := float(lo.get("flicker_s", 0.6))
	var fade_s := maxf(float(lo.get("fade_s", 0.5)), 0.01)
	var u := _t - from
	var k := light_level(u, int(lo.get("flicker", 3)), flicker_s, fade_s)
	for pair: Array in _lights:
		var target: Variant = pair[0]
		if target is BaseMaterial3D:
			(target as BaseMaterial3D).emission_energy_multiplier = float(pair[1]) * k
		elif target is Light3D and is_instance_valid(target):
			(target as Light3D).light_energy = float(pair[1]) * k
	if u >= flicker_s + fade_s:
		_lights_done = true


## Niveau des lumières (0..1) `u` s après la coupure : `flicker` coupures franches pendant `flicker_s` (chaque
## rallumage un peu plus faible), puis extinction en `fade_s`. Logique pure, testée.
static func light_level(u: float, flicker: int, flicker_s: float, fade_s: float) -> float:
	if u < 0.0:
		return 1.0
	if u < flicker_s and flicker > 0:
		var step := flicker_s / float(flicker * 2)
		var i := int(u / step)
		return 0.0 if i % 2 == 0 else 1.0 - 0.25 * float(i / 2 + 1)
	var last := 1.0 - 0.25 * float(flicker) if flicker > 0 else 1.0
	return clampf(maxf(last, 0.0) * (1.0 - (u - flicker_s) / maxf(fade_s, 0.01)), 0.0, 1.0)


## La chaîne vivante lâche : plus raide pour tomber, plus souple pour se coucher, et un plan de collision au sol.
func _chain_to_ground(cg: Dictionary) -> void:
	if _skeleton == null:
		return
	# La chaîne vivante (ressorts) et le grappin s'arrêtent : la corde de chaine_au_sol.gd, posée en dernier sous le
	# squelette, prend les os de la chaîne et la couche sur le sol (le plan de collision des ressorts ne la tenait pas)
	for node: Node in _skeleton.find_children("*", "SpringBoneSimulator3D", false, false):
		(node as SkeletonModifier3D).active = false
	ChaineAuSol.install(_skeleton, cg.get("bones", ["chaine_1", "chaine_2", "chaine_3", "chaine_4", "crochet"]), cg,
			ground_y)


## Ventre qui éclate sous l'os `bone` : gerbe visqueuse, puis flaque qui s'étale en `grow_s` et reste.
func _puddle(pu: Dictionary) -> void:
	if not is_inside_tree():
		return
	var b := _skeleton.find_bone(str(pu.get("bone", ""))) if _skeleton != null else -1
	var at := _bone_world(b).origin if b >= 0 else global_position
	var color := Color(str(pu.get("color", "#294210")))
	var splash := Color(str(pu.get("splash_color", "#7FD12A")))
	FxBursts.emit(_fx_parent(), FxBursts.DEBRIS, at + Vector3.UP * 0.3, Vector3.UP, splash,
			int(pu.get("splash", 14)), 0.9, 1.4, 1.0, 70.0)
	FxBursts.emit(_fx_parent(), FxBursts.SMOKE, at + Vector3.UP * 0.4, Vector3.UP, Color(splash, 0.35), 3, 0.5, 1.2, 1.4)
	at.y = ground_y
	var radius := float(pu.get("radius", 3.0))
	var quad := QuadMesh.new()
	quad.size = Vector2.ONE * radius * 2.0
	quad.orientation = PlaneMesh.FACE_Y
	var mat := ShaderMaterial.new()
	mat.shader = PUDDLE_SHADER
	mat.set_shader_parameter("slime", color)
	mat.set_shader_parameter("glow", splash)
	mat.set_shader_parameter("glow_energy", float(pu.get("glow_energy", 0.6)))
	mat.set_shader_parameter("seed", h(int(radius * 10.0), 27) * 10.0)
	mat.set_shader_parameter("spread", 0.15)
	var mi := MeshInstance3D.new()
	mi.mesh = quad
	mi.material_override = mat
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mi.name = "Flaque"
	mi.top_level = true
	add_child(mi)
	mi.global_position = at + Vector3.UP * 0.02
	mi.create_tween().tween_property(mat, "shader_parameter/spread", 1.0, float(pu.get("grow_s", 2.5))) \
			.set_ease(Tween.EASE_OUT).set_trans(Tween.TRANS_CUBIC)
	_sound(str(pu.get("sound", "")), at)


## Évaporation : après `after_s`, le corps (et ses morceaux) se dissout en `duration_s` dans un voile de fumée qui
## monte, puis le modèle est libéré.
func _vanish_step(va: Dictionary, delta: float) -> void:
	if _t < float(va.get("after_s", 8.0)) or _model == null:
		return
	if _vanish_t < 0.0:
		_vanish_t = 0.0
		var dcfg := EnemyDissolve.config(GameData.get_domain("feedback"))
		for key: String in va:
			if not key.begins_with("_"):
				dcfg[key] = va[key]
		_vanish_mats = EnemyDissolve.apply(_model, dcfg, Color(str(dcfg["edge_color"])), h(7, 24) * 50.0)
		for mm: MultiMeshInstance3D in _shards:
			mm.create_tween().tween_property(mm, "scale", Vector3.ZERO, float(va.get("duration_s", 5.0)))
		# Traces au sol (cicatrices, cratère, flaque : quads à material_override, que la dissolution ne touche pas)
		# s'effacent avec le corps au lieu de disparaître d'un coup à la libération du modèle
		for node: Node in find_children("*", "MeshInstance3D", true, false):
			var gi := node as GeometryInstance3D
			if gi.material_override != null:
				gi.create_tween().tween_property(gi, "transparency", 1.0, float(va.get("duration_s", 5.0)))
		for node: Node in find_children("*", "OmniLight3D", true, false):
			node.create_tween().tween_property(node, "light_energy", 0.0, float(va.get("duration_s", 5.0)))
	_vanish_t += delta
	var dur := maxf(float(va.get("duration_s", 5.0)), 0.1)
	var k := clampf(_vanish_t / dur, 0.0, 1.0)
	EnemyDissolve.set_progress(_vanish_mats, k)
	if _skeleton != null and is_instance_valid(_skeleton):
		EnemyDissolve.set_axis(_vanish_mats, EnemyDissolve.body_axis(_skeleton, _model.global_position))
	var every := float(va.get("smoke_every_s", 0.2))
	if fmod(_vanish_t, every) < delta and k < 0.95:
		var c := Color(str(va.get("smoke_color", "#3A3532")))
		c.a = float(va.get("smoke_alpha", 0.5))
		var center := _model.global_position + Vector3(h(int(_vanish_t * 50.0), 25) - 0.5, 0.0,
				h(int(_vanish_t * 50.0), 26) - 0.5) * float(va.get("smoke_spread_m", 3.0))
		FxBursts.emit(_fx_parent(), FxBursts.SMOKE, center + Vector3.UP * 0.6, Vector3.UP, c,
				int(va.get("smoke_count", 3)), 0.8, float(va.get("smoke_size", 1.6)), 2.0)
	if k >= 1.0:
		_model.queue_free()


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
	residue_light(at)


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
