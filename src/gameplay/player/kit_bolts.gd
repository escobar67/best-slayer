extends RefCounted
## Petits projectiles ajoutés par les augments de kit (GDD Héros & compétences R8) : flammèches du Sceau de
## braise et tessons du finisher de Sévère. Le serveur les simule (déplacement, collisions, dégâts) ; le maillage
## n'est qu'un affichage. Aucun hasard : mêmes ennemis et mêmes positions ⇒ mêmes cibles et mêmes touches.
##
## Utilisation : `spawn()` au moment de l'effet, `tick()` à chaque pas de simulation, `clear()` à la remise à zéro.

const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const Fx := preload("res://src/core/fx.gd")
const SevereFx := preload("res://src/vfx/severe_fx.gd")
const HeroLight := preload("res://src/vfx/hero_light.gd")
const DEFAULT_HIT_RADIUS := 0.45
const TRAIL_STEP := 0.05
const COLOR := Color(1.0, 0.45, 0.12)

var _bolts: Array[Dictionary] = []


## Nombre de projectiles en vol.
func count() -> int:
	return _bolts.size()


## Cibles des flammèches : `count` ennemis vivants, d'abord ceux hors du sceau (du plus proche au plus loin de son
## centre), puis ceux à l'intérieur. S'il y a moins d'ennemis que de flammèches, on recommence au premier.
## Exemple : 1 ennemi dans le sceau, 1 dehors, `count` = 3 → [dehors, dedans, dehors].
static func ember_targets(enemies: Array, zone: Vector3, zone_radius: float, count: int) -> Array[Node3D]:
	var alive: Array[Node3D] = []
	for enemy: Node3D in enemies:
		if is_instance_valid(enemy) and enemy.get("is_dead") != true:
			alive.append(enemy)
	alive.sort_custom(func(a: Node3D, b: Node3D) -> bool:
		var da := _flat_distance(a.global_position, zone)
		var db := _flat_distance(b.global_position, zone)
		var a_in := da <= zone_radius
		var b_in := db <= zone_radius
		if a_in != b_in:
			return b_in
		if not is_equal_approx(da, db):
			return da < db
		if not is_equal_approx(a.global_position.x, b.global_position.x):
			return a.global_position.x < b.global_position.x
		return a.global_position.z < b.global_position.z)
	var out: Array[Node3D] = []
	for i in maxi(count, 0):
		if alive.is_empty():
			break
		out.append(alive[i % alive.size()])
	return out


## Ouverture totale d'un éventail : `step_deg` entre deux projectiles voisins, sans dépasser `max_deg`.
## Deux tessons restent serrés (ils touchent la cible visée), cinq s'ouvrent largement.
## Exemple : `fan_spread(2, 12.0, 50.0)` → 12 ; `fan_spread(8, 12.0, 50.0)` → 50.
static func fan_spread(count: int, step_deg: float, max_deg: float) -> float:
	return minf(step_deg * float(maxi(count - 1, 0)), max_deg)


## Directions d'un éventail de `count` projectiles centré sur `forward`, ouvert de `spread_deg` degrés au total.
## Exemple : `fan(Vector3.FORWARD, 3, 60.0)` → −30°, 0°, +30° autour de l'axe vertical.
static func fan(forward: Vector3, count: int, spread_deg: float) -> Array[Vector3]:
	var out: Array[Vector3] = []
	var flat := Vector3(forward.x, 0.0, forward.z).normalized()
	if count <= 0 or flat.length_squared() < 0.01:
		return out
	var half := deg_to_rad(spread_deg) * 0.5
	for i in count:
		var t := 0.5 if count == 1 else float(i) / float(count - 1)
		out.append(flat.rotated(Vector3.UP, lerpf(-half, half, t)))
	return out


## Lance un projectile depuis `origin` vers `direction`. `config` : `range` (m), `speed` (m/s), `radius` (m, rayon
## de touche), `damage`, `knockback`, `tag`, `skill` (dégâts de compétence ou d'attaque) et, pour une tête
## chercheuse, `target` (Node3D).
func spawn(parent: Node, origin: Vector3, direction: Vector3, config: Dictionary) -> void:
	var mesh: MeshInstance3D
	if SevereFx.enabled(parent) and SevereFx.aaa():
		# Attaques AAA (2026-11-24) : tête de comète en volume et traîne en tube (affichage seulement)
		mesh = SevereFx.bolt_visual(direction)
		# La lumière suit l'éclat sur sa trajectoire (2026-12-08 ; avant, elle jaillissait de la main de Sévère)
		HeroLight.attach_bolt_light(mesh, SevereFx.FIRE)
	else:
		mesh = MeshInstance3D.new()
		var shape := SphereMesh.new()
		shape.radius = 0.16
		shape.height = 0.32
		mesh.mesh = shape
		mesh.material_override = Fx.glow_material(COLOR)
		mesh.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(mesh)
	mesh.global_position = origin
	var bolt := config.duplicate()
	bolt["pos"] = origin
	bolt["dir"] = direction.normalized()
	bolt["left"] = float(config.get("range", 6.0))
	bolt["mesh"] = mesh
	bolt["trail"] = 0.0
	bolt["hits"] = {}
	_bolts.append(bolt)


