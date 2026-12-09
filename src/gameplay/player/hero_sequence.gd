extends RefCounted
## Assemble les séquences d'arrivée, de mort, de réapparition et de relève en VRAIS clips de squelette (2026-11-25,
## refonte demandée par Juan David : plus de corps aplati ni de rebond d'échelle). Présentation seulement (ADR-0005).
##
## Une séquence = des poses clés (`entrance > <phase> > keys`) cuites à `FPS` images par seconde dans une Animation
## jouée par le lecteur du héros (bibliothèque `seq`). Chaque clé est :
##   {"t": 0.55, "pose": "impact", "ease": "snap"}   pose nommée (`entrance > poses`) ou en ligne, atteinte au temps t ;
##   {"t": 1.88, "clip": "death", "from": 0.0, "to": 1.0, "ease": "linear", "blend": 0.15}
##                                                   le clip du modèle joué de `from` à `to` (fractions, à l'envers si
##                                                   from > to) entre la clé précédente et t, fondu depuis la pose
##                                                   précédente pendant `blend` s.
## Une pose : {"clip": "idle", "at": 0.0} (image d'un clip), {"proc": "plunge_plant"} (pose fabriquée du Fantassin),
## "rest", ou {"base": <pose>, "ops": [...]} retouchée par cinématique inverse (`PoseBuilder`) dans le repère du corps
## (x à droite, y en haut, z devant le héros, en mètres ; angles en degrés) :
##   {"op": "hips", "bone": "Hips", "up": -0.4, "forward": 0.1, "side": 0.0}
##   {"op": "turn", "bone": "Spine", "axis": "pitch|roll|yaw", "deg": 25}      (pitch > 0 : penche vers l'avant)
##   {"op": "limb", "root": "LeftUpLeg", "mid": "LeftLeg", "end": "LeftFoot", "target": [x, y, z], "pole": [x, y, z],
##    "from": "Hips"}                                  (cible relative à l'os `from` s'il est donné, sinon au sol)
##   {"op": "aim", "bone": "LeftFoot", "child": "LeftToeBase", "dir": [x, y, z]}
##
## Exemple : var seq := HeroSequence.new(skeleton, anim_player, body, cfg["poses"]); seq.install(cfg, ["death"])

const Rules := preload("res://src/gameplay/player/entrance_rules.gd")
const PoseBuilder := preload("res://src/gameplay/player/pose_builder.gd")
const LIBRARY := "seq"
const FPS := 30.0

var skeleton: Skeleton3D
var player: AnimationPlayer
var frame: Node3D
var poses: Dictionary
var _sk_path := ""
var _cache := {}
var _tracks := {}


func _init(p_skeleton: Skeleton3D, p_player: AnimationPlayer, p_frame: Node3D, p_poses: Dictionary) -> void:
	skeleton = p_skeleton
	player = p_player
	frame = p_frame
	poses = p_poses
	_sk_path = str(player.get_node(player.root_node).get_path_to(skeleton))


## Nom complet du clip de la phase dans le lecteur (« seq/arrival »).
static func clip_name(phase: String) -> String:
	return LIBRARY + "/" + phase


## Cuit la phase `phase` (bloc résolu par `EntranceRules.resolve`) et l'ajoute au lecteur. Renvoie sa durée (s), 0 si
## la phase n'a pas de clés utilisables.
func install(phase: String, block: Dictionary) -> float:
	var keys: Variant = block.get("keys", [])
	if not (keys is Array) or (keys as Array).is_empty():
		return 0.0
	var anim := bake(keys as Array)
	var lib: AnimationLibrary
	if player.has_animation_library(LIBRARY):
		lib = player.get_animation_library(LIBRARY)
	else:
		lib = AnimationLibrary.new()
		player.add_animation_library(LIBRARY, lib)
	if lib.has_animation(phase):
		lib.remove_animation(phase)
	lib.add_animation(phase, anim)
	return anim.length


