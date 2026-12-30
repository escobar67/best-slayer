extends SkeletonModifier3D
## Enchaînement des gestes sans à-coup (2026-12-30, demande de Juan David). Avant, un nouveau clip se mélangeait à
## l'ancien par un fondu linéaire : au milieu d'un coup, les membres changeaient de vitesse d'un seul coup au début et
## à la fin du fondu. Ici, la coupe est franche dans le lecteur (`play(clip, 0)`) et ce modificateur garde l'écart
## entre la dernière pose affichée et le nouveau clip, avec l'élan de chaque os, puis l'éteint par un ressort amorti
## (« inertialisation »). Le geste part donc de là où le corps était, à la vitesse où il allait.
##
## Les coups restent calés sur le jeu : un coup donne le temps qui lui reste avant l'impact (`lead`), et l'écart suit alors
## une courbe qui finit à cette date (`settle`), pour que la lame soit à sa place au premier tick actif. Gel sur coup :
## tant que le lecteur est en mode manuel (`Feedback.hitstop`), l'écart ne bouge plus. Présentation seulement (ADR-0005).
## Réglages : `feedback.json > hero_motion > inertia`.
##   var inertia := HeroInertia.new(); skeleton.add_child(inertia); inertia.configure(cfg, animation_player)
##   inertia.cut(clip, 0.1)         # à la place de animation_player.play(clip, 0.1)
##   inertia.cut(clip, 0.1, 0.05)   # coup dont l'impact tombe dans 0,05 s

const PREFIX := "mixamorig_"
const HIPS := &"mixamorig_Hips"

## Demi-vie de l'écart (s) = fondu demandé × `halflife_per_blend`, bornée par `halflife_min_s` et `halflife_max_s`.
var halflife_per_blend := 0.42
var halflife_min_s := 0.02
var halflife_max_s := 0.13
## Durée de la mise en place d'un coup = temps avant l'impact × `lead_stretch` (1,25 : il reste 6 % de l'écart à l'impact,
## et le bras arrive sans s'arrêter net).
var lead_stretch := 1.25
## Élan gardé d'un geste à l'autre (rad/s par os), borné pour qu'un moulinet ne fasse pas dépasser le bras.
var max_carry := 9.0
var enabled := true
var mixer: AnimationPlayer

var _bones := PackedInt32Array()
var _hips := -1
var _prev: Array[Quaternion] = []       # dernière pose affichée
var _vel: Array[Vector3] = []           # vitesse angulaire affichée (repère du parent)
var _new_prev: Array[Quaternion] = []   # dernière pose du clip en cours
var _off: Array[Vector3] = []           # écart (vecteur de rotation, repère du parent)
var _off_v: Array[Vector3] = []
var _hip_prev := Vector3.ZERO
var _hip_vel := Vector3.ZERO
var _hip_new_prev := Vector3.ZERO
var _hip_off := Vector3.ZERO
var _hip_off_v := Vector3.ZERO
var _primed := false
var _pending := 0.0      # demi-vie d'une coupe demandée, pas encore vue par le squelette (0 = aucune)
var _age := 0            # images depuis la coupe (l'élan du nouveau clip n'est connu qu'à la deuxième)
var _half := 0.0         # demi-vie en cours (0 = aucun écart)
var _pending_span := 0.0
var _span := 0.0         # durée de la mise en place d'un coup (s), 0 = ressort à demi-vie
var _t := 0.0            # temps écoulé depuis la coupe (s)
var _from: Array[Vector3] = []      # écart au départ d'un coup, et élan du corps à ce moment
var _from_v: Array[Vector3] = []
var _hip_from := Vector3.ZERO
var _hip_from_v := Vector3.ZERO


