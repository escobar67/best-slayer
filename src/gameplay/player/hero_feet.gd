extends SkeletonModifier3D
## Pieds plantés au sol (2026-12-30, demande de Juan David : « les pieds ne glissent plus »). Trois corrections, posées
## par-dessus le clip en cours :
## 1. course : la foulée est allongée ou raccourcie d'avant en arrière (`stride`) pour couvrir la distance réellement
##    parcourue, ce que la seule cadence ne peut pas faire sans pédaler ;
## 2. appui : un pied qui touche le sol y reste, le corps passe au-dessus, puis il repart avec le clip ;
## 3. coup avec élan (combo, sort) : quand le corps s'éloigne trop d'un pied posé, le pied fait un vrai petit pas ;
## 4. sol : aucune semelle ne passe sous la dalle (`lift_for`), et un pied que le clip traîne au ras du sol se lève.
## Les jambes suivent par cinématique inverse (hanche, genou, cheville), le genou garde son sens. Sur une pente, une marche
## ou un débris, chaque pied se pose à la hauteur du sol sous lui (un rayon par pied).
## Au-delà de 60 images par seconde, le corps avance par à-coups (ticks physiques) : appuis et vitesses se mesurent sur sa
## position prolongée entre deux ticks (`_ahead`). Le pied posé garde donc sa place par rapport au corps entre deux ticks :
## vissé au monde, il ferait trembler le genou à chaque tick.
##
## Le nœud annonce aussi chaque appui (`stepped`) : `hero_footsteps.gd` en fait le bruit de pas, calé sur l'image.
## Rien en l'air, en ruée, en lévitation, à terre ou pendant une séquence. Présentation seulement (ADR-0005) : lit l'état
## du héros, ne l'écrit jamais. Réglages : `feedback.json > hero_motion > feet`.
##   var feet := HeroFeet.new(); skeleton.add_child(feet); feet.configure(cfg, hero)
##   feet.stride = 1.12     # posé par l'animateur à chaque image de course (1 = foulée du clip)

## Un pied vient de se poser : côté (0 gauche, 1 droit), point du sol (monde), force 0..1 (1 = pleine course).
signal stepped(side: int, at: Vector3, strength: float)

## État d'un pied entre deux images.
class Foot:
	var low := false            # au ras du sol dans le clip
	var locked := false         # posé : `lock` est son point d'appui (monde)
	var lock := Vector3.ZERO
	var off := Vector3.ZERO     # écart appliqué au clip
	var off_v := Vector3.ZERO   # sa vitesse : le pied quitte son appui sans à-coup
	var seen := false           # `last` et `body` sont valables
	var last := Vector3.ZERO    # plante du pied voulue par le clip (monde), image précédente
	var body := Vector3.ZERO    # la même, par rapport au héros
	var step := -1.0            # avancée du pas réflexe (−1 = aucun)
	var from := Vector3.ZERO
	var out := Vector3.ZERO     # cheville affichée
	var quiet := 0.0            # temps depuis le dernier appui annoncé (s)
	var raised := 0.0           # plus grande hauteur affichée depuis le dernier appui annoncé (m)
	var rise := 0.0             # hauteur du sol sous ce pied par rapport au sol sous le héros (m), lissée
	var shown := Vector3.ZERO   # plante affichée à l'image précédente (monde), si `lift_seen`
	var lift_seen := false
	var lift := 0.0             # hauteur ajoutée au clip (m) : sol et pied traîné


const SIDES := ["Left", "Right"]

## Pied considéré au sol sous cette hauteur au-dessus de son repos (m) ; il décolle au-dessus de `leave_m`.
var contact_m := 0.035
var leave_m := 0.075
## Un pied posé qui bouge plus vite que cela dans le clip (m/s) fait un pas voulu par l'animation : on le laisse aller.
var clip_step_mps := 1.6
## Écart toléré avec le clip pendant un appui en course (m), et distance qui déclenche un pas hors course (m).
var run_slack_m := 0.16
var step_trigger_m := 0.2
var step_time_s := 0.13
var step_height_m := 0.09
## Au-delà, le pied suit le clip (téléportation, demi-tour) ; retour au clip après un appui (s, demi-vie).
var max_drift_m := 0.6
var release_half_s := 0.045
## Garde au sol d'un pied qui voyage au ras de la dalle (m) : un pas, pas un glissement. Lissage de cette hauteur (s).
var drag_clear_m := 0.07
var lift_half_s := 0.022
## Les mêmes seuils en course (m) : contact plus tôt (la foulée est vive), jambe qui passe à peine levée.
var run_contact_m := 0.06
var run_clear_m := 0.03
## Course : quand les deux pieds sont en l'air, le bassin descend d'une part de la hauteur du pied le plus bas (borné, m).
## La foulée garde son élan mais le corps pèse : les pieds passent plus de temps au sol.
var run_sink_share := 0.9
var run_sink_max_m := 0.26
var sink_half_s := 0.03
## Un pied ne sonne en se posant que s'il s'est levé d'au moins cela (m).
var heard_m := 0.05
## La même hauteur sur place, plus grande : un combo piétine, seuls ses vrais pas doivent s'entendre.
var heard_still_m := 0.12
## Vitesse du héros (m/s) à partir de laquelle un pas sonne à pleine force.
var full_speed := 6.0