## Animation cuite à partir des clés (voir l'en-tête).
func bake(keys: Array) -> Animation:
	var length := Rules.duration({"keys": keys})
	var anim := Animation.new()
	anim.length = length
	anim.loop_mode = Animation.LOOP_NONE
	var count := skeleton.get_bone_count()
	var rot_tracks := []
	var pos_tracks := []
	for i in count:
		var path := NodePath("%s:%s" % [_sk_path, skeleton.get_bone_name(i)])
		var pt := anim.add_track(Animation.TYPE_POSITION_3D)
		anim.track_set_path(pt, path)
		pos_tracks.append(pt)
		var rt := anim.add_track(Animation.TYPE_ROTATION_3D)
		anim.track_set_path(rt, path)
		rot_tracks.append(rt)
	var steps := maxi(1, ceili(length * FPS))
	for s in steps + 1:
		var t := minf(float(s) / FPS, length)
		var pose := pose_at(keys, t)
		for i in count:
			anim.position_track_insert_key(pos_tracks[i], t, pose[i].origin)
			anim.rotation_track_insert_key(rot_tracks[i], t, pose[i].basis.get_rotation_quaternion())
	return anim


## Pose du squelette (une transformée locale par os) au temps `t` (s) de la séquence `keys`.
func pose_at(keys: Array, t: float) -> Array:
	var seg := Rules.segment(keys, t)
	var i := int(seg["index"])
	var key: Dictionary = keys[i]
	var u := float(seg["u"])
	if key.has("clip"):
		var a := float(key.get("from", 0.0))
		var b := float(key.get("to", 1.0))
		var clip_pose := clip(str(key["clip"]), lerpf(a, b, u), bool(key.get("in_place", false)))
		var blend := float(key.get("blend", 0.0))
		if i > 0 and blend > 0.0:
			var span := float(key.get("t", 0.0)) - float((keys[i - 1] as Dictionary).get("t", 0.0))
			var w := clampf(float(seg.get("raw", 1.0)) * span / blend, 0.0, 1.0)
			if w < 1.0:
				return mix(end_pose(keys[i - 1]), clip_pose, Rules.curve("inout", w))
		return clip_pose
	var target := end_pose(key)
	if i == 0 or u >= 1.0:
		return target
	return mix(end_pose(keys[i - 1]), target, u)


## Pose atteinte à la fin d'une clé.
func end_pose(key: Dictionary) -> Array:
	if key.has("clip"):
		return clip(str(key["clip"]), float(key.get("to", 1.0)), bool(key.get("in_place", false)))
	return pose(key.get("pose", "rest"))


## Mélange de deux poses (`w` = 0 : `a`, 1 : `b`) : rotations interpolées sur la sphère, positions en ligne droite.
static func mix(a: Array, b: Array, w: float) -> Array:
	var out := []
	for i in a.size():
		var ta: Transform3D = a[i]
		var tb: Transform3D = b[i]
		var q := ta.basis.get_rotation_quaternion().slerp(tb.basis.get_rotation_quaternion(), w)
		out.append(Transform3D(Basis(q), ta.origin.lerp(tb.origin, w)))
	return out


## Pose décrite par `spec` (nom de `poses`, ou dictionnaire ; voir l'en-tête).
func pose(spec: Variant) -> Array:
	if spec is String:
		var name := str(spec)
		if _cache.has(name):
			return _cache[name]
		var resolved: Array
		if name == "rest":
			resolved = _rest()
		else:
			resolved = pose(poses.get(name, "rest")) if poses.has(name) else _rest()
		_cache[name] = resolved
		return resolved
	if not (spec is Dictionary):
		return _rest()
	var d := spec as Dictionary
	if d.has("clip"):
		return clip(str(d["clip"]), float(d.get("at", 0.0)), bool(d.get("in_place", false)))
	if d.has("proc"):
		return clip("proc/" + str(d["proc"]), 0.0)
	var base := pose(d.get("base", "rest"))
	var ops: Variant = d.get("ops", [])
	if not (ops is Array) or (ops as Array).is_empty():
		return base
	var pb := PoseBuilder.new(skeleton, frame)
	pb.set_locals(base)
	for op: Variant in ops:
		if op is Dictionary:
			_apply(pb, op as Dictionary)
	return pb.get_locals()


