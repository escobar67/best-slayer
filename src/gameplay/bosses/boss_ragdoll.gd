extends RefCounted
## Chute physique d'un boss mort (retour de Juan David du 2026-12-12 : « il flotte, c'est une statue qui s'est
## écrasée alors que je t'ai demandé qu'il ait une vraie physique »). Pantin articulé de Godot (PhysicalBoneSimulator3D
## + PhysicalBone3D, moteur Jolt) posé sur le squelette du modèle : des capsules entre les os, reliées par des rotules
## (épaules, hanches, cou, dos) et des charnières (coudes, genoux). À `at_s` après la mort, le clip `death` s'arrête et
## la gravité prend le relais : le corps tombe de son propre poids, rebondit et se pose sur le sol de l'arène.
##
## Présentation seulement (ADR-0005) : le corps de jeu du boss est déjà retiré ; la dépouille ne touche que le décor
## (couche 1), jamais le héros ni les ennemis. Réglages : `bosses.json > <boss> > model > ragdoll`.
##
## L'échelle du modèle (×3,15 pour le Contremaître) n'atteint jamais les corps physiques : chaque corps est posé
## orthonormé à la taille du monde (`body_offset` annule l'échelle), ses capsules sont mesurées en mètres.

## Couche de décor touchée par la dépouille (sol, murs, obstacles).
const WORLD_LAYER := 1

## Couche propre au pantin (aucun autre corps ne la regarde) : une couche vide le mettrait hors collision sous Jolt.
const RAGDOLL_LAYER := 1 << 19

## Couche des dépouilles des petits ennemis : elles se heurtent entre elles et s'empilent, sans toucher un vivant.
const CROWD_LAYER := 1 << 21

## Nœud du simulateur posé sous le squelette.
const SIM_NAME := "Pantin"


## Construit le pantin sous `skel` d'après `cfg` (`model.ragdoll`) ; null si `cfg` ne décrit aucun os du squelette.
## Le simulateur est inactif (influence 0) jusqu'à `start`.
##   var sim := BossRagdoll.build(skeleton, model_cfg["ragdoll"])
static func build(skel: Skeleton3D, cfg: Dictionary) -> PhysicalBoneSimulator3D:
	if skel == null or not skel.is_inside_tree():
		return null
	var prefix := str(cfg.get("prefix", ""))
	var parts: Array = cfg.get("bones", [])
	var sim := PhysicalBoneSimulator3D.new()
	sim.name = SIM_NAME
	sim.influence = 0.0
	skel.add_child(sim)
	var made := 0
	for part: Dictionary in parts:
		var bone := skel.find_bone(prefix + str(part["bone"]))
		var tip := skel.find_bone(prefix + str(part.get("tip", "")))
		if bone < 0:
			continue
		sim.add_child(_body(skel, bone, tip, part, cfg))
		made += 1
	if made == 0:
		sim.queue_free()
		return null
	return sim


## Lâche le pantin : le corps part de la pose courante du clip, avec la vitesse `push` (m/s, monde) en plus.
## `topple` (m/s, monde) bascule le corps : chaque os la reçoit en proportion de sa hauteur au-dessus des pieds (rien
## aux pieds, tout à la tête), si bien que le haut part devant et le corps s'effondre au lieu de rester à genoux.
static func start(sim: PhysicalBoneSimulator3D, push: Vector3, topple := Vector3.ZERO) -> void:
	if sim == null or not is_instance_valid(sim):
		return
	var skel := sim.get_parent() as Skeleton3D
	sim.influence = 1.0
	sim.physical_bones_start_simulation()
	# Chaque corps reprend la pose que le clip a donnée à son os à cet instant (après le départ : le démarrage
	# replace les corps sur le repos du squelette)
	var feet := skel.global_position.y
	var poses := {}
	var top := feet
	for b: Node in sim.get_children():
		var pb := b as PhysicalBone3D
		if pb == null:
			continue
		var bone := skel.find_bone(pb.bone_name)
		var xf := (skel.global_transform * skel.get_bone_global_pose(bone)) * pb.body_offset
		poses[pb] = xf
		top = maxf(top, xf.origin.y)
	for pb: PhysicalBone3D in poses:
		var xf: Transform3D = poses[pb]
		var share := clampf((xf.origin.y - feet) / maxf(top - feet, 0.01), 0.0, 1.0)
		PhysicsServer3D.body_set_state(pb.get_rid(), PhysicsServer3D.BODY_STATE_TRANSFORM, xf)
		PhysicsServer3D.body_set_state(pb.get_rid(), PhysicsServer3D.BODY_STATE_LINEAR_VELOCITY, push + topple * share)