## Foulée voulue par l'animateur (1 = celle du clip) ; ne vaut que si `running`.
var stride := 1.0
var running := false
## Le clip d'arrêt de course joue (posé par l'animateur) : le pied qui avance encore fait un vrai pas, levé, au lieu de
## traîner sur la dalle, et se pose dès qu'il ralentit sous `brake_step_mps`.
var braking := false
var brake_step_mps := 2.4
var brake_clear_m := 0.1
var brake_glide_mult := 2.0
## Côté de la jambe qui frappe (0 gauche, 1 droite, −1 aucune), posé par l'animateur : le clip lève déjà ce pied, la garde
## d'un pied traîné (`drag_clear_m`) le ferait sursauter au départ du coup.
var kicking := -1
var hero: CharacterBody3D

var _bones: Array = []       # par côté : [cuisse, mollet, cheville, orteils]
var _rest_h: Array = []      # par côté : hauteur de repos [cheville, orteils] (m, monde, modèle à l'échelle)
var _st: Array = []          # par côté : état (voir `_new_state`)
var _w := 0.0
var _hero_prev := Vector3.ZERO
var _hero_vel := Vector3.ZERO
var _ahead := Vector3.ZERO   # avance du corps depuis le dernier tick physique, pas encore affichée (m)
var _still := 0.0            # temps depuis le dernier déplacement du corps (s)
var _tick_vel := Vector3.ZERO
var _yaw_prev := 0.0
var _yaw_rate := 0.0
var _stretch := 1.0      # foulée appliquée, lissée (la course démarre et s'arrête sans saut du pied)
var _sink := 0.0         # abaissement du bassin en course (m)
var _hips := -1
var _bound: Skeleton3D
var _enabled := true
var _air := 0.0          # temps depuis le dernier contact du corps avec le sol (s)


## Réglages et héros suivi.
func configure(cfg: Dictionary, p_hero: CharacterBody3D) -> void:
	hero = p_hero
	_enabled = bool(cfg.get("enabled", true))
	for k: String in ["contact_m", "leave_m", "clip_step_mps", "run_slack_m", "step_trigger_m", "step_time_s",
			"step_height_m", "max_drift_m", "release_half_s", "full_speed", "drag_clear_m", "lift_half_s", "run_contact_m", "run_clear_m",
			"brake_step_mps", "brake_clear_m", "brake_glide_mult", "run_sink_share", "run_sink_max_m", "sink_half_s", "heard_m", "heard_still_m"]:
		if cfg.has(k):
			set(k, float(cfg[k]))


## Cadence et foulée d'une course : le clip couvre `ground_mps` à vitesse 1, le héros va à `speed`. La cadence prend la
## part `cadence_share` de l'écart (en puissance), la foulée le reste, borné à [`lo`, `hi`]. Renvoie (cadence, foulée). Pure.
##   HeroFeet.gait(7.0, 5.6, 0.5, 0.8, 1.25)   # → (1.118, 1.118)
static func gait(speed: float, ground_mps: float, cadence_share: float, lo: float, hi: float) -> Vector2:
	var ratio := clampf(speed / maxf(ground_mps, 0.1), 0.35, 1.9)
	var stretch := clampf(pow(ratio, 1.0 - cadence_share), lo, hi)
	return Vector2(ratio / stretch, stretch)


## Hauteur à ajouter à un pied (m). `h` = hauteur de la semelle dans le clip par rapport au sol (négatif = dessous),
## `speed` = sa vitesse au sol (m/s), `clear` = garde d'un pied qui voyage. Un pied posé (`planted`) reste au contact. Pure.
##   HeroFeet.lift_for(-0.12, 0.0, true, 0.07)   # → 0.12
static func lift_for(h: float, speed: float, planted: bool, clear: float) -> float:
	return maxf((0.0 if planted else smoothstep(1.0, 4.0, speed) * clear) - h, 0.0)