## Image du clip `clip_name` à la fraction `at` de sa durée (os sans piste : repos). Clip absent : repos.
## `in_place` : le bassin garde sa place au sol (x, z du repos) ; le déplacement est donné par la piste `offset`
## (sinon le corps glisserait en arrière en quittant le clip).
func clip(name: String, at: float, in_place := false) -> Array:
	var out := _rest()
	if not player.has_animation(name):
		push_warning("HeroSequence : clip absent « %s »" % name)
		return out
	var anim := player.get_animation(name)
	var t := clampf(at, 0.0, 1.0) * anim.length
	var map := _track_map(name, anim)
	for i in out.size():
		var bone := skeleton.get_bone_name(i)
		var tr: Transform3D = out[i]
		if map.has(bone + ":rot"):
			tr.basis = Basis(anim.rotation_track_interpolate(int(map[bone + ":rot"]), t))
		if map.has(bone + ":pos"):
			tr.origin = anim.position_track_interpolate(int(map[bone + ":pos"]), t)
		if in_place and skeleton.get_bone_parent(i) < 0:
			# Hauteur seule, mesurée selon le haut du MODÈLE : le squelette Tripo est couché (son haut est son +Z)
			var rest := skeleton.get_bone_rest(i).origin
			var up := _skeleton_up()
			tr.origin = rest + up * (tr.origin - rest).dot(up)
		out[i] = tr
	return out


## Haut du modèle (`frame`) exprimé dans le repère du squelette.
func _skeleton_up() -> Vector3:
	var basis := PoseBuilder._relative(skeleton, frame).basis.orthonormalized() if frame != null else Basis.IDENTITY
	return (basis.inverse() * Vector3.UP).normalized()


func _track_map(name: String, anim: Animation) -> Dictionary:
	if _tracks.has(name):
		return _tracks[name]
	var map := {}
	for tr in anim.get_track_count():
		var path := anim.track_get_path(tr)
		if path.get_subname_count() == 0:
			continue
		var bone := str(path.get_concatenated_subnames())
		match anim.track_get_type(tr):
			Animation.TYPE_ROTATION_3D:
				map[bone + ":rot"] = tr
			Animation.TYPE_POSITION_3D:
				map[bone + ":pos"] = tr
	_tracks[name] = map
	return map


func _rest() -> Array:
	var out := []
	for i in skeleton.get_bone_count():
		out.append(skeleton.get_bone_rest(i))
	return out


## Repère du corps : x à droite, y en haut, z devant (−Z de Godot).
static func _vec(v: Variant) -> Vector3:
	if v is Array and (v as Array).size() >= 3:
		return Vector3(float(v[0]), float(v[1]), -float(v[2]))
	return Vector3.ZERO


static func _axis(name: String) -> Vector3:
	match name:
		"roll":
			return Vector3.FORWARD          # > 0 : penche vers la droite
		"yaw":
			return Vector3.UP
	return Vector3.RIGHT * -1.0             # pitch > 0 : penche vers l'avant (haut du corps vers −Z)


func _apply(pb: RefCounted, op: Dictionary) -> void:
	match str(op.get("op", "")):
		"hips":
			var bone := str(op.get("bone", "Hips"))
			var at: Vector3 = pb.call("bone_position", bone)
			pb.call("move_root", bone, at + _vec([op.get("side", 0.0), op.get("up", 0.0), op.get("forward", 0.0)]))
		"turn":
			pb.call("lean", str(op.get("bone", "")), _axis(str(op.get("axis", "pitch"))), deg_to_rad(float(op.get("deg", 0.0))))
		"limb":
			var target := _vec(op.get("target", [0, 0, 0]))
			if op.has("from"):
				target += pb.call("bone_position", str(op["from"]))
			pb.call("reach", str(op["root"]), str(op["mid"]), str(op["end"]), target, _vec(op.get("pole", [0, 0, 1])))
		"aim":
			pb.call("aim", str(op["bone"]), str(op["child"]), _vec(op.get("dir", [0, 0, 1])))
