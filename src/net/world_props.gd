extends RefCounted
## Décor de combat répliqué (plan multijoueur E13c ; ADR-0015 point 5) : marques au sol des boss (télégraphes),
## accessoires d'attaque (crochet, orbes, poids, scies, crachats, ondes de choc, bords du broyeur) et visuels des œufs
## et cubes. L'hôte DÉCRIT un nœud (maillage simple + matière, ou modèle d'accessoire de `bosses.json > props`) et
## l'invité le reconstruit à l'identique ; ensuite seuls sa transformation, sa visibilité et son opacité changent
## (`pack_update`). Rien ici ne décide : l'hôte reste seul juge des coups (Combat.hit ne touche que chez l'hôte).
## Un chemin de scène ne vient jamais du réseau : un accessoire est désigné par son rang dans la liste triée des
## `props` de bosses.json (mêmes données des deux côtés, vérifiées à la poignée de main).
##
## Description : {"m": [genre, nombres…], "c": Color, "u": sans éclairage, "t": transparente, "d": deux faces,
## "e": émission (0 : aucune), "s": ombre portée, "x": Transform3D local (enfants), "k": [descriptions enfants]}.
## Genres : ["box", sx, sy, sz] ["sphere", r, h] ["cyl", haut, bas, h] ["torus", int, ext]
##          ["sector", a0, largeur, r_int, r_ext, pas] (marque plate de BossZones) ["scene", rang] ["none"].

const TelegraphDecal := preload("res://src/vfx/telegraph_decal.gd")
const BossZones := preload("res://src/gameplay/bosses/boss_zones.gd")
const GameData := preload("res://src/core/game_data.gd")
const SnapshotCodec := preload("res://src/net/snapshot_codec.gd")

## Enfants décrits au plus par nœud, et profondeur au plus (le nœud, puis ses enfants).
const MAX_CHILDREN := 4
const MAX_DEPTH := 2
## Taille au plus d'une dimension décrite (m) et pas au plus d'un secteur.
const MAX_SIZE := 200.0
const MAX_STEPS := 72
const KINDS := ["box", "sphere", "cyl", "torus", "sector", "scene", "none"]
const KEYS := ["m", "c", "u", "t", "d", "e", "s", "x", "k", "g"]
## Mise à jour serrée : id u16, position 3 × u16, base 9 × demi-flottant, opacité u8, drapeaux u8 (bit 0 : visible).
const UPDATE_BYTES := 28

static var _props_cache: Array[String] = []


## Modèles d'accessoires des boss autorisés (bosses.json > <boss> > props), triés : le rang est leur nom réseau.
static func prop_scenes() -> Array[String]:
	if _props_cache.is_empty():
		var out: Array[String] = []
		var bosses: Dictionary = GameData.get_domain("bosses")
		for id: String in bosses:
			var b: Variant = bosses[id]
			if b is Dictionary and (b as Dictionary).get("props") is Dictionary:
				for p: Variant in ((b as Dictionary)["props"] as Dictionary).values():
					if p is String and not out.has(p):
						out.append(p)
		out.sort()
		_props_cache = out
	return _props_cache


# --- Description (hôte) -----------------------------------------------------------------------------