## Pied `side` posé en ce moment (tests et diagnostic).
func planted(side: int) -> bool:
	return not _st.is_empty() and (_st[side] as Foot).locked and _w > 0.5


## Le pied `side` fait un pas réflexe : il se déplace en l'air, exprès (tests et diagnostic).
func stepping(side: int) -> bool:
	return not _st.is_empty() and (_st[side] as Foot).step >= 0.0


## Position monde affichée de la cheville `side` à la dernière image (tests).
func foot_position(side: int) -> Vector3:
	return (_st[side] as Foot).out if not _st.is_empty() else Vector3.ZERO


func _bind(sk: Skeleton3D) -> void:
	_bound = sk
	_hips = sk.find_bone("mixamorig_Hips")
	_bones.clear()
	_rest_h.clear()
	_st.clear()
	var s := sk.global_basis.get_scale().y
	var up := (sk.global_basis.orthonormalized().inverse() * Vector3.UP).normalized()
	for side: String in SIDES:
		var ids := PackedInt32Array()
		for b: String in ["UpLeg", "Leg", "Foot", "ToeBase"]:
			ids.append(sk.find_bone("mixamorig_" + side + b))
		if -1 in ids:
			_enabled = false
			return
		_bones.append(ids)
		_rest_h.append([sk.get_bone_global_rest(ids[2]).origin.dot(up) * s, sk.get_bone_global_rest(ids[3]).origin.dot(up) * s])
		_st.append(Foot.new())


## Le héros est debout, au sol, sans ruée ni séquence : ses pieds peuvent être plantés. Le contact du corps saute un tick
## sur deux pendant un coup : une perte de moins de 0,12 s ne compte pas, sauf s'il monte (saut).
func _can_plant() -> bool:
	return _air < 0.12 and hero.velocity.y < 0.5 and hero.get("is_dashing") != true and hero.get("_dead") != true \
		and hero.get("_plunging") != true


func _process_modification_with_delta(delta: float) -> void:
	var sk := get_skeleton()
	if not _enabled or sk == null or hero == null or not is_instance_valid(hero) or delta <= 0.0:
		return
	if sk != _bound:
		_bind(sk)
		if not _enabled:
			return
	var pos := hero.global_position
	var moved := pos - _hero_prev
	_still += delta
	var tick := 1.0 / Engine.physics_ticks_per_second
	if moved.length_squared() > 0.0000001:
		_tick_vel = moved / maxf(roundf(_still / tick) * tick, tick)
		_still = 0.0
	elif _still > tick * 2.5:
		_tick_vel = Vector3.ZERO
	var vel := _tick_vel
	var yaw := sk.global_rotation.y
	_yaw_rate = lerpf(_yaw_rate, angle_difference(_yaw_prev, yaw) / delta, 0.5)
	_yaw_prev = yaw
	var jumped := moved.length() > 1.0
	_hero_prev = pos
	# Le corps avance par ticks physiques : vitesse lissée, pour la direction de la foulée et l'anticipation du pas
	_hero_vel = Vector3.ZERO if jumped else _hero_vel.lerp(Vector3(vel.x, 0.0, vel.z), 1.0 - exp(-18.0 * delta))
	# Corps qui freine : la vitesse lissée avance encore quand il est arrêté, et le pied posé tremblait de 3 cm par tick.
	# Un allié en réseau se déplace sans `velocity` : sa vitesse mesurée fait foi tant qu'il bouge.
	var pace := Vector2(hero.velocity.x, hero.velocity.z).length()
	if pace < 0.05 and _still < tick * 1.2:
		pace = Vector2(_tick_vel.x, _tick_vel.z).length()
	_ahead = Vector3(_hero_vel.x, 0.0, _hero_vel.z).limit_length(pace) * Engine.get_physics_interpolation_fraction() * tick
	_stretch = lerpf(_stretch, stride if running else 1.0, 1.0 - exp(-12.0 * delta))
	_air = 0.0 if hero.is_on_floor() else _air + delta
	var able := _can_plant() and not jumped
	_w = move_toward(_w, 1.0 if able else 0.0, delta * (9.0 if able else 14.0))
	if _w <= 0.0:
		for s in 2:
			_st[s] = Foot.new()
		return
	var xf := sk.global_transform
	_weigh(sk, xf, delta, pos.y)
	var n := hero.get_floor_normal() if hero.is_on_floor() else Vector3.UP
	for side in 2:
		_foot(sk, xf, side, delta, pos, n)


