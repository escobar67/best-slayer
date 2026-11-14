extends RefCounted
## Petites briques de maillage pour le relief et le décor de l'arène (chantier 2026-11-14).
## Tous les maillages ont le même format (sommet, normale, tangente, UV) que les primitives de Godot, pour que
## StaticBatch les regroupe dans un seul lot par matériau. Les UV sont nulles : les shaders projettent en monde.
##
## Exemple :
##   var slab := ArenaMesh.prism(outline, 0.0, 0.25)         # dalle extrudée d'un contour XZ
##   var baluster := ArenaMesh.lathe([Vector2(0.08, 0), Vector2(0.12, 0.3), Vector2(0.06, 0.7)], 8)


## Prisme droit : contour XZ (angles croissants, comme (cos a, sin a)) extrudé de y0 à y1, avec dessus (et dessous).
static func prism(outline: PackedVector2Array, y0: float, y1: float, bottom := false) -> ArrayMesh:
	var st := _begin()
	var n := outline.size()
	var c := Vector2.ZERO
	for p in outline:
		c += p
	c /= n
	for i in n:
		var a := outline[i]
		var b := outline[(i + 1) % n]
		_quad(st, Vector3(a.x, y1, a.y), Vector3(b.x, y1, b.y), Vector3(b.x, y0, b.y), Vector3(a.x, y0, a.y))
		_tri(st, Vector3(c.x, y1, c.y), Vector3(b.x, y1, b.y), Vector3(a.x, y1, a.y))
		if bottom:
			_tri(st, Vector3(c.x, y0, c.y), Vector3(a.x, y0, a.y), Vector3(b.x, y0, b.y))
	return st.commit()


## Tronc de pyramide : contour bas (y0) et contour haut (y1) de même nombre de sommets, avec dessus.
static func frustum(low: PackedVector2Array, high: PackedVector2Array, y0: float, y1: float) -> ArrayMesh:
	var st := _begin()
	var n := low.size()
	var c := Vector2.ZERO
	for p in high:
		c += p
	c /= n
	for i in n:
		var a := low[i]
		var b := low[(i + 1) % n]
		var d := high[i]
		var e := high[(i + 1) % n]
		_quad(st, Vector3(d.x, y1, d.y), Vector3(e.x, y1, e.y), Vector3(b.x, y0, b.y), Vector3(a.x, y0, a.y))
		_tri(st, Vector3(c.x, y1, c.y), Vector3(e.x, y1, e.y), Vector3(d.x, y1, d.y))
	return st.commit()


## Tour : profil (rayon, hauteur) tourné autour de Y en `segments` faces (facettes plates, aspect taillé).
static func lathe(profile: Array, segments: int, closed_top := true) -> ArrayMesh:
	var st := _begin()
	for k in profile.size() - 1:
		var p0: Vector2 = profile[k]
		var p1: Vector2 = profile[k + 1]
		for s in segments:
			var a0 := TAU * s / segments
			var a1 := TAU * (s + 1) / segments
			_quad(st, Vector3(cos(a0) * p0.x, p0.y, sin(a0) * p0.x), Vector3(cos(a0) * p1.x, p1.y, sin(a0) * p1.x),
				Vector3(cos(a1) * p1.x, p1.y, sin(a1) * p1.x), Vector3(cos(a1) * p0.x, p0.y, sin(a1) * p0.x))
	if closed_top:
		var top: Vector2 = profile[profile.size() - 1]
		for s in segments:
			var a0 := TAU * s / segments
			var a1 := TAU * (s + 1) / segments
			_tri(st, Vector3(0, top.y, 0), Vector3(cos(a1) * top.x, top.y, sin(a1) * top.x),
				Vector3(cos(a0) * top.x, top.y, sin(a0) * top.x))
	return st.commit()


## Arc extrudé : anneau de rayons (r_in, r_out) entre les angles a0 et a1 (dans le plan XY, 0 = +X), épaisseur en Z.
## `pointed` > 0 : arc brisé gothique (deux arcs dont les centres s'écartent de `pointed` × rayon).
static func arch(r_in: float, r_out: float, depth: float, segments: int, pointed := 0.0) -> ArrayMesh:
	var st := _begin()
	var outer: Array[Vector2] = []
	var inner: Array[Vector2] = []
	for k in segments + 1:
		var t := float(k) / segments
		outer.append(_arch_point(t, r_out, pointed * r_in))
		inner.append(_arch_point(t, r_in, pointed * r_in))
	var z0 := -depth * 0.5
	var z1 := depth * 0.5
	for k in segments:
		var o0 := outer[k]
		var o1 := outer[k + 1]
		var i0 := inner[k]
		var i1 := inner[k + 1]
		_quad(st, Vector3(o0.x, o0.y, z1), Vector3(o1.x, o1.y, z1), Vector3(i1.x, i1.y, z1), Vector3(i0.x, i0.y, z1))
		_quad(st, Vector3(o1.x, o1.y, z0), Vector3(o0.x, o0.y, z0), Vector3(i0.x, i0.y, z0), Vector3(i1.x, i1.y, z0))
		_quad(st, Vector3(o0.x, o0.y, z0), Vector3(o1.x, o1.y, z0), Vector3(o1.x, o1.y, z1), Vector3(o0.x, o0.y, z1))
		_quad(st, Vector3(i1.x, i1.y, z0), Vector3(i0.x, i0.y, z0), Vector3(i0.x, i0.y, z1), Vector3(i1.x, i1.y, z1))
	return st.commit()