## Description du nœud `n` et de ses enfants visibles ; {} si rien de reproductible (maillage inconnu…).
static func describe(n: Node, depth := 0) -> Dictionary:
	# Visuel local d'un télégraphe (rideau de lumière, zone qui se consume après le coup) : jamais répliqué, l'invité
	# ajoute son propre rideau en reconstruisant la marque
	if n.has_meta(TelegraphDecal.LOCAL_META):
		return {}
	if n.scene_file_path != "" and depth == 0:
		var rank := prop_scenes().find(n.scene_file_path)
		return {"m": ["scene", rank]} if rank >= 0 else {}
	var d := {"m": ["none"]}
	if n is MeshInstance3D:
		var mi := n as MeshInstance3D
		var m := _mesh_desc(mi.mesh)
		if m.is_empty():
			return {}
		d["m"] = m
		d["s"] = mi.cast_shadow != GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		var mat := mi.material_override as StandardMaterial3D
		if TelegraphDecal.is_decal(mi.material_override):
			# Télégraphe au sol (audit visuel du 2026-12-03) : couleur et jauge ; la forme vient du maillage
			d["c"] = TelegraphDecal.color_of(mi.material_override)
			d["g"] = TelegraphDecal.progress_of(mi.material_override)
		elif mat != null:
			d["c"] = mat.albedo_color
			d["u"] = mat.shading_mode == BaseMaterial3D.SHADING_MODE_UNSHADED
			d["t"] = mat.transparency != BaseMaterial3D.TRANSPARENCY_DISABLED
			d["d"] = mat.cull_mode == BaseMaterial3D.CULL_DISABLED
			d["e"] = mat.emission_energy_multiplier if mat.emission_enabled else 0.0
	elif not (n is Node3D) or n.get_script() != null:
		return {}
	if depth > 0:
		d["x"] = (n as Node3D).transform
	if depth + 1 < MAX_DEPTH:
		var kids: Array = []
		for c in n.get_children():
			if kids.size() >= MAX_CHILDREN:
				break
			if c.scene_file_path != "":
				var rank := prop_scenes().find(c.scene_file_path)
				if rank >= 0:
					kids.append({"m": ["scene", rank], "x": (c as Node3D).transform})
				continue
			var cd := describe(c, depth + 1)
			if not cd.is_empty():
				kids.append(cd)
		if not kids.is_empty():
			d["k"] = kids
	if (d["m"] as Array)[0] == "none" and not d.has("k"):
		return {}
	return d


static func _mesh_desc(mesh: Mesh) -> Array:
	if mesh is BoxMesh:
		var s := (mesh as BoxMesh).size
		return ["box", s.x, s.y, s.z]
	if mesh is SphereMesh:
		return ["sphere", (mesh as SphereMesh).radius, (mesh as SphereMesh).height]
	if mesh is CylinderMesh:
		var c := mesh as CylinderMesh
		return ["cyl", c.top_radius, c.bottom_radius, c.height]
	if mesh is TorusMesh:
		return ["torus", (mesh as TorusMesh).inner_radius, (mesh as TorusMesh).outer_radius]
	if mesh is ArrayMesh and (mesh as ArrayMesh).get_surface_count() == 1:
		return sector_params((mesh as ArrayMesh).surface_get_arrays(0)[Mesh.ARRAY_VERTEX])
	return []


## Paramètres d'un secteur plat dessiné par BossZones.sector_triangles (6 sommets par pas) ; [] sinon. Pure.
static func sector_params(v: Variant) -> Array:
	if not (v is PackedVector3Array):
		return []
	var verts := v as PackedVector3Array
	if verts.size() < 6 or verts.size() % 6 != 0 or verts.size() / 6 > MAX_STEPS:
		return []
	var steps := verts.size() / 6
	var r_in := INF
	var r_out := 0.0
	for p in verts:
		var r := Vector2(p.x, p.z).length()
		r_in = minf(r_in, r)
		r_out = maxf(r_out, r)
	var a0 := atan2(verts[2].z, verts[2].x)
	var step := fposmod(atan2(verts[1].z, verts[1].x) - a0, TAU)
	if step <= 0.0:
		step = TAU / float(steps)
	return ["sector", a0, step * float(steps), r_in, r_out, steps]


# --- Reconstruction (invité) ------------------------------------------------------------------------

## Vrai si la description `d` venue du réseau a la forme attendue (types, bornes, profondeur). Pure.
static func valid_desc(d: Variant, depth := 0) -> bool:
	if not (d is Dictionary) or depth >= MAX_DEPTH:
		return false
	var dict := d as Dictionary
	for k: Variant in dict:
		if not KEYS.has(k):
			return false
	var m: Variant = dict.get("m")
	if not (m is Array) or (m as Array).is_empty() or not KINDS.has((m as Array)[0]):
		return false
	var arr := m as Array
	var counts := {"box": 4, "sphere": 3, "cyl": 4, "torus": 3, "sector": 6, "scene": 2, "none": 1}
	if arr.size() != int(counts[arr[0]]):
		return false
	for i in range(1, arr.size()):
		if not (arr[i] is float or arr[i] is int) or not is_finite(float(arr[i])) or absf(float(arr[i])) > MAX_SIZE:
			return false
		# Tailles positives (les angles d'un secteur, eux, peuvent être négatifs)
		if float(arr[i]) < 0.0 and not (arr[0] == "sector" and i <= 2):
			return false
	if arr[0] == "scene" and (int(arr[1]) < 0 or int(arr[1]) >= prop_scenes().size()):
		return false
	if arr[0] == "sector" and (int(arr[5]) < 1 or int(arr[5]) > MAX_STEPS):
		return false
	for pair: Array in [["c", TYPE_COLOR], ["u", TYPE_BOOL], ["t", TYPE_BOOL], ["d", TYPE_BOOL], ["s", TYPE_BOOL],
			["x", TYPE_TRANSFORM3D]]:
		if dict.has(pair[0]) and typeof(dict[pair[0]]) != int(pair[1]):
			return false
	if dict.has("e") and not ((dict["e"] is float or dict["e"] is int) and is_finite(float(dict["e"])) and float(dict["e"]) >= 0.0
			and float(dict["e"]) <= 16.0):
		return false
	# Jauge d'un télégraphe au sol (TelegraphDecal) : un nombre fini dans [0, 1]
	if dict.has("g") and not ((dict["g"] is float or dict["g"] is int) and is_finite(float(dict["g"]))
			and float(dict["g"]) >= 0.0 and float(dict["g"]) <= 1.0):
		return false
	if dict.has("x") and not (dict["x"] as Transform3D).is_finite():
		return false
	if dict.has("k"):
		if not (dict["k"] is Array) or (dict["k"] as Array).size() > MAX_CHILDREN:
			return false
		for c: Variant in dict["k"]:
			if not valid_desc(c, depth + 1):
				return false
	return true


