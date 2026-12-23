extends RefCounted
## Atelier de sculpture procédurale des ennemis sans GLB (Soigneur, Volant), utilisé par export_enemy_shapes_glb.gd.
##
## Chaque pièce est une grille (u × v) : tube, plaque ou voile. Une grille = un rectangle de l'atlas : les textures
## (couleur, relief, rugosité et métal, lueur) sont donc peintes pièce par pièce, dans l'espace 3D du modèle, avec
## l'ombre de contact (rayons lancés sur le modèle entier) et l'usure des arêtes. Un seul matériau en sortie.
##
## Repère de travail : celui du jeu Godot (mètres, −Z devant, +X à droite). `build` tourne tout de 180° autour de Y :
## un glTF destiné à Unreal regarde vers +Z (check_models.py > sens).

const ATLAS := 2048
const GUTTER := 4
const AO_RAYS := 40
const AO_REACH_M := 0.45

var parts: Array[Dictionary] = []
var _noise := FastNoiseLite.new()
var _fine := FastNoiseLite.new()


func _init() -> void:
	_noise.seed = 7
	_noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	_noise.frequency = 5.0
	_noise.fractal_octaves = 3
	_fine.seed = 21
	_fine.noise_type = FastNoiseLite.TYPE_CELLULAR
	_fine.cellular_return_type = FastNoiseLite.RETURN_DISTANCE2_SUB
	_fine.frequency = 22.0


# --- Pièces -----------------------------------------------------------------------------------------------------------

## Grille libre. `at` : (u 0-1, v 0-1) → position. `weights` : (position, u, v) → {os: poids}, ou nom d'un os.
func grid(nu: int, nv: int, at: Callable, mat: String, weights: Variant, density := 1.0) -> Dictionary:
	var pos := PackedVector3Array()
	var bind: Array[Dictionary] = []
	for j in nv + 1:
		for i in nu + 1:
			var u := float(i) / nu
			var v := float(j) / nv
			var p: Vector3 = at.call(u, v)
			pos.append(p)
			bind.append(weights.call(p, u, v) if weights is Callable else {str(weights): 1.0})
	var part := {"nu": nu, "nv": nv, "pos": pos, "bind": bind, "mat": mat, "density": density}
	parts.append(part)
	return part


## Tube le long d'une courbe lissée. `radii` : un nombre ou un Vector2 (largeur, épaisseur) par point de contrôle.
## o : seg (côtés), rings, square (0 rond → 1 carré), up (axe d'épaisseur), mod (angle, v) → facteur, flat (bouts plats).
func tube(points: Array, radii: Array, mat: String, weights: Variant, o := {}) -> Dictionary:
	var rings: int = o.get("rings", maxi(points.size() * 3, 4))
	var seg: int = o.get("seg", 10)
	var square: float = o.get("square", 0.0)
	var up: Vector3 = o.get("up", Vector3.UP)
	var mod: Variant = o.get("mod")
	var flat: bool = o.get("flat", false)
	var centers: Array[Vector3] = []
	var sizes: Array[Vector2] = []
	for r in rings + 1:
		var t := float(r) / rings * (points.size() - 1)
		centers.append(_spline(points, t))
		sizes.append(_size(radii, t))
	var frames: Array[Basis] = []
	var side_prev := Vector3.ZERO
	for r in rings + 1:
		var dir := (centers[mini(r + 1, rings)] - centers[maxi(r - 1, 0)]).normalized()
		var side := up.cross(dir) if side_prev == Vector3.ZERO else side_prev - dir * side_prev.dot(dir)
		if side.length() < 0.05:
			side = Vector3.RIGHT.cross(dir) if absf(dir.x) < 0.9 else Vector3.FORWARD.cross(dir)
		side = side.normalized()
		side_prev = side
		frames.append(Basis(side, dir.cross(side).normalized(), dir))
	# Bouts fermés : un anneau rentré puis un pôle (bout arrondi, sauf `flat`)
	var rows := rings + 5
	var at := func(u: float, v: float) -> Vector3:
		var row := roundi(v * rows)
		var r := clampi(row - 2, 0, rings)
		var k := 1.0
		var push := 0.0
		if row == 0 or row == rows:
			k = 0.0
			push = 0.0 if flat else 0.55
		elif row == 1 or row == rows - 1:
			k = 0.9 if flat else 0.72
			push = 0.0 if flat else 0.38
		var s := sizes[r]
		var b := frames[r]
		var a := u * TAU
		var x := cos(a)
		var y := sin(a)
		if square > 0.0:
			var e := lerpf(1.0, 0.32, square)
			x = signf(x) * pow(absf(x), e)
			y = signf(y) * pow(absf(y), e)
		var m: float = mod.call(a, float(r) / rings) if mod is Callable else 1.0
		var tip := b.z * push * minf(s.x, s.y) * (-1.0 if row <= 1 else 1.0)
		return centers[r] + (b.x * x * s.x + b.y * y * s.y) * k * m + tip
	return grid(seg, rows, at, mat, weights, o.get("density", 1.0))


