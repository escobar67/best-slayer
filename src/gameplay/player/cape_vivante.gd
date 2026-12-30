extends Node
## Cape vivante du Fantassin (2026-11-27, retour de Juan David : « la cape n'est pas du tout une cape mais une texture
## collée au personnage »). Présentation locale seulement (ADR-0005) : rien ici ne lit ni n'écrit l'état de partie, le
## hasard est cosmétique (`Rng.cosmetic()`, ADR-0007) ; la simulation ne touche que des os qui ne déforment que la cape.
##
## Méthode : `SpringBoneSimulator3D` de Godot (4.5+, vérifié dans le binaire 4.7.2) sur les 3 chaînes de 4 os du GLB
## v27 (`cape_d_*`, `cape_m_*`, `cape_g_*`, parent `mixamorig_Hips`, fabriquées par
## `tools/blender/fantassin_refonte/v27/v27_cape.py`). Inertie dans le repère du monde (la cape traîne quand le héros
## court et retombe à l'arrêt), gravité, amortissement, raideur plus forte à la racine. Collisions : capsules sur le
## bassin, les cuisses et les mollets (la cape ne traverse pas les jambes). Flottement : force extérieure opposée à la
## vitesse du modèle + rafale lente au hasard cosmétique. Téléportation (réapparition, relève) : simulation remise au repos.
## Réglages : `heroes/fantassin.json > cape` (section absente ou `enabled` faux = cape figée au repos, rendu v27).

const Rng := preload("res://src/core/rng.gd")

## Simulateur installé sur le squelette (null si la cape n'est pas animée).
var simulator: SpringBoneSimulator3D
var skeleton: Skeleton3D
var _model: Node3D
var _cfg := {}
var _last_pos := Vector3.ZERO
var _vel := Vector3.ZERO
var _has_pos := false
var _time := 0.0
var _phase := 0.0
var _cosmetic: RandomNumberGenerator = Rng.cosmetic()


## Installe la cape vivante sur `model` (GLB du Fantassin) d'après `cfg` (`fantassin.json > cape`). Renvoie le nœud
## ajouté sous le modèle, ou null si la cape n'a pas d'os de chaîne ou si les réglages la coupent.
static func install(model: Node, cfg: Dictionary) -> Node:
	if model == null or cfg.is_empty() or not bool(cfg.get("enabled", true)):
		return null
	var sk := model.find_child("Skeleton3D", true, false) as Skeleton3D
	if sk == null:
		return null
	if _present_chains(sk, cfg).is_empty():
		return null
	var existing := model.get_node_or_null("CapeVivante")
	if existing != null:
		return existing
	var node: Node = load("res://src/gameplay/player/cape_vivante.gd").new()
	node.name = "CapeVivante"
	node.process_priority = -100   # avant la mise à jour du squelette : la remise au repos d'une téléportation vaut dès cette image
	model.add_child(node)
	node.call("_build", model as Node3D, sk, cfg)
	return node


## Chaînes de `cfg` que le squelette possède (ancien modèle : 3 ; modèle Tripo : 5, dont 2 pans sur le bras).
static func _present_chains(sk: Skeleton3D, cfg: Dictionary) -> Array:
	var fmt := str(cfg.get("bone_format", "cape_%s_%d"))
	return (cfg.get("chains", []) as Array).filter(func(c: String) -> bool: return sk.find_bone(fmt % [c, 1]) >= 0)