## Nœud reconstruit d'après une description VALIDÉE (`valid_desc`).
static func build(d: Dictionary) -> Node3D:
	var m: Array = d["m"]
	var node: Node3D
	match str(m[0]):
		"scene":
			var ps := load(prop_scenes()[int(m[1])]) as PackedScene
			node = ps.instantiate() as Node3D if ps != null else Node3D.new()
		"none":
			node = Node3D.new()
		_:
			var mi := MeshInstance3D.new()
			mi.mesh = _mesh_of(m)
			var decal := _decal_of(m, d)
			if decal != null:
				mi.material_override = decal
				mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
				if d.has("x"):
					mi.transform = d["x"]
				TelegraphDecal.attach_curtain(mi)
				return mi
			var mat := StandardMaterial3D.new()
			mat.albedo_color = d.get("c", Color.WHITE)
			if bool(d.get("u", false)):
				mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
			if bool(d.get("t", false)):
				mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
			if bool(d.get("d", false)):
				mat.cull_mode = BaseMaterial3D.CULL_DISABLED
			if float(d.get("e", 0.0)) > 0.0:
				mat.emission_enabled = true
				mat.emission = mat.albedo_color
				mat.emission_energy_multiplier = float(d["e"])
			mi.material_override = mat
			if not bool(d.get("s", true)):
				mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			node = mi
	if d.has("x"):
		node.transform = d["x"]
	for c: Dictionary in d.get("k", []):
		node.add_child(build(c))
	return node


## Matière de télégraphe d'une description qui en porte une (clé « g » = jauge), sinon null.
static func _decal_of(m: Array, d: Dictionary) -> Material:
	if not d.has("g"):
		return null
	var color: Color = d.get("c", Color.WHITE)
	var mat: ShaderMaterial
	match str(m[0]):
		"box":
			mat = TelegraphDecal.corridor(color, float(m[3]), float(m[1]))
		"sector":
			mat = TelegraphDecal.sector(color, float(m[3]), float(m[4]), float(m[1]), float(m[2]))
		_:
			return null
	TelegraphDecal.set_progress(mat, float(d["g"]))
	return mat


static func _mesh_of(m: Array) -> Mesh:
	match str(m[0]):
		"box":
			var b := BoxMesh.new()
			b.size = Vector3(float(m[1]), float(m[2]), float(m[3]))
			return b
		"sphere":
			var s := SphereMesh.new()
			s.radius = float(m[1])
			s.height = float(m[2])
			return s
		"cyl":
			var c := CylinderMesh.new()
			c.top_radius = float(m[1])
			c.bottom_radius = float(m[2])
			c.height = float(m[3])
			return c
		"torus":
			var t := TorusMesh.new()
			t.inner_radius = float(m[1])
			t.outer_radius = float(m[2])
			return t
	var mesh := ArrayMesh.new()
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = BossZones.sector_triangles(float(m[1]), float(m[2]), float(m[3]), float(m[4]), int(m[5]))
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh


# --- État changeant -----------------------------------------------------------------------------------

