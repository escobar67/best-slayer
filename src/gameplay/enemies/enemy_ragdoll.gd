extends RefCounted
## Petits ennemis en pantin articulé (2026-12-30, idée 6 des réels, demandée par Juan David) : tué, l'ennemi quitte son
## clip et tombe avec son poids, dans le sens du coup ; un coup lourd le projette. Même mécanique que les boss
## (`boss_ragdoll.gd`), avec un squelette simplifié par type.
##
## Présentation seule (ADR-0005) : la dépouille ne touche que le décor et les autres dépouilles, jamais un héros ni un ennemi vivant, et rien
## dans la simulation ne la lit. Nombre de pantins à la fois plafonné par la qualité des effets : au-delà, l'ancienne
## animation de mort prend le relais. Sans écran (serveur, tests), aucun pantin.
## Réglages : `feedback.json > enemy_ragdoll`.

const BossRagdoll := preload("res://src/gameplay/bosses/boss_ragdoll.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const GROUP := &"pantins_ennemis"

## Forcé par les tests, qui tournent sans écran.
static var allow_headless := false


## Nombre de pantins permis à la fois pour la qualité d'effets `quality` (0 basse, 1 moyenne, 2 haute). Pure.
##   EnemyRagdoll.limit({"max": [0, 5, 10]}, 1)   # → 5
static func limit(cfg: Dictionary, quality: int) -> int:
	var caps: Array = cfg.get("max", [0, 5, 10])
	return 0 if caps.is_empty() or not bool(cfg.get("enabled", false)) else int(caps[clampi(quality, 0, caps.size() - 1)])


## Élan donné au corps : `away` = sens du coup (horizontal), `carried` = vitesse de l'ennemi vivant. `roll` (−1 à 1)
## propre à chaque ennemi : deux morts voisines ne partent pas pareil. Pure. Renvoie {push, topple, spin} (m/s, rad/s).
static func impulse(cfg: Dictionary, id: String, away: Vector3, heavy: bool, carried: Vector3, roll: float) -> Dictionary:
	var kind: Dictionary = cfg.get("heavy" if heavy else "light", {})
	var type: Dictionary = (cfg.get("types", {}) as Dictionary).get(id, {})
	var weight := float(type.get("push_mult", 1.0))
	var flat := Vector3(away.x, 0.0, away.z)
	flat = flat.normalized().rotated(Vector3.UP, roll * deg_to_rad(float(cfg.get("spread_deg", 14.0)))) if flat.length() > 0.01 else Vector3.ZERO
	var vary := 1.0 + roll * float(cfg.get("vary", 0.2))
	var moving := Vector3(carried.x, 0.0, carried.z).limit_length(float(cfg.get("carry_max_mps", 3.0)))
	return {
		"push": (flat * float(kind.get("push_mps", 2.5)) * vary + Vector3.UP * float(kind.get("lift_mps", 1.0))) * weight \
				+ moving * float(cfg.get("carry", 0.5)),
		"topple": flat * float(kind.get("topple_mps", 2.5)) * float(type.get("topple_mult", weight)),
		# un corps d'un seul bloc (Tireur, Pétard) n'a pas de buste à basculer : tumble_rps le fait rouler dans le sens du coup
		"spin": Vector3.UP * roll * float(kind.get("spin_rps", 2.0)) * weight \
				+ Vector3.UP.cross(flat) * float(type.get("tumble_rps", 0.0)) * (1.0 if heavy else 0.6),
	}


## Reste-t-il une place pour un pantin (qualité d'effets, plafond, écran) ? `node` : nœud de la dépouille, dans l'arbre.
static func has_room(node: Node, cfg: Dictionary) -> bool:
	if not node.is_inside_tree() or (DisplayServer.get_name() == "headless" and not allow_headless):
		return false
	var fb := node.get_node_or_null("/root/Feedback")
	var quality := int(fb.call("fx_quality")) if fb != null and fb.has_method("fx_quality") else 2
	return node.get_tree().get_node_count_in_group(GROUP) < limit(cfg, quality)


## Les dépouilles se heurtent entre elles (couche `CROWD_LAYER`), mais les os d'un même corps, qui se chevauchent aux
## articulations, s'ignorent.
static func _crowd(sim: PhysicalBoneSimulator3D) -> void:
	for b: Node in sim.get_children():
		if b is PhysicalBone3D:
			(b as PhysicalBone3D).collision_layer = BossRagdoll.CROWD_LAYER
			(b as PhysicalBone3D).collision_mask = BossRagdoll.WORLD_LAYER | BossRagdoll.CROWD_LAYER
			sim.physical_bones_add_collision_exception((b as PhysicalBone3D).get_rid())


## Transforme la dépouille `body` (l'animateur et son modèle) en pantin. Null si coupé, plafonné ou sans os décrits :
## l'appelant joue alors la mort animée.
static func drop(body: Node3D, id: String, cfg: Dictionary, away: Vector3, heavy: bool, carried: Vector3, roll: float) -> PhysicalBoneSimulator3D:
	var type: Dictionary = (cfg.get("types", {}) as Dictionary).get(id, {})
	if type.is_empty() or not has_room(body, cfg):
		return null
	var found := body.find_children("*", "Skeleton3D", true, false)
	if found.is_empty():
		return null
	_even_out(found[0] as Node3D, body)
	var skel := found[0] as Skeleton3D
	for part: Dictionary in type.get("bones", []):
		_attach(skel, str(part["bone"]), str(part.get("under", "")))
	var build := cfg.duplicate()
	build.merge(type, true)
	var sim := BossRagdoll.build(skel, build)
	if sim == null:
		return null
	sim.add_to_group(GROUP)
	_crowd(sim)
	var go := impulse(cfg, id, away, heavy, carried, roll)
	BossRagdoll.start(sim, go["push"], go["topple"])
	for b: Node in sim.get_children():
		if b is PhysicalBone3D:
			PhysicsServer3D.body_set_state((b as PhysicalBone3D).get_rid(), PhysicsServer3D.BODY_STATE_ANGULAR_VELOCITY, go["spin"])
	var landing: Dictionary = (cfg.get("landing", {}) as Dictionary).duplicate()
	if not landing.is_empty():
		landing["sound"] = type.get("sound", landing.get("sound", ""))
		var watch := Landing.new()
		watch.cfg = landing
		sim.add_child(watch)
	return sim


## Rattache l'os `bone` à `under` sans le déplacer : une articulation relie toujours un os à son parent dans le squelette, et
## les jambes du Pétard pendent à la racine, hors du pantin. Sans ce lien, elles partaient seules.
static func _attach(skel: Skeleton3D, bone: String, under: String) -> void:
	var child := skel.find_bone(bone)
	var parent := skel.find_bone(under) if under != "" else -1
	if child < 0 or parent < 0 or skel.get_bone_parent(child) == parent:
		return
	var rest := skel.get_bone_global_rest(parent).affine_inverse() * skel.get_bone_global_rest(child)
	var pose := skel.get_bone_global_pose(parent).affine_inverse() * skel.get_bone_global_pose(child)
	skel.set_bone_parent(child, parent)
	skel.set_bone_rest(child, rest)
	skel.set_bone_pose(child, pose)


## Jolt refuse un corps étiré : la silhouette propre à l'ennemi (enemy_variety.gd, quelques %) et l'écrasement du coup
## redeviennent uniformes, à volume égal, à l'image même du coup fatal. De `from` (squelette) à `top` et son support.
static func _even_out(from: Node3D, top: Node3D) -> void:
	var n := from
	while n != null:
		var s := n.scale
		if not (is_equal_approx(s.x, s.y) and is_equal_approx(s.y, s.z)):
			n.scale = Vector3.ONE * pow(absf(s.x * s.y * s.z), 1.0 / 3.0)
		if n == top.get_parent():
			return
		n = n.get_parent() as Node3D


## Repère de la dissolution : {feet, axis} (monde), des pieds vers la tête, suivi image par image pendant la chute.
static func body_line(sim: PhysicalBoneSimulator3D, head: Vector3) -> Dictionary:
	var root: PhysicalBone3D
	for b: Node in sim.get_children():
		if b is PhysicalBone3D:
			root = b as PhysicalBone3D   # premier corps : le bassin (ou le tronc)
			break
	var hips := root.global_position if root != null else head
	var half := head - hips
	return {"feet": hips - half, "axis": half * 2.0, "hips": hips}


## Premier contact du corps avec le sol : un choc de tôle et un peu de poussière, une seule fois. Présentation.
class Landing extends Node:
	## Heure (s) du dernier son de chute, toutes dépouilles confondues : une foule fauchée ne fait pas un mur de bruit.
	static var last_sound := -10.0
	const WATCH_S := 1.4   # au-delà, le corps est tombé dans le vide ou déjà dissous

	var cfg := {}
	var _root: Node3D   # premier corps du pantin : le bassin ou le tronc
	var _prev := INF
	var _falling := false
	var _t := 0.0

	func _ready() -> void:
		_root = get_parent().get_child(0) as Node3D

	func _physics_process(delta: float) -> void:
		_t += delta
		if _t > WATCH_S or not is_instance_valid(_root):
			queue_free()
			return
		var y := _root.global_position.y
		var vy := 0.0 if _prev == INF else (y - _prev) / delta
		_prev = y
		if vy < -float(cfg.get("fall_mps", 1.2)):
			_falling = true
		elif _falling and vy > -0.35:
			_land()

	func _land() -> void:
		touch(_host(), _root.global_position, cfg)
		queue_free()

	## Bruit et poussière d'un corps qui touche le sol en `at` ; la poussière est posée sous `host`.
	static func touch(host: Node, at: Vector3, cfg: Dictionary) -> void:
		var now := Time.get_ticks_msec() / 1000.0
		var event := str(cfg.get("sound", ""))
		if event != "" and now - last_sound >= float(cfg.get("gap_s", 0.06)):
			last_sound = now
			Audio.play(event, at)
		var tint := Color(str(cfg.get("dust_color", "#6A625A")), 0.5)
		FxBursts.emit(host, FxBursts.SMOKE, at - Vector3.UP * 0.2, Vector3.UP, tint,
			int(cfg.get("dust", 3)), 0.8, float(cfg.get("dust_size", 0.8)), 0.6)

	## Nœud des dépouilles : la poussière survit au corps.
	func _host() -> Node:
		var n := get_parent()
		while n != null and str(n.name) != "Depouilles":
			n = n.get_parent()
		return n if n != null else get_parent()