## Boule aplatie (rayons rx, ry, rz) orientée par `basis`.
func ball(center: Vector3, radii: Vector3, mat: String, weights: Variant, o := {}) -> Dictionary:
	var b: Basis = o.get("basis", Basis.IDENTITY)
	var at := func(u: float, v: float) -> Vector3:
		var a := u * TAU
		var h := v * PI
		return center + b * Vector3(cos(a) * sin(h) * radii.x, -cos(h) * radii.y, sin(a) * sin(h) * radii.z)
	return grid(o.get("seg", 12), o.get("rows", 8), at, mat, weights, o.get("density", 1.0))


## Plaque galbée fermée (écaille de fer, tablier) : largeur, longueur, épaisseur, galbe, pointe en bas (0 = droite).
## Repère de `basis` : X largeur, −Y vers le bas de la plaque, Z dehors.
func plate(center: Vector3, basis: Basis, size: Vector3, bow: float, point: float, mat: String, weights: Variant, o := {}) -> Dictionary:
	var at := func(u: float, v: float) -> Vector3:
		var face := 1.0 if u < 0.5 else -1.0
		var x := 1.0 - 4.0 * u if u < 0.5 else 4.0 * u - 3.0   # aller devant (+1 → −1), retour derrière
		var y := 0.5 - v
		var narrow := 1.0 - point * pow(v, 2.2)
		var round_top := 1.0 - 0.16 * pow(1.0 - v, 6.0)
		var edge := 1.0 - pow(maxf(absf(x), absf(2.0 * v - 1.0)), 7.0)   # bords amincis
		var bulge := bow * (1.0 - x * x) * size.x
		return center + basis * Vector3(x * 0.5 * size.x * narrow * round_top, y * size.y,
				bulge - 0.5 * bow * size.x + face * 0.5 * size.z * maxf(edge, 0.12) + 0.10 * size.y * v * v * bow)
	return grid(o.get("seg", 16), o.get("rows", 6), at, mat, weights, o.get("density", 1.0))


static func _spline(points: Array, t: float) -> Vector3:
	var n := points.size()
	var i := clampi(int(floor(t)), 0, n - 2)
	var f := t - i
	var p1: Vector3 = points[i]
	var p2: Vector3 = points[i + 1]
	var p0: Vector3 = points[i - 1] if i > 0 else p1 * 2.0 - p2
	var p3: Vector3 = points[i + 2] if i + 2 < n else p2 * 2.0 - p1
	return p1.cubic_interpolate(p2, p0, p3, f)


static func _size(radii: Array, t: float) -> Vector2:
	var n := radii.size()
	var i := clampi(int(floor(t)), 0, maxi(n - 2, 0))
	var a := _as2(radii[i])
	var b := _as2(radii[mini(i + 1, n - 1)])
	return a.lerp(b, smoothstep(0.0, 1.0, t - i) * 0.5 + (t - i) * 0.5)


static func _as2(v: Variant) -> Vector2:
	return v if v is Vector2 else Vector2(v, v)


# --- Assemblage -------------------------------------------------------------------------------------------------------

