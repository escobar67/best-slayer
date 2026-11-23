extends RefCounted
## Maillages des effets AAA (chantier « attaques AAA », 2026-11-23), construits une fois puis mis en cache.
## - `crescent_volume` : croissant PLEIN à section en lentille. Il garde son épaisseur sous tous les angles : c'est ce
##   qui sort les entailles du « 2,5D » (un ruban plat disparaît quand on le voit par la tranche).
## - `ribbon` : croissant plat (traîne, distorsion), mêmes UV que le volume.
## UV.x : 0 = queue → 1 = tête (côté d'arrivée de la lame) ; UV.y : 0 = tranchant (extérieur) → 1 = dos (intérieur).
## Le croissant est dans le plan XZ, centré sur −Z ; `side` (+1 / −1) donne le sens du balayage.
## Présentation seulement (ADR-0005).
##
## Exemple : `var m := FxMeshes.crescent_volume(2.8, 70.0, 1.0, 0.22, 1.0)`

const SEGMENTS := 40
const SECTION := 10
const CACHE_MAX := 48

static var _cache := {}


## Croissant plein. `width` = largeur radiale maximale (m), `thickness` = épaisseur maximale (m).
## COLOR.r de chaque sommet = position dans la section (1 sur le tranchant et le dos, 0 au milieu des faces).
static func crescent_volume(radius: float, half_deg: float, width: float, thickness: float, side: float) -> ArrayMesh:
	var key := "v|%.2f|%.1f|%.2f|%.2f|%d" % [radius, half_deg, width, thickness, signi(roundi(side))]
	if _cache.has(key):
		return _cache[key]
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var half := deg_to_rad(half_deg)
	for i in SEGMENTS + 1:
		var t := float(i) / SEGMENTS
		var a := lerpf(half, -half, t) * side
		var d := Vector3(-sin(a), 0.0, -cos(a))
		# Profil : fin à la queue, plein aux deux tiers, pointe arrondie à la tête (forme de lame en croissant)
		var shape := pow(sin(PI * clampf(pow(t, 0.75) * 0.94 + 0.03, 0.0, 1.0)), 0.55)
		var w := width * shape
		var h := thickness * shape
		var center := d * maxf(radius - w * 0.5, 0.05)
		for k in SECTION:
			var phi := TAU * float(k) / SECTION
			var u := cos(phi)                # +1 = tranchant (extérieur), −1 = dos
			var pos := center + d * (w * 0.5 * u) + Vector3.UP * (h * 0.5 * sin(phi))
			st.set_color(Color(absf(u), 0.0, 0.0, 1.0))
			st.set_uv(Vector2(t, (1.0 - u) * 0.5))
			st.add_vertex(pos)
	for i in SEGMENTS:
		for k in SECTION:
			var a0 := i * SECTION + k
			var a1 := i * SECTION + (k + 1) % SECTION
			var b0 := a0 + SECTION
			var b1 := a1 + SECTION
			for idx in [a0, b0, b1, a0, b1, a1]:
				st.add_index(idx)
	st.generate_normals()
	return _store(key, st.commit())


## Lance droite (estoc) le long de −Z, de 0 à −`length`, section en lentille, mêmes UV et couleurs que le croissant :
## UV.x = 0 à l'arrière → 1 à la pointe ; UV.y = 0 sur le fil supérieur → 1 sur le fil inférieur (lame verticale).
static func spear(length: float, width: float, thickness: float) -> ArrayMesh:
	var key := "s|%.2f|%.2f|%.2f" % [length, width, thickness]
	if _cache.has(key):
		return _cache[key]
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in SEGMENTS + 1:
		var t := float(i) / SEGMENTS
		# Large à l'arrière, effilée jusqu'à la pointe
		var shape := pow(clampf(1.0 - t, 0.0, 1.0), 0.6) * smoothstep(0.0, 0.12, t)
		var z := -length * t
		for k in SECTION:
			var phi := TAU * float(k) / SECTION
			var u := cos(phi)
			var pos := Vector3(thickness * 0.5 * shape * sin(phi), width * 0.5 * shape * u, z)
			st.set_color(Color(absf(u), 0.0, 0.0, 1.0))
			st.set_uv(Vector2(t, (1.0 - u) * 0.5))
			st.add_vertex(pos)
	for i in SEGMENTS:
		for k in SECTION:
			var a0 := i * SECTION + k
			var a1 := i * SECTION + (k + 1) % SECTION
			for idx in [a0, a0 + SECTION, a1 + SECTION, a0, a1 + SECTION, a1]:
				st.add_index(idx)
	st.generate_normals()
	return _store(key, st.commit())


## Croissant plat (traîne). `width` = largeur maximale (m).
static func ribbon(radius: float, half_deg: float, width: float, side: float) -> ArrayMesh:
	var key := "r|%.2f|%.1f|%.2f|%d" % [radius, half_deg, width, signi(roundi(side))]
	if _cache.has(key):
		return _cache[key]
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var rows := 4
	var half := deg_to_rad(half_deg)
	for i in SEGMENTS + 1:
		var t := float(i) / SEGMENTS
		var a := lerpf(half, -half, t) * side
		var d := Vector3(-sin(a), 0.0, -cos(a))
		var w := width * (0.25 + 0.75 * sin(t * PI * 0.5))
		for r in rows + 1:
			var v := float(r) / rows
			st.set_uv(Vector2(t, v))
			st.add_vertex(d * maxf(radius - w * v, 0.05))
	for i in SEGMENTS:
		for r in rows:
			var a0 := i * (rows + 1) + r
			var b0 := a0 + rows + 1
			for idx in [a0, b0, b0 + 1, a0, b0 + 1, a0 + 1]:
				st.add_index(idx)
	return _store(key, st.commit())


static func _store(key: String, mesh: ArrayMesh) -> ArrayMesh:
	if _cache.size() >= CACHE_MAX:
		_cache.clear()
	_cache[key] = mesh
	return mesh