## Affaissement : un corps resté à genoux (équilibre que la physique tient) bascule du côté où il penche déjà, d'une
## vitesse `mps` donnée au haut du corps (en proportion de la hauteur, comme `start`). Renvoie false s'il n'y a rien
## à pousser. `fallback` : direction (monde, horizontale) quand le buste ne penche d'aucun côté.
static func slump(sim: PhysicalBoneSimulator3D, mps: float, fallback: Vector3) -> bool:
	if sim == null or not is_instance_valid(sim) or sim.get_child_count() < 2:
		return false
	var bodies: Array[PhysicalBone3D] = []
	for b: Node in sim.get_children():
		if b is PhysicalBone3D:
			bodies.append(b as PhysicalBone3D)
	var feet := INF
	var top := -INF
	var head := bodies[0].global_position
	for pb in bodies:
		feet = minf(feet, pb.global_position.y)
		if pb.global_position.y > top:
			top = pb.global_position.y
			head = pb.global_position
	var lean := head - bodies[0].global_position   # le premier corps est la racine (bassin)
	lean.y = 0.0
	var dir := lean.normalized() if lean.length() > 0.2 else Vector3(fallback.x, 0.0, fallback.z).normalized()
	for pb in bodies:
		var share := clampf((pb.global_position.y - feet) / maxf(top - feet, 0.01), 0.0, 1.0)
		PhysicsServer3D.body_set_state(pb.get_rid(), PhysicsServer3D.BODY_STATE_SLEEPING, false)
		PhysicsServer3D.body_set_state(pb.get_rid(), PhysicsServer3D.BODY_STATE_LINEAR_VELOCITY,
				pb.linear_velocity + dir * mps * share)
	return true


## Endort le pantin posé : sous Jolt une main coincée sous le buste peut trembler sans fin contre sa charnière ; un
## corps au repos ne bouge plus (comme les dépouilles des jeux d'action, figées une fois tombées).
static func rest(sim: PhysicalBoneSimulator3D) -> void:
	if sim == null or not is_instance_valid(sim):
		return
	for b: Node in sim.get_children():
		if b is PhysicalBone3D:
			var rid := (b as PhysicalBone3D).get_rid()
			PhysicsServer3D.body_set_state(rid, PhysicsServer3D.BODY_STATE_LINEAR_VELOCITY, Vector3.ZERO)
			PhysicsServer3D.body_set_state(rid, PhysicsServer3D.BODY_STATE_ANGULAR_VELOCITY, Vector3.ZERO)
			PhysicsServer3D.body_set_state(rid, PhysicsServer3D.BODY_STATE_SLEEPING, true)


## Hauteur (m, monde) du point le plus bas du pantin et du centre du bassin : pour les tests et les diagnostics.
static func probe(sim: PhysicalBoneSimulator3D) -> Dictionary:
	var low := INF
	var hips := INF
	var still := true
	for b: Node in sim.get_children():
		var pb := b as PhysicalBone3D
		if pb == null:
			continue
		var r := float(pb.get_meta(&"radius_m", 0.0))
		var half := float(pb.get_meta(&"half_m", 0.0))
		var axis := pb.global_basis.y.normalized() * half   # le nœud porte l'échelle du modèle, pas le corps physique
		low = minf(low, minf((pb.global_position + axis).y, (pb.global_position - axis).y) - r)
		if hips == INF:
			hips = pb.global_position.y
		var asleep := bool(PhysicsServer3D.body_get_state(pb.get_rid(), PhysicsServer3D.BODY_STATE_SLEEPING))
		still = still and (asleep or pb.linear_velocity.length() < 0.5)
	return {"low": low, "hips": hips, "still": still}