## Hauteur de la semelle `side` au-dessus du sol sous le héros, dans la pose en cours (m).
func _sole(sk: Skeleton3D, xf: Transform3D, side: int, ground: float) -> float:
	var ids: PackedInt32Array = _bones[side]
	return minf((xf * sk.get_bone_global_pose(ids[2]).origin).y - float(_rest_h[side][0]),
		(xf * sk.get_bone_global_pose(ids[3]).origin).y - float(_rest_h[side][1])) - ground


## Poids de la course : le bassin descend quand aucun pied ne touche (voir `run_sink_share`).
func _weigh(sk: Skeleton3D, xf: Transform3D, delta: float, ground: float) -> void:
	var want := 0.0
	if running and _hips >= 0:
		want = clampf(minf(_sole(sk, xf, 0, ground), _sole(sk, xf, 1, ground)) * run_sink_share, 0.0, run_sink_max_m)
	_sink = lerpf(want, _sink, pow(0.5, delta / maxf(sink_half_s, 0.001)))
	if _sink * _w < 0.001 or _hips < 0:
		return
	var parent := sk.get_bone_parent(_hips)
	var frame := (xf * sk.get_bone_global_pose(parent)).basis if parent >= 0 else xf.basis
	sk.set_bone_pose_position(_hips, sk.get_bone_pose_position(_hips) + frame.inverse() * (Vector3.DOWN * _sink * _w))


