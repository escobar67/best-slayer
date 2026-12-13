extends SkeletonModifier3D
## Réaction au coup reçu, ajoutée par-dessus le clip en cours (audit AAA 2026-12-09, constat 9) : le buste, la
## poitrine et le cou penchent à l'opposé de l'attaquant (de face : en arrière ; de dos : en avant ; de côté : en
## roulis), montent en `rise_s` puis reviennent en `decay_s`. Le clip joué dessous (course, coup, garde) continue :
## c'est l'équivalent d'une animation additive, sans AnimationTree.
##
## Gel sur coup : tant que le lecteur `mixer` est en mode manuel (`Feedback.hitstop` le fige), la réaction ne
## progresse plus non plus. Présentation seulement (ADR-0005) : ne lit ni n'écrit l'état de partie.
##   var flinch := HeroFlinch.new(); skeleton.add_child(flinch); flinch.configure(cfg, player)
##   flinch.push(hero.global_position - attacker_position)

## Os penchés et part de l'angle de chacun (la somme fait l'angle total).
const BONES := {&"mixamorig_Spine": 0.25, &"mixamorig_Spine1": 0.3, &"mixamorig_Spine2": 0.3, &"mixamorig_Neck": 0.15}

## Angle total au sommet (degrés), montée et retour (s), part de l'angle gardée pour un coup de côté.
var max_deg := 16.0
var rise_s := 0.05
var decay_s := 0.3
var side_share := 0.8
## Lecteur dont le gel (mode manuel) fige aussi la réaction.
var mixer: AnimationMixer

var _t := INF
var _dir := Vector3.ZERO      # sens de la poussée, repère du squelette, horizontal et unitaire
var _strength := 0.0
var _fwd := Vector3.ZERO
var _up := Vector3.UP         # haut du monde dans le repère du squelette (le squelette Tripo est couché : +Z en haut)
var _bound_to: Skeleton3D
var _ids := {}


## Réglages (`heroes/<id>.json > poses > kit`) et lecteur à surveiller pour le gel.
func configure(cfg: Dictionary, p_mixer: AnimationMixer) -> void:
	max_deg = float(cfg.get("flinch_deg", max_deg))
	rise_s = maxf(float(cfg.get("flinch_rise_s", rise_s)), 0.001)
	decay_s = maxf(float(cfg.get("flinch_decay_s", decay_s)), 0.001)
	side_share = float(cfg.get("side_share", side_share))
	mixer = p_mixer


## Lance une réaction : `push_world` = sens dans lequel le coup pousse le héros (monde, de l'attaquant vers lui).
## `strength` 0..1 multiplie l'angle. Une poussée nulle (attaquant inconnu) penche en arrière.
func push(push_world: Vector3, strength := 1.0) -> void:
	var sk := get_skeleton()
	_bind(sk)
	var d := Vector3.ZERO
	if sk != null and push_world.length() > 0.001:
		d = sk.global_basis.orthonormalized().inverse() * Vector3(push_world.x, 0.0, push_world.z)
	d -= _up * d.dot(_up)
	_dir = d.normalized() if d.length() > 0.001 else -_fwd
	_strength = clampf(strength, 0.0, 1.0)
	_t = 0.0


## Part de l'angle au temps `t` après le coup (0 avant, 1 au sommet, 0 après `rise + decay`).
##   HeroFlinch.envelope(0.05, 0.05, 0.3)  # → 1.0
static func envelope(t: float, rise: float, decay: float) -> float:
	if t < 0.0 or t >= rise + decay:
		return 0.0
	if t < rise:
		return t / rise
	var k := 1.0 - (t - rise) / decay
	return k * k


## Angle courant (rad), 0 hors réaction.
func amount() -> float:
	return envelope(_t, rise_s, decay_s) * deg_to_rad(max_deg) * _strength


## Vrai pendant le gel sur coup (lecteur passé en mode manuel par `Feedback.hitstop`).
func frozen() -> bool:
	return mixer != null and is_instance_valid(mixer) \
		and mixer.callback_mode_process == AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_MANUAL


func _bind(sk: Skeleton3D) -> void:
	if sk == null or sk == _bound_to:
		return
	_bound_to = sk
	_up = (sk.global_basis.orthonormalized().inverse() * Vector3.UP).normalized()
	_ids.clear()
	for b: StringName in BONES:
		var i := sk.find_bone(b)
		if i >= 0:
			_ids[i] = float(BONES[b])
	var foot := sk.find_bone("mixamorig_LeftFoot")
	var toe := sk.find_bone("mixamorig_LeftToeBase")
	if foot >= 0 and toe >= 0:
		var v := sk.get_bone_global_rest(toe).origin - sk.get_bone_global_rest(foot).origin
		_fwd = (v - _up * v.dot(_up)).normalized()
	else:
		_fwd = _up.cross(Vector3.RIGHT).normalized()


func _process_modification_with_delta(delta: float) -> void:
	if _t == INF:
		return
	if not frozen():
		_t += delta
	var a := amount()
	if a <= 0.0:
		if _t >= rise_s + decay_s:
			_t = INF
		return
	var sk := get_skeleton()
	if sk == null:
		return
	_bind(sk)
	var right := _fwd.cross(_up)
	var d := _fwd * _dir.dot(_fwd) + right * _dir.dot(right) * side_share
	if d.length() < 0.001:
		return
	var axis := _up.cross(d.normalized()).normalized()   # tourner autour de cet axe penche vers `d`
	var scale := d.length()
	for b: int in _ids:
		var parent := sk.get_bone_parent(b)
		var pg := sk.get_bone_global_pose(parent).basis.get_rotation_quaternion() if parent >= 0 else Quaternion.IDENTITY
		var tilt := Quaternion(axis, a * scale * float(_ids[b]))
		sk.set_bone_pose_rotation(b, (pg.inverse() * tilt * pg * sk.get_bone_pose_rotation(b)).normalized())