# --- Construction ---------------------------------------------------------------------------------------------------

## Un corps : capsule de l'os `bone` à son bout `tip` (ou `length` m le long de l'os s'il n'y a pas de bout).
static func _body(skel: Skeleton3D, bone: int, tip: int, part: Dictionary, cfg: Dictionary) -> PhysicalBone3D:
	var world := skel.global_transform
	var scale := world.basis.get_scale().x
	var pose := skel.get_bone_global_pose(bone)
	var a := world * pose.origin
	var b := world * skel.get_bone_global_pose(tip).origin if tip >= 0 \
			else a + (world.basis * pose.basis).y.normalized() * float(part.get("length", 0.5)) * scale
	var dir := (b - a)
	var length := maxf(dir.length(), 0.05)
	var up := dir / length
	var side := up.cross(Vector3.FORWARD if absf(up.dot(Vector3.FORWARD)) < 0.9 else Vector3.RIGHT).normalized()
	var body_basis := Basis(side, up, side.cross(up)).orthonormalized()
	var body_xf := Transform3D(body_basis, (a + b) * 0.5)
	var pb := PhysicalBone3D.new()
	pb.name = "PB_" + str(part["bone"])
	pb.bone_name = skel.get_bone_name(bone)
	pb.body_offset = (world * pose).affine_inverse() * body_xf
	pb.joint_offset = Transform3D(Basis.IDENTITY, Vector3(0.0, -length * 0.5, 0.0))   # rotule à la tête de l'os
	pb.mass = float(part.get("mass", 1.0)) * float(cfg.get("mass_scale", 1.0))
	pb.friction = float(cfg.get("friction", 0.9))
	pb.bounce = float(cfg.get("bounce", 0.05))
	pb.linear_damp = float(cfg.get("linear_damp", 0.1))
	pb.angular_damp = float(cfg.get("angular_damp", 2.0))
	pb.collision_layer = RAGDOLL_LAYER
	pb.collision_mask = WORLD_LAYER
	pb.can_sleep = true
	_joint(pb, str(part.get("joint", "cone")), part)
	var radius := float(part.get("radius", 0.15)) * scale
	var shape := CapsuleShape3D.new()
	shape.radius = radius
	shape.height = maxf(length + radius * 2.0 * float(part.get("cap", 0.6)), radius * 2.0 + 0.01)
	var col := CollisionShape3D.new()
	col.shape = shape
	pb.add_child(col)
	pb.set_meta(&"radius_m", radius)
	pb.set_meta(&"half_m", maxf(shape.height * 0.5 - radius, 0.0))
	pb.global_transform = body_xf
	return pb


## Articulation avec le parent : `cone` (rotule à débattement `swing` et torsion `twist`, en degrés), `hinge`
## (charnière de `lower` à `upper` degrés), `none` (racine du pantin).
static func _joint(pb: PhysicalBone3D, kind: String, part: Dictionary) -> void:
	match kind:
		"hinge":
			pb.joint_type = PhysicalBone3D.JOINT_TYPE_HINGE
			pb.set(&"joint_constraints/angular_limit_enabled", true)
			pb.set(&"joint_constraints/angular_limit_upper", float(part.get("upper", 110.0)))
			pb.set(&"joint_constraints/angular_limit_lower", float(part.get("lower", -5.0)))
			pb.set(&"joint_constraints/angular_limit_bias", 0.3)
			pb.set(&"joint_constraints/angular_limit_softness", 0.9)
			pb.set(&"joint_constraints/angular_limit_relaxation", 1.0)
		"none":
			pb.joint_type = PhysicalBone3D.JOINT_TYPE_NONE
		_:
			pb.joint_type = PhysicalBone3D.JOINT_TYPE_CONE
			pb.set(&"joint_constraints/swing_span", float(part.get("swing", 40.0)))
			pb.set(&"joint_constraints/twist_span", float(part.get("twist", 20.0)))
			pb.set(&"joint_constraints/bias", 0.3)
			pb.set(&"joint_constraints/softness", 0.8)
			pb.set(&"joint_constraints/relaxation", 1.0)