## Réglages (`feedback.json > hero_motion > inertia`) et lecteur dont les clips sont enchaînés.
func configure(cfg: Dictionary, player: AnimationPlayer) -> void:
	mixer = player
	enabled = bool(cfg.get("enabled", true))
	halflife_per_blend = float(cfg.get("halflife_per_blend", halflife_per_blend))
	halflife_min_s = maxf(float(cfg.get("halflife_min_s", halflife_min_s)), 0.001)
	halflife_max_s = maxf(float(cfg.get("halflife_max_s", halflife_max_s)), halflife_min_s)
	lead_stretch = maxf(float(cfg.get("lead_stretch", lead_stretch)), 0.5)
	max_carry = maxf(float(cfg.get("max_carry_rad_s", max_carry)), 0.0)


## Joue `clip` sur le lecteur : coupe franche et écart éteint par ce modificateur, ou fondu ordinaire de `blend` s si
## l'inertie est coupée. Un fondu nul ou négatif reste une coupe nette (poses imposées par une séquence). `lead` : temps
## (s) avant l'impact du coup, 0 pour un geste sans impact.
func cut(clip: String, blend: float, lead := 0.0) -> void:
	if not enabled or not active or not _primed or blend <= 0.0:
		mixer.play(clip, blend)
		return
	mixer.play(clip, 0.0)
	mixer.advance(0.0)   # pose du nouveau clip dès cette image : l'écart se mesure contre elle, pas contre l'ancien clip
	_pending = clampf(blend * halflife_per_blend, halflife_min_s, halflife_max_s)
	_pending_span = lead * lead_stretch


## Part de l'écart de départ (x) et de l'élan × durée (y) encore visible à la fraction `s` d'une mise en place : la courbe
## part à la vitesse du corps et finit à l'arrêt, sans à-coup (polynôme de degré 5). Pure.
##   HeroInertia.settle(0.8)   # → (0.058, 0.032)
static func settle(s: float) -> Vector2:
	if s >= 1.0:
		return Vector2.ZERO
	var c := s * s * s
	return Vector2(1.0 - c * (10.0 - 15.0 * s + 6.0 * s * s), s - c * (6.0 - 8.0 * s + 3.0 * s * s))


## Part de l'écart de départ encore visible après `t` s, pour une demi-vie `half` (ressort critique, départ arrêté). Pure.
##   HeroInertia.decay(0.0, 0.04)   # → 1.0
static func decay(t: float, half: float) -> float:
	var y := 2.0 * log(2.0) / maxf(half, 0.0001)
	return (1.0 + y * t) * exp(-y * t)


## Plus grand écart encore appliqué (rad), 0 quand le clip joue tel quel. Pour les tests.
func residual() -> float:
	var m := 0.0
	if _half > 0.0:
		for v in _off:
			m = maxf(m, v.length())
	return m


func _bind(sk: Skeleton3D) -> void:
	_bones.clear()
	for b in sk.get_bone_count():
		var n := sk.get_bone_name(b)
		# Doigts exclus (main soudée du modèle Tripo), cape et lames aussi (elles ont leur propre physique)
		if n.begins_with(PREFIX) and not (n.contains("Hand") and not n.ends_with("Hand")) and not n.ends_with("_End"):
			_bones.append(b)
	_hips = sk.find_bone(HIPS)
	for a: Array in [_prev, _new_prev]:
		a.resize(_bones.size())
	for a: Array in [_vel, _off, _off_v, _from, _from_v]:
		a.resize(_bones.size())


