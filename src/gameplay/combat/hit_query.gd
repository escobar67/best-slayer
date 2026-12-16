extends RefCounted
## Détection des coups par requêtes de forme de la physique (ADR-0004).
## À appeler depuis `_physics_process` (tick fixe). Calques : 2 = héros, 4 = ennemis et boss.

const LAYER_HERO := 2
const LAYER_ENEMY := 4
## Zones de détection des orbes ennemis (Area3D « Hurtbox » enfant du projectile)
const LAYER_PROJECTILE := 8
const MAX_RESULTS := 64

## Débordement (PvP) : vrai pendant une partie de PvP. Une requête qui vise les ennemis voit aussi les héros ; `Combat.apply`
## laisse passer le coup seulement vers une AUTRE équipe de PvP (`pvp_hero_combat.gd`), jamais vers un coéquipier.
static var pvp_active := false
## Débordement en ligne, hôte (lot 10) : rembobinage des coups héros → héros (`src/net/pvp_rewind.gd`) ; null partout
## ailleurs (solo, coop, invité, PvP local). Les héros adverses d'un COUP DIRECT (`direct`) d'un héros piloté par un
## invité sont alors jugés à leur position passée ; monstres, projectiles et effets différés ne changent jamais.
static var rewind: RefCounted
static var _direct: Node

static var _wedge_cache := {}
static var _sphere := SphereShape3D.new()
static var _capsule := CapsuleShape3D.new()
static var _cylinder := CylinderShape3D.new()
static var _box := BoxShape3D.new()


## Annonce que la PROCHAINE requête est un coup direct de `attacker`, né de son entrée de ce tick (mêlée, plongeon,
## ruée). À appeler sur la ligne qui précède la requête : elle seule est rembobinée en Débordement en ligne ; l'annonce
## est consommée par cette requête, quelle qu'elle soit. Sans annonce (projectile, traînée, écho, objet, Second
## souffle) : requête jugée au présent. Sans effet hors PvP en ligne.
static func direct(attacker: Node) -> void:
	_direct = attacker if rewind != null else null


static func _run(world: World3D, shape: Shape3D, xform: Transform3D, mask: int, exclude: Array) -> Array[Node3D]:
	var attacker := _direct
	_direct = null
	if world == null:
		return []
	var versus := pvp_active and (mask & LAYER_ENEMY) != 0
	if versus:
		mask |= LAYER_HERO
	var out := _query(world, shape, xform, mask, exclude)
	if versus and rewind != null and attacker != null:
		return rewind.call("resolve", world, shape, xform, exclude, out, _query, attacker)
	return out


## Requête physique brute : corps (ou zones d'orbes) qui recoupent `shape` placée en `xform`, sans doublon.
static func _query(world: World3D, shape: Shape3D, xform: Transform3D, mask: int, exclude: Array) -> Array[Node3D]:
	var out: Array[Node3D] = []
	var params := PhysicsShapeQueryParameters3D.new()
	params.shape = shape
	params.transform = xform
	params.collision_mask = mask
	params.collide_with_bodies = (mask & ~LAYER_PROJECTILE) != 0
	params.collide_with_areas = (mask & LAYER_PROJECTILE) != 0
	var rids: Array[RID] = []
	for e: Variant in exclude:
		if e is CollisionObject3D:
			rids.append((e as CollisionObject3D).get_rid())
	params.exclude = rids
	var seen := {}
	for r: Dictionary in world.direct_space_state.intersect_shape(params, MAX_RESULTS):
		var node := r.get("collider") as Node3D
		if node != null and not seen.has(node.get_instance_id()):
			seen[node.get_instance_id()] = true
			out.append(node)
	return out


## Cercle (sphère) autour d'un point.
static func sphere(world: World3D, center: Vector3, radius: float, mask: int, exclude: Array = []) -> Array[Node3D]:
	_sphere.radius = maxf(radius, 0.01)
	return _run(world, _sphere, Transform3D(Basis.IDENTITY, center), mask, exclude)


## Disque au sol (explosions, zones persistantes) : cylindre vertical centré au-dessus de `center`.
static func disc(world: World3D, center: Vector3, radius: float, mask: int, exclude: Array = [], height := 2.4) -> Array[Node3D]:
	_cylinder.radius = maxf(radius, 0.01)
	_cylinder.height = height
	return _run(world, _cylinder, Transform3D(Basis.IDENTITY, center + Vector3(0.0, height * 0.5, 0.0)), mask, exclude)


