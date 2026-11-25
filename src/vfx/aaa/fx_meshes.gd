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


## Langue de flamme EN VOLUME (2026-11-24, Sévère) : tube effilé qui monte le long de +Y, de 0 à `height`, renflé
## près du pied puis aminci jusqu'à une pointe, légèrement tordu (`twist` tours) et courbé (`lean` m de déport de la
## pointe sur +X) pour ne jamais lire comme un cône parfait. Pied fermé. Lisible de face, de profil et de dessus,
## contrairement au panneau plat qu'elle remplace.
## UV.x : 0 = pied (chaud) → 1 = pointe ; UV.y : tour de la section (0 → 1). COLOR.r = 1 sur la silhouette, 0 au pied.
## Exemple : `FxMeshes.flame_tongue(1.6, 0.32, 0.35, 0.2)`
static func flame_tongue(height: float, radius: float, twist := 0.3, lean := 0.0) -> ArrayMesh:
	var key := "f|%.2f|%.2f|%.2f|%.2f" % [height, radius, twist, lean]
	if _cache.has(key):
		return _cache[key]
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var rows := 18
	var sides := 9
	for i in rows + 1:
		var t := float(i) / rows
		# Renflé au quart, pointe effilée ; pied arrondi (fermé par la première rangée de rayon nul)
		var shape := sin(PI * 0.5 * pow(t, 0.55)) * pow(1.0 - t, 0.85) * 1.86
		var r := radius * shape
		var spin := TAU * twist * t
		var center := Vector3(lean * t * t, height * t, 0.0)
		for k in sides + 1:
			var phi := TAU * float(k) / sides + spin
			# Section un peu aplatie et bosselée : la flamme n'est jamais un tube parfait
			var wob := 1.0 + 0.12 * sin(phi * 3.0 + t * 7.0)
			var pos := center + Vector3(cos(phi) * r * wob, 0.0, sin(phi) * r * 0.8 * wob)
			st.set_color(Color(smoothstep(0.0, 0.15, t), 0.0, 0.0, 1.0))
			st.set_uv(Vector2(t, float(k) / sides))
			st.add_vertex(pos)
	for i in rows:
		for k in sides:
			var a0 := i * (sides + 1) + k
			var b0 := a0 + sides + 1
			for idx in [a0, b0, b0 + 1, a0, b0 + 1, a0 + 1]:
				st.add_index(idx)
	st.generate_normals()
	return _store(key, st.commit())


## Éclat de roche EN VOLUME (2026-11-25, Brèche : la pierre qui se soulève) : prisme facetté irrégulier qui monte le
## long de +Y, de −0,15 × `height` (base enterrée) à `height`, à `sides` pans (5 à 7) de rayons inégaux, resserré
## vers une pointe décentrée et cassée. Facettes nettes (normales par face) : la lumière de la scène y accroche des
## arêtes, comme un pic de basalte arraché au sol. `variant` change le tirage (déterministe, sans hasard de jeu).
## UV.y : 0 = base → 1 = pointe ; UV.x : tour (0 → 1). COLOR.r = 1 sur les arêtes vives, 0 au milieu des pans.
## Exemple : `FxMeshes.rock_shard(1.2, 0.26, 6, 2)`
static func rock_shard(height: float, radius: float, sides := 6, variant := 0) -> ArrayMesh:
	var key := "k|%.2f|%.2f|%d|%d" % [height, radius, sides, variant]
	if _cache.has(key):
		return _cache[key]
	sides = clampi(sides, 4, 9)
	# Rangées : [hauteur relative, rayon relatif, déport relatif]
	var rows := [[-0.15, 1.12, 0.0], [0.0, 1.0, 0.0], [0.42, 0.82, 0.08], [0.74, 0.5, 0.18]]
	var tip := Vector3(radius * (_hv(variant, 1) - 0.5) * 0.7, height, radius * (_hv(variant, 2) - 0.5) * 0.7)
	var ring: Array = []
	for r in rows.size():
		var pts: Array[Vector3] = []
		var row: Array = rows[r]
		var lean := tip * Vector3(1.0, 0.0, 1.0) * float(row[2]) * 2.0
		for k in sides:
			var a := TAU * (float(k) + (_hv(variant * 7 + k, 3) - 0.5) * 0.45) / float(sides)
			var rr := radius * float(row[1]) * lerpf(0.72, 1.15, _hv(variant * 13 + k * 3 + r, 4))
			pts.append(Vector3(cos(a) * rr, height * float(row[0]), sin(a) * rr) + lean)
		ring.append(pts)
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for r in rows.size() - 1:
		var lo: Array[Vector3] = ring[r]
		var hi: Array[Vector3] = ring[r + 1]
		var v0 := (float(rows[r][0]) + 0.15) / 1.15
		var v1 := (float(rows[r + 1][0]) + 0.15) / 1.15
		for k in sides:
			var k1 := (k + 1) % sides
			_tri(st, lo[k], hi[k], hi[k1], Vector2(float(k) / sides, v0), Vector2(float(k) / sides, v1),
				Vector2(float(k + 1) / sides, v1))
			_tri(st, lo[k], hi[k1], lo[k1], Vector2(float(k) / sides, v0), Vector2(float(k + 1) / sides, v1),
				Vector2(float(k + 1) / sides, v0))
	var top: Array[Vector3] = ring[rows.size() - 1]
	for k in sides:
		var k1 := (k + 1) % sides
		_tri(st, top[k], tip, top[k1], Vector2(float(k) / sides, 0.85), Vector2(float(k) / sides + 0.5 / sides, 1.0),
			Vector2(float(k + 1) / sides, 0.85))
	return _store(key, st.commit())