func _build(model: Node3D, sk: Skeleton3D, cfg: Dictionary) -> void:
	_model = model
	skeleton = sk
	_cfg = cfg
	_phase = _cosmetic.randf() * TAU
	var sim := SpringBoneSimulator3D.new()
	sim.name = "CapeRessorts"
	var chains := _present_chains(sk, cfg)
	var fmt := str(cfg.get("bone_format", "cape_%s_%d"))
	var count := int(cfg.get("bones_per_chain", 4))
	sim.setting_count = chains.size()
	for i in chains.size():
		var c: String = chains[i]
		sim.set_root_bone_name(i, fmt % [c, 1])
		sim.set_end_bone_name(i, fmt % [c, count])
		sim.set_extend_end_bone(i, true)
		sim.set_end_bone_direction(i, SkeletonModifier3D.BONE_DIRECTION_FROM_PARENT)
		sim.set_end_bone_length(i, float(cfg.get("end_length", 0.1)))
		sim.set_center_from(i, SpringBoneSimulator3D.CENTER_FROM_WORLD_ORIGIN)
		sim.set_radius(i, float(cfg.get("radius", 0.02)))
		sim.set_stiffness(i, float(cfg.get("stiffness", 1.0)))
		sim.set_drag(i, float(cfg.get("drag", 0.4)))
		sim.set_gravity(i, float(cfg.get("gravity", 2.0)))
		sim.set_gravity_direction(i, Vector3.DOWN)
		sim.set_rotation_axis(i, SkeletonModifier3D.ROTATION_AXIS_ALL)
	# Garde de téléportation : modificateur placé AVANT les ressorts, il voit le saut dans la même mise à jour du
	# squelette (déplacer le modèle déclenche cette mise à jour avant le `_process` des nœuds)
	var guard := TeleportGuard.new()
	guard.name = "CapeGarde"
	guard.limit = float(cfg.get("teleport_m", 2.0))
	sk.add_child(guard)
	sk.add_child(sim)
	guard.simulator = sim
	# Raideur par articulation (réglage individuel) : la racine tient, le bas flotte
	var stiff: Array = cfg.get("joint_stiffness", [])
	if not stiff.is_empty():
		for i in chains.size():
			sim.set_individual_config(i, true)
			for j in sim.get_joint_count(i):
				sim.set_joint_stiffness(i, j, float(stiff[mini(j, stiff.size() - 1)]))
				sim.set_joint_drag(i, j, float(cfg.get("drag", 0.4)))
				sim.set_joint_gravity(i, j, float(cfg.get("gravity", 2.0)))
				sim.set_joint_gravity_direction(i, j, Vector3.DOWN)
				sim.set_joint_radius(i, j, float(cfg.get("radius", 0.02)))
				sim.set_joint_rotation_axis(i, j, SkeletonModifier3D.ROTATION_AXIS_ALL)
	for col: Dictionary in cfg.get("collisions", []):
		var cap := _capsule(sk, col)
		if cap != null:
			sim.add_child(cap)
	simulator = sim
	_last_pos = model.global_position if model.is_inside_tree() else Vector3.ZERO
	_has_pos = model.is_inside_tree()


## Capsule de collision du segment os `bone` -> os `to` (têtes d'os au repos), rayon `radius`, décalée de `back` m
## vers l'arrière du corps (repère du squelette au repos).
func _capsule(sk: Skeleton3D, col: Dictionary) -> SpringBoneCollisionCapsule3D:
	var b := sk.find_bone(str(col.get("bone", "")))
	var t := sk.find_bone(str(col.get("to", "")))
	if b < 0 or t < 0:
		return null
	var gb := sk.get_bone_global_rest(b)
	var a := gb.origin
	var e := sk.get_bone_global_rest(t).origin
	var r := float(col.get("radius", 0.08))
	var back := _back_dir(sk) * float(col.get("back", 0.0))
	var mid := (a + e) * 0.5 + back
	var axis := (e - a).normalized()
	var cap := SpringBoneCollisionCapsule3D.new()
	cap.name = "Col_" + str(col.get("bone", ""))
	cap.bone_name = sk.get_bone_name(b)
	cap.radius = r
	cap.height = a.distance_to(e) + 2.0 * r
	# Repère de l'os : la capsule suit +Y local ; on la place au milieu du segment, alignée sur le segment
	var inv := gb.affine_inverse()
	cap.position_offset = inv * mid
	var local_axis := (inv.basis * axis).normalized()
	cap.rotation_offset = Quaternion(Vector3.UP, local_axis)
	return cap


## Arrière du corps dans le repère du squelette : des orteils vers les talons, à plat.
func _back_dir(sk: Skeleton3D) -> Vector3:
	var foot := sk.find_bone("mixamorig_LeftFoot")
	var toe := sk.find_bone("mixamorig_LeftToeBase")
	if foot < 0 or toe < 0:
		return Vector3.ZERO
	var d := sk.get_bone_global_rest(foot).origin - sk.get_bone_global_rest(toe).origin
	var up := (sk.get_bone_global_rest(sk.find_bone("mixamorig_Head")).origin
		- sk.get_bone_global_rest(sk.find_bone("mixamorig_Hips")).origin).normalized()
	return (d - up * d.dot(up)).normalized()


func _process(delta: float) -> void:
	advance(delta)