func _foot(sk: Skeleton3D, xf: Transform3D, side: int, delta: float, pos: Vector3, n: Vector3) -> void:
	var ids: PackedInt32Array = _bones[side]
	var st: Foot = _st[side]
	var other: Foot = _st[1 - side]
	var hip := xf * sk.get_bone_global_pose(ids[0]).origin
	var knee := xf * sk.get_bone_global_pose(ids[1]).origin
	var ankle := xf * sk.get_bone_global_pose(ids[2]).origin
	var toe := xf * sk.get_bone_global_pose(ids[3]).origin
	# Point d'appui : la plante du pied. Le talon peut se lever, la plante ne glisse pas ; l'écart vaut pour tout le pied.
	var target := toe
	# 1. Foulée : l'écart avant-arrière entre le pied et la hanche est étiré dans le sens de la marche
	var speed := _hero_vel.length()
	var dir := _hero_vel / speed if speed > 0.5 else Vector3.ZERO
	target += dir * (toe - hip).dot(dir) * (_stretch - 1.0)
	# Pente : hauteur du sol sous ce pied par rapport au sol sous le héros
	st.rise = lerpf(_ground_under(target, pos, n), st.rise, pow(0.5, delta / 0.03)) if st.seen else 0.0
	target.y += st.rise
	var h := minf(ankle.y - pos.y - float(_rest_h[side][0]), toe.y - pos.y - float(_rest_h[side][1]))
	var body := toe - pos   # position du pied par rapport au corps : ce que fait le clip lui-même
	var clip_v := Vector2(body.x - st.body.x, body.z - st.body.z).length() / delta if st.seen else 0.0
	var smooth := target + _ahead   # là où le pied serait si le corps avançait à chaque image
	var world_v := Vector2(smooth.x - st.last.x, smooth.z - st.last.z).length() / delta if st.seen else 0.0
	# En course, seul un pied qui recule sous le corps est en appui (un pied qui passe au ras du sol vers l'avant ne l'est pas)
	var sweep := (body - st.body).dot(dir) / delta if st.seen else 0.0
	var pushing := st.seen and sweep < -0.26 * speed
	st.body = body
	st.last = smooth
	st.seen = true
	st.quiet = st.quiet + delta
	st.low = h < (leave_m if st.low else (run_contact_m if running else contact_m))
	# Demi-tour sec vers une cible : les pieds tournent avec le corps au lieu de rester vissés
	var hold: bool = st.low and absf(_yaw_rate) < 14.0 and (pushing if running else minf(clip_v, world_v) < (brake_step_mps if braking else clip_step_mps))
	var before := st.off
	# La course, ou un coup de cette jambe, la reprend là où le pas réflexe l'a laissée : poursuivi pendant le coup, le
	# pas tirait le pied vers le sol au moment où il monte (à-coup de 57 rad/s au 2e enchaînement en course)
	if running or side == kicking and h > contact_m:
		st.step = -1.0
	if st.step >= 0.0:
		_advance_step(st, smooth, delta, side)
	elif hold:
		if not st.locked:
			st.locked = true
			st.lock = smooth + st.off
		var drift := Vector3(st.lock.x - smooth.x, 0.0, st.lock.z - smooth.z)
		if drift.length() > max_drift_m:
			st.lock = smooth
			drift = Vector3.ZERO
		elif running:
			if drift.length() > run_slack_m:
				st.lock = smooth + drift.limit_length(run_slack_m)
				drift = drift.limit_length(run_slack_m)
		elif drift.length() > step_trigger_m and (other.step < 0.0 or other.step > 0.6 or drift.length() > step_trigger_m * 1.6):
			# Un pied après l'autre, sauf si le corps file : attendre ferait sauter le pied d'un coup
			st.step = 0.0
			st.from = smooth + drift
		st.off = drift
	else:
		st.locked = false
		# Ressort amorti qui part de la vitesse du pied : il quitte le sol en accélérant, pas d'un coup
		var y := 2.0 * log(2.0) / maxf(release_half_s, 0.001)
		var j := st.off_v + st.off * y
		var e := exp(-y * delta)
		st.off = (st.off + j * delta) * e
		st.off_v = (st.off_v - j * y * delta) * e
	if hold or st.step >= 0.0:
		st.off_v = ((st.off - before) / delta).limit_length(9.0)
	target += st.off
	var carried := target + _ahead
	var glide := Vector2(carried.x - st.shown.x, carried.z - st.shown.z).length() / delta if st.lift_seen else 0.0
	st.shown = carried
	st.lift_seen = true
	# En course, la jambe qui passe se lève à peine : une vraie garde ferait flotter le héros
	var want := lift_for(h, glide, st.locked or st.step >= 0.0, run_clear_m if running else (0.0 if side == kicking else drag_clear_m))
	if braking and not running:   # pas d'arrêt : levé tant qu'il avance, même lentement (pleine garde dès 2 m/s)
		want = lift_for(h, glide * brake_glide_mult, st.locked or st.step >= 0.0, brake_clear_m)
	if running and st.locked and h > 0.0:
		want = -h   # la semelle d'appui touche vraiment la dalle
	# Il monte vite (le pied part), redescend plus doucement (il se pose) ; un pied d'appui relâché n'est pas arraché du sol
	var half := lift_half_s * (0.5 if running else 1.0)
	if want > st.lift:
		half = lift_half_s * (0.45 if st.lift >= 0.0 else 1.2)
	st.lift = maxf(lerpf(want, st.lift, pow(0.5, delta / maxf(half, 0.001))), -h - 0.025)
	target.y += st.lift
	# Le pas s'entend quand la semelle touche, pas quand l'appui se verrouille : pendant un coup, le pied se pose en bougeant
	var sole := h + st.lift
	st.raised = maxf(st.raised, sole)
	if st.raised > (heard_m if running else heard_still_m) and st.step < 0.0 and (st.locked or not running and sole < 0.02):
		_announce(st, side, target, clampf(maxf(speed / full_speed, st.raised * 1.6), 0.25, 1.0))
	target = ankle + (target - toe) * _w
	st.out = target
	if target.distance_squared_to(ankle) > 0.000004:
		_solve(sk, xf, ids, hip, knee, ankle, target)


## Hauteur du sol sous `at` par rapport au sol sous le héros `pos` (m), bornée : au bord d'un vide ou contre un mur, la
## pente `n` sous le héros sert de repli.
func _ground_under(at: Vector3, pos: Vector3, n: Vector3) -> float:
	var query := PhysicsRayQueryParameters3D.create(Vector3(at.x, pos.y + 0.45, at.z), Vector3(at.x, pos.y - 0.35, at.z), 1, [hero.get_rid()])
	var hit := hero.get_world_3d().direct_space_state.intersect_ray(query)
	if not hit.is_empty() and (hit["normal"] as Vector3).y > 0.7 and not hit["collider"] is CharacterBody3D:
		return clampf((hit["position"] as Vector3).y - pos.y, -0.3, 0.3)
	if n.y > 0.5 and n.y < 0.9995:
		return clampf(-(n.x * (at.x - pos.x) + n.z * (at.z - pos.z)) / n.y, -0.3, 0.3)
	return 0.0


