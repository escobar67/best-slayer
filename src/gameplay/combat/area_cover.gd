extends RefCounted
## Couvert contre les zones d'effet (GDD Combat & dégâts, cas limite « Zone d'effet à travers un mur : ligne de vue
## vérifiée depuis le centre (géométrie uniquement) », 2026-12-03).
## Une explosion, une onde ou un éclat de zone ne touche une cible que si aucun élément du DÉCOR ne coupe la ligne
## entre le centre du coup et la cible. On peut donc se mettre à couvert derrière une colonne, un fût ou un socle, et
## les ennemis aussi. Réglages : `enemies.json > ai > area_cover`.
## Ne bloquent pas : les héros, ennemis, boss et œufs (tout ce qui a `combat_profile`), les zones « douces » (sol qui
## brûle), et les étiquettes de `exempt_tags` (zones de boss dont le télégraphe montre la forme exacte : le joueur doit
## pouvoir lui faire confiance).
## Appelé par `Combat.apply` côté serveur uniquement (le serveur fait autorité).

const GameDataScript := preload("res://src/core/game_data.gd")

## Valeurs de repli si la donnée manque (mêmes que `enemies.json`).
const DEFAULTS := {
	"enabled": true,
	"origin_lift_m": 0.6,
	"target_lift_m": 0.9,
	"boss_target_lift_m": 2.0,
	"min_distance_m": 0.5,
	"max_ignored_hits": 4,
	"exempt_tags": [],
}


## Réglages fusionnés avec les valeurs de repli.
static func config() -> Dictionary:
	var out := DEFAULTS.duplicate(true)
	var ai: Dictionary = GameDataScript.get_domain("enemies").get("ai", {})
	var cfg: Dictionary = ai.get("area_cover", {})
	for key: String in cfg:
		if not key.begins_with("_"):
			out[key] = cfg[key]
	return out


## Le paquet est-il soumis à la règle du couvert ? (logique pure)
static func applies(area: bool, soft: bool, tag: String, cfg: Dictionary) -> bool:
	if not bool(cfg.get("enabled", true)) or not area or soft:
		return false
	return not (cfg.get("exempt_tags", []) as Array).has(tag)


## Segment testé : du centre du coup (relevé de `origin_lift_m`) au buste de la cible (pieds + `target_lift_m`,
## ou `boss_target_lift_m` pour un boss, plus grand). Tableau vide = trop près pour qu'un obstacle s'interpose.
## (logique pure)
static func ray_points(origin: Vector3, target_feet: Vector3, is_boss: bool, cfg: Dictionary) -> Array[Vector3]:
	var from := origin + Vector3.UP * float(cfg.get("origin_lift_m", 0.6))
	var lift := float(cfg.get("boss_target_lift_m", 2.0)) if is_boss else float(cfg.get("target_lift_m", 0.9))
	var to := target_feet + Vector3.UP * lift
	var flat := Vector2(to.x - from.x, to.z - from.z)
	if flat.length() < float(cfg.get("min_distance_m", 0.5)):
		return []
	return [from, to]


## Un collisionneur fait-il couvert ? Seul le décor fixe compte : pas un combattant (héros, ennemi, œuf de boss).
static func is_cover(collider: Object) -> bool:
	return collider is StaticBody3D and not collider.has_method("combat_profile")


## Vrai si le décor coupe la ligne entre le centre du paquet et la cible. Faux si la cible n'est pas dans un monde 3D.
static func blocks(packet: RefCounted, target: Object) -> bool:
	var cfg := config()
	if not applies(bool(packet.area), bool(packet.soft), str(packet.tag), cfg):
		return false
	var node := target as Node3D
	if node == null or not node.is_inside_tree():
		return false
	var pts := ray_points(packet.origin, node.global_position, node.is_in_group("boss"), cfg)
	if pts.is_empty():
		return false
	return segment_blocked(node.get_world_3d(), pts[0], pts[1], [node, packet.source], int(cfg.get("max_ignored_hits", 4)))


## Lancer de rayon sur le calque 1 (décor). Les corps qui ne font pas couvert sont écartés et le rayon continue.
static func segment_blocked(world: World3D, from: Vector3, to: Vector3, ignore: Array, max_ignored := 4) -> bool:
	if world == null:
		return false
	var space := world.direct_space_state
	var exclude: Array[RID] = []
	for n: Variant in ignore:
		if n is CollisionObject3D and is_instance_valid(n):
			exclude.append((n as CollisionObject3D).get_rid())
	for _i in max_ignored + 1:
		var q := PhysicsRayQueryParameters3D.create(from, to, 1, exclude)
		q.collide_with_areas = false
		var hit := space.intersect_ray(q)
		if hit.is_empty():
			return false
		var col: Object = hit.get("collider")
		if is_cover(col):
			return true
		exclude.append(hit.get("rid"))
	return false