## Point d'un arc (plein cintre si `shift` = 0, brisé sinon) pour t ∈ [0, 1] de droite à gauche.
static func _arch_point(t: float, r: float, shift: float) -> Vector2:
	if shift <= 0.0:
		var a := PI * t
		return Vector2(cos(a), sin(a)) * r
	# chaque moitié est un arc de rayon r + shift centré à ∓shift ; elles se rejoignent sur l'axe
	var big := r + shift
	var top := acos(shift / big)
	if t <= 0.5:
		var a := lerpf(0.0, top, t * 2.0)
		return Vector2(-shift + cos(a) * big, sin(a) * big)
	var b := lerpf(top, 0.0, (t - 0.5) * 2.0)
	return Vector2(shift - cos(b) * big, sin(b) * big)


## Anneau torique à section rectangulaire (largeur radiale w, épaisseur h) dans le plan XZ, de a0 à a1.
static func ring(radius: float, w: float, h: float, a0: float, a1: float, segments: int) -> ArrayMesh:
	var st := _begin()
	for k in segments:
		var t0 := lerpf(a0, a1, float(k) / segments)
		var t1 := lerpf(a0, a1, float(k + 1) / segments)
		var d0 := Vector3(cos(t0), 0, sin(t0))
		var d1 := Vector3(cos(t1), 0, sin(t1))
		var ri := radius - w * 0.5
		var ro := radius + w * 0.5
		var y0 := -h * 0.5
		var y1 := h * 0.5
		_quad(st, d0 * ro + Vector3.UP * y0, d0 * ro + Vector3.UP * y1, d1 * ro + Vector3.UP * y1, d1 * ro + Vector3.UP * y0)
		_quad(st, d1 * ri + Vector3.UP * y0, d1 * ri + Vector3.UP * y1, d0 * ri + Vector3.UP * y1, d0 * ri + Vector3.UP * y0)
		_quad(st, d0 * ri + Vector3.UP * y1, d1 * ri + Vector3.UP * y1, d1 * ro + Vector3.UP * y1, d0 * ro + Vector3.UP * y1)
		_quad(st, d0 * ro + Vector3.UP * y0, d1 * ro + Vector3.UP * y0, d1 * ri + Vector3.UP * y0, d0 * ri + Vector3.UP * y0)
	return st.commit()


## Draperie (bannière ou feston) : grille de `cols` × `rows` dont `shape(u, v)` donne la position locale.
static func cloth(shape: Callable, cols: int, rows: int) -> ArrayMesh:
	var st := _begin()
	for r in rows:
		for c in cols:
			var a: Vector3 = shape.call(float(c) / cols, float(r) / rows)
			var b: Vector3 = shape.call(float(c + 1) / cols, float(r) / rows)
			var d: Vector3 = shape.call(float(c) / cols, float(r + 1) / rows)
			var e: Vector3 = shape.call(float(c + 1) / cols, float(r + 1) / rows)
			_quad(st, a, d, e, b)
	return st.commit()


static func _begin() -> SurfaceTool:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	return st


## Triangle a-b-c dont la face visible a pour normale (b − a) × (c − a) ; émis en a-c-b (Godot : face avant en
## sens horaire vu de face).
static func _tri(st: SurfaceTool, a: Vector3, b: Vector3, c: Vector3) -> void:
	var n := (b - a).cross(c - a)
	if n.length_squared() < 1e-12:
		return
	n = n.normalized()
	var t := (b - a).normalized()
	for v in [a, c, b]:
		st.set_normal(n)
		st.set_tangent(Plane(t, 1.0))
		st.set_uv(Vector2.ZERO)
		st.add_vertex(v)


## Quadrilatère a-b-c-d : normale de la face visible = (b − a) × (c − a).
static func _quad(st: SurfaceTool, a: Vector3, b: Vector3, c: Vector3, d: Vector3) -> void:
	_tri(st, a, b, c)
	_tri(st, a, c, d)