## Maillage unique skinné + matériau. `bones` : nom → indice. `paint` : (matière, p, n, ombre, arête, u, v) →
## {c: couleur, r: rugosité, m: métal, e: lueur (Color), h: relief en mètres}.
func build(bones: Dictionary, paint: Callable, emission_strength: float) -> ArrayMesh:
	for part in parts:
		_shade(part)
	_ambient()
	_pack()
	var img := _paint(paint)
	var v := PackedVector3Array()
	var n := PackedVector3Array()
	var uv := PackedVector2Array()
	var bi := PackedInt32Array()
	var bw := PackedFloat32Array()
	var idx := PackedInt32Array()
	for part in parts:
		var base := v.size()
		var nu: int = part["nu"]
		var nv: int = part["nv"]
		var rect: Rect2 = part["rect"]
		for k in part["pos"].size():
			v.append(_flip(part["pos"][k]))
			n.append(_flip(part["nor"][k]))
			uv.append((rect.position + Vector2(float(k % (nu + 1)) / nu, float(k / (nu + 1)) / nv) * rect.size) / ATLAS)
			var names: Array = part["bind"][k].keys()
			var total := 0.0
			for name: String in names:
				total += part["bind"][k][name]
			for s in 4:
				bi.append(bones[names[s]] if s < names.size() else 0)
				bw.append(part["bind"][k][names[s]] / total if s < names.size() else 0.0)
		for t: int in part["tri"]:
			idx.append(base + t)
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = v
	arrays[Mesh.ARRAY_NORMAL] = n
	arrays[Mesh.ARRAY_TEX_UV] = uv
	arrays[Mesh.ARRAY_BONES] = bi
	arrays[Mesh.ARRAY_WEIGHTS] = bw
	arrays[Mesh.ARRAY_INDEX] = idx
	var st := SurfaceTool.new()
	st.create_from_arrays(arrays)
	st.generate_tangents()
	var mesh := st.commit()
	var mat := StandardMaterial3D.new()
	mat.albedo_texture = ImageTexture.create_from_image(img["color"])
	mat.normal_enabled = true
	mat.normal_texture = ImageTexture.create_from_image(img["normal"])
	mat.roughness = 1.0
	mat.metallic = 1.0
	mat.roughness_texture = ImageTexture.create_from_image(img["orm"])
	mat.roughness_texture_channel = BaseMaterial3D.TEXTURE_CHANNEL_GREEN
	mat.metallic_texture = mat.roughness_texture
	mat.metallic_texture_channel = BaseMaterial3D.TEXTURE_CHANNEL_BLUE
	mat.emission_enabled = true
	mat.emission = Color.WHITE
	mat.emission_texture = ImageTexture.create_from_image(img["glow"])
	mat.emission_energy_multiplier = emission_strength
	mesh.surface_set_material(0, mat)
	return mesh


static func _flip(p: Vector3) -> Vector3:
	return Vector3(-p.x, p.y, -p.z)


## Triangles, normales lissées (sommets confondus soudés) et courbure (arêtes saillantes > 0).
func _shade(part: Dictionary) -> void:
	var nu: int = part["nu"]
	var nv: int = part["nv"]
	var pos: PackedVector3Array = part["pos"]
	var tri := PackedInt32Array()
	var sums := {}
	var center := Vector3.ZERO
	for p in pos:
		center += p / pos.size()
	var volume := 0.0
	for j in nv:
		for i in nu:
			var a := j * (nu + 1) + i
			var quad := [a, a + 1, a + nu + 2, a + nu + 1]
			for t: Array in [[quad[0], quad[1], quad[2]], [quad[0], quad[2], quad[3]]]:
				var face := (pos[t[1]] - pos[t[0]]).cross(pos[t[2]] - pos[t[0]])
				if face.length() < 1e-9:
					continue
				volume += (pos[t[0]] - center).dot(face)
				tri.append_array(PackedInt32Array(t))
				for k: int in t:
					var key := _key(pos[k])
					sums[key] = sums.get(key, Vector3.ZERO) + face
	# Pièces fermées : normale vers l'extérieur ; Godot dessine le sens horaire
	var out := 1.0 if volume >= 0.0 else -1.0
	if out > 0.0:
		for t in range(0, tri.size(), 3):
			var swap := tri[t + 1]
			tri[t + 1] = tri[t + 2]
			tri[t + 2] = swap
	var nor := PackedVector3Array()
	for p in pos:
		var s: Vector3 = sums.get(_key(p), Vector3.UP)
		nor.append((s * out).normalized() if s.length() > 1e-12 else Vector3.UP)
	var ridge := PackedFloat32Array()
	for j in nv + 1:
		for i in nu + 1:
			var k := j * (nu + 1) + i
			var near := [j * (nu + 1) + (i + 1) % nu, j * (nu + 1) + (i + nu - 1) % nu,
					mini(j + 1, nv) * (nu + 1) + i, maxi(j - 1, 0) * (nu + 1) + i]
			var c := 0.0
			for q: int in near:
				var d := pos[k] - pos[q]
				if d.length() > 1e-5:
					c += d.normalized().dot(nor[k]) * 0.25
			ridge.append(c)
	part["tri"] = tri
	part["nor"] = nor
	part["ridge"] = ridge