## Opacité affichée du nœud (sa matière, ou celle du premier enfant qui en a une) ; −1 sans matière.
## Pour un télégraphe au sol, c'est sa jauge (0 → 1) qui voyage dans cet octet : c'est elle qui change.
static func alpha_of(n: Node) -> float:
	for c: Node in [n] + n.get_children():
		if c is MeshInstance3D and TelegraphDecal.is_decal((c as MeshInstance3D).material_override):
			return TelegraphDecal.progress_of((c as MeshInstance3D).material_override)
		if c is MeshInstance3D and (c as MeshInstance3D).material_override is StandardMaterial3D:
			return ((c as MeshInstance3D).material_override as StandardMaterial3D).albedo_color.a
	return -1.0


static func set_alpha(n: Node, alpha: float) -> void:
	for c: Node in [n] + n.get_children():
		if c is MeshInstance3D and TelegraphDecal.is_decal((c as MeshInstance3D).material_override):
			TelegraphDecal.set_progress((c as MeshInstance3D).material_override, alpha)
			return
		if c is MeshInstance3D and (c as MeshInstance3D).material_override is StandardMaterial3D:
			((c as MeshInstance3D).material_override as StandardMaterial3D).albedo_color.a = alpha
			return


## État courant comparable d'un nœud : [transformation globale, visible, opacité sur 8 bits].
static func state_of(n: Node3D) -> Array:
	var a := alpha_of(n)
	return [n.global_transform, n.visible, -1 if a < 0.0 else roundi(clampf(a, 0.0, 1.0) * 255.0)]


## Ajoute à `out` la mise à jour serrée du nœud `id` dans l'état `st` (`state_of`). Pure.
static func pack_update(out: PackedByteArray, id: int, st: Array, bounds := {}) -> void:
	var o := out.size()
	out.resize(o + UPDATE_BYTES)
	var lo: Vector3 = bounds.get("min", SnapshotCodec.DEFAULT_MIN)
	var hi: Vector3 = bounds.get("max", SnapshotCodec.DEFAULT_MAX)
	var xf: Transform3D = st[0]
	out.encode_u16(o, id & 0xFFFF)
	out.encode_u16(o + 2, SnapshotCodec.q16(xf.origin.x, lo.x, hi.x))
	out.encode_u16(o + 4, SnapshotCodec.q16(xf.origin.y, lo.y, hi.y))
	out.encode_u16(o + 6, SnapshotCodec.q16(xf.origin.z, lo.z, hi.z))
	var cols := [xf.basis.x, xf.basis.y, xf.basis.z]
	for i in 3:
		for j in 3:
			out.encode_half(o + 8 + (i * 3 + j) * 2, clampf(float((cols[i] as Vector3)[j]), -60000.0, 60000.0))
	out[o + 26] = clampi(int(st[2]), 0, 255) if int(st[2]) >= 0 else 255
	out[o + 27] = (1 if bool(st[1]) else 0) | (2 if int(st[2]) >= 0 else 0)


## Mises à jour d'un paquet : [{id, xf, visible, alpha (−1 : inchangée)}] ; [] si la taille ne tombe pas juste. Pure.
static func unpack_updates(bytes: PackedByteArray, bounds := {}) -> Array:
	if bytes.size() % UPDATE_BYTES != 0:
		return []
	var lo: Vector3 = bounds.get("min", SnapshotCodec.DEFAULT_MIN)
	var hi: Vector3 = bounds.get("max", SnapshotCodec.DEFAULT_MAX)
	var out: Array = []
	for o in range(0, bytes.size(), UPDATE_BYTES):
		var v: Array[Vector3] = []
		for i in 3:
			v.append(Vector3(bytes.decode_half(o + 8 + i * 6), bytes.decode_half(o + 10 + i * 6), bytes.decode_half(o + 12 + i * 6)))
		var basis := Basis(v[0], v[1], v[2])
		var origin := Vector3(SnapshotCodec.dq16(bytes.decode_u16(o + 2), lo.x, hi.x),
			SnapshotCodec.dq16(bytes.decode_u16(o + 4), lo.y, hi.y), SnapshotCodec.dq16(bytes.decode_u16(o + 6), lo.z, hi.z))
		out.append({"id": int(bytes.decode_u16(o)), "xf": Transform3D(basis, origin), "visible": int(bytes[o + 27]) & 1 != 0,
			"alpha": float(bytes[o + 26]) / 255.0 if int(bytes[o + 27]) & 2 != 0 else -1.0})
	return out