## Avance le flottement de la cape de `delta` s : vitesse lissée du modèle, rafale, force extérieure des ressorts.
## Appelé à chaque image par `_process` ; un test l'appelle à pas fixe après `set_process(false)` (résultat déterministe).
func advance(delta: float) -> void:
	if simulator == null or _model == null or not _model.is_inside_tree() or delta <= 0.0:
		return
	var pos := _model.global_position
	if not _has_pos:
		_last_pos = pos
		_has_pos = true
	var jump := pos.distance_to(_last_pos)
	if jump > float(_cfg.get("teleport_m", 2.0)):
		simulator.reset()   # réapparition, relève : pas de cape tirée à travers l'arène
		_vel = Vector3.ZERO
		_last_pos = pos
		return
	var v := (pos - _last_pos) / delta
	_last_pos = pos
	v.y = 0.0
	_vel = _vel.lerp(v, clampf(delta * 10.0, 0.0, 1.0))
	_time += delta
	var fl: Dictionary = _cfg.get("flutter", {})
	var speed := _vel.length()
	var run := clampf(speed / maxf(float(fl.get("full_speed", 7.0)), 0.01), 0.0, 1.0)
	var force := -_vel * float(fl.get("drag_per_speed", 0.0))
	# Rafale : lente au repos, plus vive à la course, latérale (perpendiculaire à la vitesse ou au regard)
	var side := Vector3.UP.cross(_vel.normalized() if speed > 0.1 else _model.global_basis.z).normalized()
	var gust := sin(_time * float(fl.get("gust_hz", 0.7)) * TAU + _phase) \
		+ 0.5 * sin(_time * float(fl.get("gust_hz", 0.7)) * 2.3 * TAU + _phase * 1.7)
	force += side * gust * lerpf(float(fl.get("idle_gust", 0.0)), float(fl.get("run_gust", 0.0)), run)
	force += Vector3.UP * float(fl.get("run_lift", 0.0)) * run
	# Au repos, le vent gonfle la cape vers l'arrière par bouffées lentes : jamais plaquée au dos, jamais figée
	var puff := 1.0 + 0.7 * sin(_time * float(fl.get("gust_hz", 0.7)) * 0.45 * TAU + _phase * 0.6)
	force -= _model.global_basis.z.normalized() * float(fl.get("idle_back", 0.0)) * puff * (1.0 - run)
	simulator.external_force = force
	_spread_chains(fl.get("spread", {}))


## Écarte les pans en éventail : la pesanteur de chaque chaîne penche vers la gauche (+) ou la droite (-) du héros.
func _spread_chains(spread: Dictionary) -> void:
	if spread.is_empty():
		return
	var left := _model.global_basis.x.normalized()
	for i in simulator.setting_count:
		var chain := simulator.get_root_bone_name(i).get_slice("_", 1)
		var dir := (Vector3.DOWN + left * float(spread.get(chain, 0.0))).normalized()
		if simulator.is_config_individual(i):
			for j in simulator.get_joint_count(i):
				simulator.set_joint_gravity_direction(i, j, dir)
		else:
			simulator.set_gravity_direction(i, dir)


## Position (monde) de chaque articulation simulée : tests et mesures.
func joint_positions() -> PackedVector3Array:
	var out := PackedVector3Array()
	if simulator == null:
		return out
	for i in simulator.setting_count:
		for j in simulator.get_joint_count(i):
			var b := simulator.get_joint_bone(i, j)
			out.append(skeleton.global_transform * skeleton.get_bone_global_pose(b).origin)
	return out


## Remet les ressorts au repos quand le squelette saute de plus de `limit` m d'une mise à jour à l'autre. La remise à
## zéro du simulateur ne prend effet qu'à la mise à jour suivante (mesuré : chaîne à 89° l'image du saut) : on coupe
## donc son influence pendant `MUTE` mises à jour, la cape reste à sa pose de repos animée, puis elle reprend.
class TeleportGuard extends SkeletonModifier3D:
	const MUTE := 3
	var simulator: SpringBoneSimulator3D
	var limit := 2.0
	var _last := Vector3.INF
	var _mute := 0

	func _process_modification_with_delta(_delta: float) -> void:
		var sk := get_skeleton()
		if sk == null or simulator == null:
			return
		var pos := sk.global_position
		if _last != Vector3.INF and pos.distance_to(_last) > limit:
			simulator.reset()
			_mute = MUTE
		elif _mute > 0:
			_mute -= 1
		simulator.influence = 0.0 if _mute > 0 else 1.0
		_last = pos