func _process_modification_with_delta(delta: float) -> void:
	var sk := get_skeleton()
	if sk == null or not enabled:
		return
	if _bones.is_empty():
		_bind(sk)
		if _bones.is_empty() or _hips < 0:
			enabled = false
			return
	var frozen := mixer != null and is_instance_valid(mixer) \
		and mixer.callback_mode_process == AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_MANUAL
	var dt := 0.0 if frozen else delta
	var starting := _pending > 0.0 and _primed
	if starting:
		_half = _pending
		_span = _pending_span
		_t = 0.0
		_age = 0
	_pending = 0.0
	var y := 2.0 * log(2.0) / _half if _half > 0.0 else 0.0
	var e := exp(-y * dt)
	_t += 0.0 if starting else dt
	var shape := settle(_t / _span) if _span > 0.0 else Vector2.ZERO
	var biggest := 0.0
	for i in _bones.size():
		var b := _bones[i]
		var now := sk.get_bone_pose_rotation(b)
		var out := now
		if _half > 0.0:
			if starting:
				# La pose affichée continue sur son élan : c'est elle, et non le clip coupé, qui fixe l'écart
				var ahead := _turn(_vel[i] * dt) * _prev[i]
				_off[i] = _vec(ahead * now.inverse())
				_off_v[i] = Vector3.ZERO
				_from[i] = _off[i]
				_from_v[i] = Vector3.ZERO
			elif dt > 0.0:
				if _age == 1:
					_off_v[i] = (_vel[i] - _vec(now * _new_prev[i].inverse()) / dt).limit_length(max_carry)
					_from_v[i] = _off_v[i]
			if _span > 0.0:
				_off[i] = _off[i] if starting else _from[i] * shape.x + _from_v[i] * (_span * shape.y)
			elif not starting and dt > 0.0:
				var j := _off_v[i] + _off[i] * y
				_off[i] = (_off[i] + j * dt) * e
				_off_v[i] = (_off_v[i] - j * y * dt) * e
			biggest = maxf(biggest, _off[i].length_squared())
			out = (_turn(_off[i]) * now).normalized()
			sk.set_bone_pose_rotation(b, out)
		if dt > 0.0:
			if _primed and not (starting or _age == 1 and _half > 0.0):
				_vel[i] = (_vec(out * _prev[i].inverse()) / dt).limit_length(max_carry * 2.0)
			_prev[i] = out
			_new_prev[i] = now
	_hips_step(sk, dt, starting, y, e, shape)
	if dt > 0.0:
		_primed = true
		if _half > 0.0:
			_age += 1
			if _age > 2 and biggest < 0.00002 and _hip_off.length_squared() < 0.0000001:
				_half = 0.0


## Même ressort pour la position du bassin (repère du parent).
func _hips_step(sk: Skeleton3D, dt: float, starting: bool, y: float, e: float, shape: Vector2) -> void:
	var now := sk.get_bone_pose_position(_hips)
	var out := now
	if _half > 0.0:
		if starting:
			_hip_off = _hip_prev + _hip_vel * dt - now
			_hip_off_v = Vector3.ZERO
			_hip_from = _hip_off
			_hip_from_v = Vector3.ZERO
		elif dt > 0.0:
			if _age == 1:
				_hip_off_v = _hip_vel - (now - _hip_new_prev) / dt
				_hip_from_v = _hip_off_v
		if _span > 0.0:
			if not starting:
				_hip_off = _hip_from * shape.x + _hip_from_v * (_span * shape.y)
		elif not starting and dt > 0.0:
			var j := _hip_off_v + _hip_off * y
			_hip_off = (_hip_off + j * dt) * e
			_hip_off_v = (_hip_off_v - j * y * dt) * e
		out = now + _hip_off
		sk.set_bone_pose_position(_hips, out)
	if dt > 0.0:
		if _primed and not (starting or _age == 1 and _half > 0.0):
			_hip_vel = (out - _hip_prev) / dt
		_hip_prev = out
		_hip_new_prev = now


## Rotation → vecteur (axe × angle), par le chemin le plus court.
static func _vec(q: Quaternion) -> Vector3:
	if q.w < 0.0:
		q = -q
	var v := Vector3(q.x, q.y, q.z)
	var s := v.length()
	return v * 2.0 if s < 0.0001 else v * (2.0 * atan2(s, q.w) / s)


static func _turn(v: Vector3) -> Quaternion:
	var a := v.length()
	return Quaternion.IDENTITY if a < 0.00001 else Quaternion(v / a, a)