static func _key(p: Vector3) -> Vector3i:
	return Vector3i(roundi(p.x * 5000.0), roundi(p.y * 5000.0), roundi(p.z * 5000.0))


## Ombre de contact par sommet : part de rayons libres sur la demi-sphère, sur tout le modèle.
func _ambient() -> void:
	var faces := PackedVector3Array()
	for part in parts:
		for t: int in part["tri"]:
			faces.append(part["pos"][t])
	var bvh := TriangleMesh.new()
	bvh.create_from_faces(faces)
	for part in parts:
		var ao := PackedFloat32Array()
		for k in part["pos"].size():
			var n: Vector3 = part["nor"][k]
			var x := n.cross(Vector3.UP if absf(n.y) < 0.9 else Vector3.RIGHT).normalized()
			var y := n.cross(x)
			var from: Vector3 = part["pos"][k] + n * 0.006
			var free := 0.0
			for r in AO_RAYS:
				# Tirage régulier (spirale dorée) pondéré par le cosinus : même résultat à chaque export
				var q := (r + 0.5) / AO_RAYS
				var a := r * 2.399963
				var dir := x * cos(a) * sqrt(q) + y * sin(a) * sqrt(q) + n * sqrt(1.0 - q)
				var hit := bvh.intersect_ray(from, dir)
				free += 1.0 if hit.is_empty() else clampf(from.distance_to(hit["position"]) / AO_REACH_M, 0.0, 1.0)
			ao.append(free / AO_RAYS)
		part["ao"] = ao


## Rangement des rectangles par étagères, échelle cherchée pour remplir l'atlas.
func _pack() -> void:
	var dims: Array[Vector2] = []
	for part in parts:
		var nu: int = part["nu"]
		var nv: int = part["nv"]
		var pos: PackedVector3Array = part["pos"]
		var w := 0.0
		var h := 0.0
		for j in nv + 1:
			var row := 0.0
			for i in nu:
				row += pos[j * (nu + 1) + i].distance_to(pos[j * (nu + 1) + i + 1])
			w = maxf(w, row)
		for i in nu:
			var col := 0.0
			for j in nv:
				col += pos[j * (nu + 1) + i].distance_to(pos[(j + 1) * (nu + 1) + i])
			h = maxf(h, col)
		dims.append(Vector2(w, h) * float(part["density"]))
	var order := range(parts.size())
	order.sort_custom(func(a: int, b: int) -> bool: return dims[a].y > dims[b].y)
	var low := 10.0
	var high := 4000.0
	for step in 24:
		var mid := (low + high) * 0.5
		if _shelves(dims, order, mid):
			low = mid
		else:
			high = mid
	_shelves(dims, order, low)


func _shelves(dims: Array[Vector2], order: Array, scale: float) -> bool:
	var x := 0.0
	var y := 0.0
	var tall := 0.0
	for k: int in order:
		var w := maxf(ceilf(dims[k].x * scale), 6.0)
		var h := maxf(ceilf(dims[k].y * scale), 6.0)
		if w + 2 * GUTTER > ATLAS:
			return false
		if x + w + 2 * GUTTER > ATLAS:
			x = 0.0
			y += tall
			tall = 0.0
		if y + h + 2 * GUTTER > ATLAS:
			return false
		parts[k]["rect"] = Rect2(x + GUTTER, y + GUTTER, w, h)
		x += w + 2 * GUTTER
		tall = maxf(tall, h + 2 * GUTTER)
	return true


# --- Peinture ---------------------------------------------------------------------------------------------------------