## Avance tous les projectiles de `delta` secondes. `clip_path(from, to) -> Vector3` arrête un trajet au premier
## mur ; `on_hit(enemy, bolt, origin)` applique les dégâts. Un projectile disparaît à la première touche (sauf
## `piercing` : il touche chaque ennemi une fois et continue), contre un mur ou au bout de sa portée.
func tick(delta: float, player: CharacterBody3D, clip_path: Callable, on_hit: Callable, on_end: Callable = Callable()) -> void:
	if _bolts.is_empty():
		return
	var world := player.get_world_3d()
	for index in range(_bolts.size() - 1, -1, -1):
		var bolt := _bolts[index]
		var pos: Vector3 = bolt["pos"]
		var target: Variant = bolt.get("target")
		var homing: bool = is_instance_valid(target) and (target as Node3D).get("is_dead") != true
		if homing:
			var to: Vector3 = (target as Node3D).global_position + Vector3.UP * 0.65 - pos
			if to.length_squared() > 0.01:
				bolt["dir"] = to.normalized()
		var direction: Vector3 = bolt["dir"]
		var step := minf(float(bolt["speed"]) * delta, float(bolt["left"]))
		var desired := pos + direction * step
		var next: Vector3 = clip_path.call(pos, desired)
		var touched := HitQuery.sweep(world, pos, next, float(bolt.get("radius", DEFAULT_HIT_RADIUS)),
			HitQuery.LAYER_ENEMY, [player])
		# Tête chercheuse : traverse les autres ennemis et ne frappe que sa cible tant qu'elle est en vie
		var struck: Node3D = (target as Node3D) if homing and touched.has(target) else null
		if not homing:
			struck = _nearest(touched, pos)
		bolt["pos"] = next
		bolt["left"] = float(bolt["left"]) - step
		var mesh: MeshInstance3D = bolt["mesh"]
		if is_instance_valid(mesh):
			mesh.global_position = next
			bolt["trail"] = float(bolt["trail"]) + delta
			if mesh.has_meta(&"comet_size"):
				SevereFx.orient_bolt(mesh, direction)   # la traîne en tube suit déjà l'éclat
			elif float(bolt["trail"]) >= TRAIL_STEP:
				bolt["trail"] = 0.0
				Fx.flame(mesh.get_parent(), next, Color(COLOR, 0.8), 0.34, 0.22)
		if bool(bolt.get("piercing", false)):
			for enemy: Node3D in touched:
				if not bolt["hits"].has(enemy.get_instance_id()):
					bolt["hits"][enemy.get_instance_id()] = true
					on_hit.call(enemy, bolt, pos)
			struck = null
		if struck != null:
			on_hit.call(struck, bolt, pos)
			if on_end.is_valid():
				on_end.call(bolt, next, struck)
			_remove(index)
		elif float(bolt["left"]) <= 0.0 or not next.is_equal_approx(desired):
			if on_end.is_valid():
				on_end.call(bolt, next, null)
			_remove(index)


## Projectiles en vol (dictionnaires modifiables : les combos du kit peuvent changer leurs dégâts).
func active() -> Array[Dictionary]:
	return _bolts


## Retire tous les projectiles en vol (mort du héros, remise à zéro du kit).
func clear() -> void:
	for index in range(_bolts.size() - 1, -1, -1):
		_remove(index)


func _remove(index: int) -> void:
	var mesh: Variant = _bolts[index].get("mesh")
	if is_instance_valid(mesh):
		SevereFx.release_bolt(mesh as Node)
		(mesh as Node).queue_free()
	_bolts.remove_at(index)


static func _nearest(enemies: Array, from: Vector3) -> Node3D:
	var best: Node3D = null
	var best_d := INF
	for enemy: Node3D in enemies:
		if not is_instance_valid(enemy) or enemy.get("is_dead") == true:
			continue
		var d := enemy.global_position.distance_squared_to(from)
		if d < best_d:
			best_d = d
			best = enemy
	return best


static func _flat_distance(a: Vector3, b: Vector3) -> float:
	return Vector2(a.x - b.x, a.z - b.z).length()