## Dalle de pierre EN VOLUME (2026-11-25, Brèche) : plaque polygonale irrégulière (6 à 7 côtés), épaisse de
## `thickness`, à face supérieure légèrement bombée, centrée sur l'origine dans le plan XZ. Facettes nettes. Sert aux
## dalles du sol qui se soulèvent et basculent autour d'un impact, et aux blocs du mur de garde.
## UV : projection du dessus (0..1) ; COLOR.r = 1 sur les arêtes du dessus.
## Exemple : `FxMeshes.rock_slab(0.7, 0.16, 1)`
static func rock_slab(size: float, thickness: float, variant := 0) -> ArrayMesh:
	var key := "d|%.2f|%.2f|%d" % [size, thickness, variant]
	if _cache.has(key):
		return _cache[key]
	var n := 6 + (variant % 2)
	var top: Array[Vector3] = []
	var bot: Array[Vector3] = []
	for k in n:
		var a := TAU * (float(k) + (_hv(variant * 5 + k, 6) - 0.5) * 0.5) / float(n)
		var rr := size * 0.5 * lerpf(0.7, 1.1, _hv(variant * 11 + k, 7))
		var p := Vector3(cos(a) * rr, 0.0, sin(a) * rr * 0.8)
		top.append(p + Vector3.UP * thickness * 0.5 * lerpf(0.75, 1.0, _hv(variant + k, 8)))
		bot.append(p * 0.92 - Vector3.UP * thickness * 0.5)
	var cap := Vector3.UP * thickness * 0.62
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for k in n:
		var k1 := (k + 1) % n
		var uv := func(p: Vector3) -> Vector2: return Vector2(p.x / size + 0.5, p.z / size + 0.5)
		_tri(st, top[k], cap, top[k1], uv.call(top[k]), Vector2(0.5, 0.5), uv.call(top[k1]))
		_tri(st, bot[k], top[k], top[k1], uv.call(bot[k]), uv.call(top[k]), uv.call(top[k1]))
		_tri(st, bot[k], top[k1], bot[k1], uv.call(bot[k]), uv.call(top[k1]), uv.call(bot[k1]))
		_tri(st, bot[k], bot[k1], Vector3.DOWN * thickness * 0.5, uv.call(bot[k]), uv.call(bot[k1]), Vector2(0.5, 0.5))
	return _store(key, st.commit())


## Déchirure de Faille EN VOLUME (2026-11-25, Brèche) : fuseau vertical brisé, de 0 à `height` le long de +Y, large
## de `width` au plus, de section elliptique (épaisseur = 45 % de la largeur), aux lèvres à peine brisées (un
## zigzag marqué relirait comme un éclair, refusé par Juan David le 2026-11-22). Remplace le panneau plat tourné vers la caméra : la fente garde son épaisseur de profil et de dessus.
## UV.y : 0 = pied → 1 = sommet ; UV.x : tour de la section. COLOR.r = 1 sur les deux lèvres de la fente.
## Exemple : `FxMeshes.rift_volume(2.4, 0.7, 3)`
static func rift_volume(height: float, width: float, variant := 0) -> ArrayMesh:
	var key := "t|%.2f|%.2f|%d" % [height, width, variant]
	if _cache.has(key):
		return _cache[key]
	var rows := 16
	var sides := 10
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in rows + 1:
		var t := float(i) / rows
		# Fuseau aux bouts pointus ; décrochements de largeur et de position (cassures de la fente)
		var w := width * 0.5 * pow(sin(PI * t), 0.6) * lerpf(0.85, 1.1, _hv(variant * 17 + i, 9))
		var zig := (_hv(variant * 23 + i, 10) - 0.5) * width * 0.16 * sin(PI * t)
		for k in sides + 1:
			var phi := TAU * float(k) / sides
			var u := cos(phi)
			st.set_color(Color(absf(u), 0.0, 0.0, 1.0))
			st.set_uv(Vector2(float(k) / sides, t))
			st.add_vertex(Vector3(zig + u * w, height * t, sin(phi) * w * 0.45))
	for i in rows:
		for k in sides:
			var a0 := i * (sides + 1) + k
			var b0 := a0 + sides + 1
			for idx in [a0, b0, b0 + 1, a0, b0 + 1, a0 + 1]:
				st.add_index(idx)
	st.generate_normals()
	return _store(key, st.commit())


## Triangle à normale de face (facettes nettes), donné avec sa normale sortante (b − a) × (c − a) ; écrit dans le
## sens des aiguilles d'une montre vu de l'extérieur (face avant de Godot). COLOR.r = 1 (liseré du shader).
static func _tri(st: SurfaceTool, a: Vector3, b: Vector3, c: Vector3, ua: Vector2, ub: Vector2, uc: Vector2) -> void:
	var n := (b - a).cross(c - a)
	n = n.normalized() if n.length() > 0.000001 else Vector3.UP
	for p in [[a, ua], [c, uc], [b, ub]]:
		st.set_normal(n)
		st.set_color(Color(1.0, 0.0, 0.0, 1.0))
		st.set_uv(p[1])
		st.add_vertex(p[0])


## Tirage déterministe 0..1 (formes des maillages ; aucun lien avec le hasard de jeu).
static func _hv(n: int, k: int) -> float:
	return fposmod(sin(float(n * 157 + k * 31) + 0.37) * 43758.5453, 1.0)


static func _store(key: String, mesh: ArrayMesh) -> ArrayMesh:
	if _cache.size() >= CACHE_MAX:
		_cache.clear()
	_cache[key] = mesh
	return mesh