## Pas réflexe hors course : le pied quitte son appui et rejoint le clip en arc, un peu devant le corps qui avance.
func _advance_step(st: Foot, target: Vector3, delta: float, side: int) -> void:
	st.step = st.step + delta / maxf(step_time_s, 0.02)
	var k := minf(st.step, 1.0)
	var goal := target + (_hero_vel * step_time_s * 0.5).limit_length(step_trigger_m * 0.8)
	var at := st.from.lerp(goal, smoothstep(0.0, 1.0, k))
	at.y = target.y + pow(sin(PI * k), 2.0) * step_height_m
	st.off = at - target
	if k >= 1.0:
		st.step = -1.0
		st.locked = true
		st.lock = Vector3(at.x, target.y, at.z)
		st.off = Vector3(at.x - target.x, 0.0, at.z - target.z)
		_announce(st, side, st.lock, 0.45)


func _announce(st: Foot, side: int, at: Vector3, strength: float) -> void:
	if st.quiet < (0.14 if running else 0.24) or _w < 0.4:
		return
	st.quiet = 0.0
	st.raised = 0.0
	stepped.emit(side, at, strength)


## Allonge de la jambe : exacte jusqu'à 96 % de sa longueur, puis ralentie pour ne jamais se tendre d'un coup (un genou
## presque droit pivote de plusieurs degrés pour un millimètre). Pure.
##   HeroFeet.soft_reach(0.5, 1.0)   # → 0.5
static func soft_reach(dist: float, leg: float) -> float:
	var knee := leg * 0.96
	var room := leg * 0.999 - knee
	return dist if dist <= knee else knee + room * (1.0 - exp(-(dist - knee) / room))


## Cinématique inverse à deux os : la cheville rejoint `goal`, le genou plie dans son plan d'origine, le pied garde
## l'orientation du clip.
func _solve(sk: Skeleton3D, xf: Transform3D, ids: PackedInt32Array, hip: Vector3, knee: Vector3, ankle: Vector3, goal: Vector3) -> void:
	var a := hip.distance_to(knee)
	var b := knee.distance_to(ankle)
	var to := goal - hip
	var dist := maxf(soft_reach(to.length(), a + b), absf(a - b) + 0.01)
	if to.length() < 0.01:
		return
	var axis := to.normalized()
	# Sens du genou : celui du clip, tourné avec la jambe ; une jambe presque droite plie vers l'avant du pied
	var clip_axis := (ankle - hip).normalized()
	var bend := knee - hip
	bend -= clip_axis * bend.dot(clip_axis)
	var toe_dir := xf.basis * (sk.get_bone_global_pose(ids[3]).origin - sk.get_bone_global_pose(ids[2]).origin)
	toe_dir -= clip_axis * toe_dir.dot(clip_axis)
	bend = Quaternion(clip_axis, axis) * (bend + toe_dir.normalized() * 0.03)
	bend -= axis * bend.dot(axis)
	bend = bend.normalized()
	var c := (a * a + dist * dist - b * b) / (2.0 * a * dist)
	var new_knee := hip + axis * a * c + bend * a * sqrt(maxf(1.0 - c * c, 0.0))
	var new_ankle := hip + axis * dist
	var inv := xf.basis.orthonormalized().inverse()
	var foot_rot := sk.get_bone_global_pose(ids[2]).basis.get_rotation_quaternion()
	_aim(sk, ids[0], inv * (knee - hip), inv * (new_knee - hip))
	var knee_now := xf * sk.get_bone_global_pose(ids[1]).origin
	var ankle_now := xf * sk.get_bone_global_pose(ids[2]).origin
	_aim(sk, ids[1], inv * (ankle_now - knee_now), inv * (new_ankle - knee_now))
	var shin := sk.get_bone_global_pose(ids[1]).basis.get_rotation_quaternion()
	sk.set_bone_pose_rotation(ids[2], (shin.inverse() * foot_rot).normalized())


## Tourne l'os `bone` pour amener la direction `from` sur `to` (repère du squelette).
static func _aim(sk: Skeleton3D, bone: int, from: Vector3, to: Vector3) -> void:
	if from.length() < 0.0001 or to.length() < 0.0001:
		return
	var parent := sk.get_bone_parent(bone)
	var pg := sk.get_bone_global_pose(parent).basis.get_rotation_quaternion() if parent >= 0 else Quaternion.IDENTITY
	var turn := Quaternion(from.normalized(), to.normalized())
	var g := turn * sk.get_bone_global_pose(bone).basis.get_rotation_quaternion()
	sk.set_bone_pose_rotation(bone, (pg.inverse() * g).normalized())