func _paint(paint: Callable) -> Dictionary:
	var color := Image.create(ATLAS, ATLAS, false, Image.FORMAT_RGB8)
	var orm := Image.create(ATLAS, ATLAS, false, Image.FORMAT_RGB8)
	var glow := Image.create(ATLAS, ATLAS, false, Image.FORMAT_RGB8)
	var normal := Image.create(ATLAS, ATLAS, false, Image.FORMAT_RGB8)
	color.fill(Color(0.1, 0.1, 0.1))
	orm.fill(Color(1.0, 0.8, 0.0))
	normal.fill(Color(0.5, 0.5, 1.0))
	for part in parts:
		var rect: Rect2 = part["rect"]
		var nu: int = part["nu"]
		var nv: int = part["nv"]
		var pos: PackedVector3Array = part["pos"]
		var nor: PackedVector3Array = part["nor"]
		var ao: PackedFloat32Array = part["ao"]
		var ridge: PackedFloat32Array = part["ridge"]
		var w := int(rect.size.x) + 2 * GUTTER
		var h := int(rect.size.y) + 2 * GUTTER
		var ox := int(rect.position.x) - GUTTER
		var oy := int(rect.position.y) - GUTTER
		var height := PackedFloat32Array()
		height.resize(w * h)
		for py in h:
			var v := clampf((py - GUTTER + 0.5) / rect.size.y, 0.0, 1.0)
			var gy := minf(v * nv, nv - 0.0001)
			var j := int(gy)
			var fy := gy - j
			for px in w:
				var u := clampf((px - GUTTER + 0.5) / rect.size.x, 0.0, 1.0)
				var gx := minf(u * nu, nu - 0.0001)
				var i := int(gx)
				var fx := gx - i
				var a := j * (nu + 1) + i
				var b := a + nu + 1
				var p := pos[a].lerp(pos[a + 1], fx).lerp(pos[b].lerp(pos[b + 1], fx), fy)
				var n := nor[a].lerp(nor[a + 1], fx).lerp(nor[b].lerp(nor[b + 1], fx), fy)
				var shade := lerpf(lerpf(ao[a], ao[a + 1], fx), lerpf(ao[b], ao[b + 1], fx), fy)
				var edge := lerpf(lerpf(ridge[a], ridge[a + 1], fx), lerpf(ridge[b], ridge[b + 1], fx), fy)
				var o: Dictionary = paint.call(part["mat"], p, n, shade, edge, u, v)
				# Couleur : l'ombre de contact est peinte à moitié (le reste vient de la lumière du moteur)
				var c: Color = o["c"]
				var dark := lerpf(0.42, 1.0, clampf(shade * 1.15, 0.0, 1.0))
				color.set_pixel(ox + px, oy + py, Color(c.r * dark, c.g * dark, c.b * dark))
				orm.set_pixel(ox + px, oy + py, Color(shade, o["r"], o["m"]))
				if o.has("e"):
					glow.set_pixel(ox + px, oy + py, o["e"])
				height[py * w + px] = o["h"]
		# Relief : pente du champ de hauteur, en mètres par mètre de surface
		var mu := maxf(_length_u(part) / rect.size.x, 1e-5)
		var mv := maxf(_length_v(part) / rect.size.y, 1e-5)
		for py in h:
			for px in w:
				var dx := (height[py * w + mini(px + 1, w - 1)] - height[py * w + maxi(px - 1, 0)]) / (2.0 * mu)
				var dy := (height[mini(py + 1, h - 1) * w + px] - height[maxi(py - 1, 0) * w + px]) / (2.0 * mv)
				var q := Vector3(-dx, dy, 1.0).normalized()
				normal.set_pixel(ox + px, oy + py, Color(q.x * 0.5 + 0.5, q.y * 0.5 + 0.5, q.z * 0.5 + 0.5))
	return {"color": color, "orm": orm, "glow": glow, "normal": normal}


func _length_u(part: Dictionary) -> float:
	var nu: int = part["nu"]
	var row: int = int(part["nv"]) / 2
	var sum := 0.0
	for i in nu:
		sum += part["pos"][row * (nu + 1) + i].distance_to(part["pos"][row * (nu + 1) + i + 1])
	return sum


func _length_v(part: Dictionary) -> float:
	var nu: int = part["nu"]
	var sum := 0.0
	for j in int(part["nv"]):
		sum += part["pos"][j * (nu + 1)].distance_to(part["pos"][(j + 1) * (nu + 1)])
	return sum


## Bruit doux −1…1 et craquelures 0…1, pour les matières.
func soft(p: Vector3, scale := 1.0) -> float:
	return _noise.get_noise_3dv(p * scale)


func cracks(p: Vector3, scale := 1.0) -> float:
	return clampf(_fine.get_noise_3dv(p * scale) + 1.0, 0.0, 1.0)
