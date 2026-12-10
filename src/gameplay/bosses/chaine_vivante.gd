extends Node
## Chaîne vivante du Contremaître (modèle Tripo « robot steampunk », 2026-12-09, demande de Juan David : « une vraie
## chaîne qui bouge avec une vraie physique de jeu »). Présentation locale seulement (ADR-0005) : rien ici ne lit ni
## n'écrit l'état de partie, aucun hasard ; la simulation ne touche que les 5 os de la chaîne, qui ne déforment que
## les maillons et le crochet.
##
## Méthode : `SpringBoneSimulator3D` (Godot 4.5+, déjà utilisé par `src/gameplay/player/cape_vivante.gd`) sur la
## chaîne d'os `chaine_1` → `crochet` du GLB `assets/models/bosses/bos_contremaitre_robot.glb`, enfants de
## `mixamorig_LeftHand` (fabriqués par le script de correction du GLB, voir la PR). Inertie dans le repère du monde :
## la chaîne traîne quand le boss se déplace ou tourne, se balance au bout du poing, puis retombe sous la gravité.
## Collisions : capsules optionnelles (même format que la cape : os → os, rayon), pour ne pas traverser la jambe.
## Téléportation (réapparition) : simulation remise au repos.
## Réglages : `bosses.json > contremaitre > chaine_vivante` (section absente ou `enabled` faux = chaîne figée).

## Simulateur installé sur le squelette (null si la chaîne n'est pas animée).
var simulator: SpringBoneSimulator3D
var skeleton: Skeleton3D
var _model: Node3D
var _cfg := {}
var _last_pos := Vector3.ZERO
var _has_pos := false


## Installe la chaîne vivante sur `model` (GLB du robot) d'après `cfg`. Renvoie le nœud ajouté sous le modèle, ou
## null si le modèle n'a pas les os de la chaîne ou si les réglages la coupent.
static func install(model: Node, cfg: Dictionary) -> Node:
	if model == null or cfg.is_empty() or not bool(cfg.get("enabled", true)):
		return null
	var sk := model.find_child("Skeleton3D", true, false) as Skeleton3D
	if sk == null:
		return null
	if sk.find_bone(str(cfg.get("root_bone", "chaine_1"))) < 0 or sk.find_bone(str(cfg.get("end_bone", "crochet"))) < 0:
		return null
	var existing := model.get_node_or_null("ChaineVivante")
	if existing != null:
		return existing
	var node: Node = load("res://src/gameplay/bosses/chaine_vivante.gd").new()
	node.name = "ChaineVivante"
	node.process_priority = -100
	model.add_child(node)
	node.call("_build", model as Node3D, sk, cfg)
	return node


func _build(model: Node3D, sk: Skeleton3D, cfg: Dictionary) -> void:
	_model = model
	skeleton = sk
	_cfg = cfg
	var sim := SpringBoneSimulator3D.new()
	sim.name = "ChaineRessorts"
	sim.setting_count = 1
	sim.set_root_bone_name(0, str(cfg.get("root_bone", "chaine_1")))
	sim.set_end_bone_name(0, str(cfg.get("end_bone", "crochet")))
	sim.set_extend_end_bone(0, true)
	sim.set_end_bone_direction(0, SkeletonModifier3D.BONE_DIRECTION_FROM_PARENT)
	sim.set_end_bone_length(0, float(cfg.get("end_length", 0.3)))
	sim.set_center_from(0, SpringBoneSimulator3D.CENTER_FROM_WORLD_ORIGIN)
	sim.set_radius(0, float(cfg.get("radius", 0.05)))
	sim.set_stiffness(0, float(cfg.get("stiffness", 0.05)))
	sim.set_drag(0, float(cfg.get("drag", 0.25)))
	sim.set_gravity(0, float(cfg.get("gravity", 6.0)))
	sim.set_gravity_direction(0, Vector3.DOWN)
	sim.set_rotation_axis(0, SkeletonModifier3D.ROTATION_AXIS_ALL)
	sk.add_child(sim)
	for col: Dictionary in cfg.get("collisions", []):
		var cap := _capsule(sk, col)
		if cap != null:
			sim.add_child(cap)
	simulator = sim
	_last_pos = model.global_position if model.is_inside_tree() else Vector3.ZERO
	_has_pos = model.is_inside_tree()


## Capsule de collision du segment os `bone` -> os `to` (têtes d'os au repos), rayon `radius` (m, repère du squelette).
func _capsule(sk: Skeleton3D, col: Dictionary) -> SpringBoneCollisionCapsule3D:
	var b := sk.find_bone(str(col.get("bone", "")))
	var t := sk.find_bone(str(col.get("to", "")))
	if b < 0 or t < 0:
		return null
	var gb := sk.get_bone_global_rest(b)
	var a := gb.origin
	var e := sk.get_bone_global_rest(t).origin
	var r := float(col.get("radius", 0.2))
	var cap := SpringBoneCollisionCapsule3D.new()
	cap.name = "Col_" + str(col.get("bone", ""))
	cap.bone_name = sk.get_bone_name(b)
	cap.radius = r
	cap.height = a.distance_to(e) + 2.0 * r
	var inv := gb.affine_inverse()
	cap.position_offset = inv * ((a + e) * 0.5)
	cap.rotation_offset = Quaternion(Vector3.UP, (inv.basis * (e - a).normalized()).normalized())
	return cap


func _process(delta: float) -> void:
	advance(delta)


## Surveille les sauts du modèle (réapparition) : au-delà de `teleport_m`, la chaîne est remise au repos au lieu
## d'être tirée à travers l'arène. Appelé à chaque image ; un test l'appelle à pas fixe après `set_process(false)`.
func advance(delta: float) -> void:
	if simulator == null or _model == null or not _model.is_inside_tree() or delta <= 0.0:
		return
	var pos := _model.global_position
	if _has_pos and pos.distance_to(_last_pos) > float(_cfg.get("teleport_m", 6.0)):
		simulator.reset()
	_last_pos = pos
	_has_pos = true


## Position (monde) de chaque articulation simulée, de `chaine_1` au bout du crochet : tests et mesures.
func joint_positions() -> PackedVector3Array:
	var out := PackedVector3Array()
	if simulator == null:
		return out
	for j in simulator.get_joint_count(0):
		var b := simulator.get_joint_bone(0, j)
		out.append(skeleton.global_transform * skeleton.get_bone_global_pose(b).origin)
	return out