## Rectangle orienté (laser, bande) : part de `origin` dans la direction `dir`, sur `length`, de demi-largeur `half_width`.
static func box(world: World3D, origin: Vector3, dir: Vector3, length: float, half_width: float, mask: int, exclude: Array = [], height := 2.4) -> Array[Node3D]:
	var flat := Vector3(dir.x, 0.0, dir.z)
	if flat.length() < 0.001:
		flat = Vector3.FORWARD
	flat = flat.normalized()
	_box.size = Vector3(half_width * 2.0, height, length)
	var basis := Basis.looking_at(flat, Vector3.UP)
	return _run(world, _box, Transform3D(basis, origin + flat * length * 0.5 + Vector3(0.0, height * 0.5, 0.0)), mask, exclude)


## Capsule balayée entre deux positions (bond rapide, lame, orbe) : évite de « sauter » une cible entre deux ticks.
static func sweep(world: World3D, from: Vector3, to: Vector3, radius: float, mask: int, exclude: Array = []) -> Array[Node3D]:
	var delta := to - from
	var length := delta.length()
	_capsule.radius = maxf(radius, 0.01)
	_capsule.height = maxf(length + 2.0 * radius, 2.0 * radius + 0.01)
	var mid := (from + to) * 0.5
	var basis := Basis.IDENTITY
	if length > 0.001:
		# La capsule est verticale (axe Y) : on tourne Y vers la direction du déplacement.
		var up := delta / length
		var axis := Vector3.UP.cross(up)
		if axis.length() > 0.0001:
			basis = Basis(axis.normalized(), Vector3.UP.angle_to(up))
		elif up.y < 0.0:
			basis = Basis(Vector3.RIGHT, PI)
	return _run(world, _capsule, Transform3D(basis, mid), mask, exclude)


## Secteur (arc de cercle) devant `origin`, orienté selon `dir` (plan horizontal). Demi-angle ≤ 90°.
## `pitch` (radians, positif = haut) incline le secteur vers le viseur autour de la poitrine (`pivot_height` au-dessus de
## `origin`) : visée au viseur fixe, mêlée comprise (2026-12-02). À 0, le secteur est exactement l'ancien.
static func wedge(world: World3D, origin: Vector3, dir: Vector3, reach: float, half_angle_deg: float, mask: int,
		exclude: Array = [], height := 2.6, y_offset := -0.4, pitch := 0.0, pivot_height := 1.2) -> Array[Node3D]:
	return _run(world, wedge_shape(reach, minf(half_angle_deg, 89.0), height),
		wedge_transform(origin, dir, y_offset, pitch, pivot_height), mask, exclude)


## Placement du secteur de `wedge` (pur, testé seul).
static func wedge_transform(origin: Vector3, dir: Vector3, y_offset: float, pitch: float, pivot_height: float) -> Transform3D:
	var flat := Vector3(dir.x, 0.0, dir.z)
	if flat.length() < 0.001:
		flat = Vector3.FORWARD
	var basis := Basis.looking_at(flat.normalized(), Vector3.UP)
	var xf := Transform3D(basis, origin + Vector3(0.0, y_offset, 0.0))
	if absf(pitch) < 0.00001:
		return xf
	# Rotation autour de l'axe « droite » du secteur, passant par la poitrine
	var pivot := origin + Vector3.UP * pivot_height
	var tilt := Basis(basis.x.normalized(), pitch)
	return Transform3D(tilt * basis, pivot + tilt * (xf.origin - pivot))


static func wedge_shape(reach: float, half_angle_deg: float, height: float) -> ConvexPolygonShape3D:
	var key := "%.2f|%.1f|%.2f" % [reach, half_angle_deg, height]
	if _wedge_cache.has(key):
		return _wedge_cache[key]
	var pts := PackedVector3Array()
	var steps := 8
	for y in [0.0, height]:
		pts.append(Vector3(0.0, y, 0.0))
		for i in steps + 1:
			var a := deg_to_rad(lerpf(-half_angle_deg, half_angle_deg, float(i) / float(steps)))
			# Avant = -Z
			pts.append(Vector3(sin(a) * reach, y, -cos(a) * reach))
	var shape := ConvexPolygonShape3D.new()
	shape.points = pts
	_wedge_cache[key] = shape
	return shape
