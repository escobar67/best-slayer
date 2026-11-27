extends SceneTree
## Fabrique la posture de repos du Fantassin v22 (2026-11-27, demande de Juan David : « une pose de base avec plus de
## prestance, il se dandine dans tous les sens ») : un idle ancré et des variantes d'attente jouées de temps en temps.
## Sortie : `assets/animations/fantassin_posture.res` (bibliothèque « posture » installée par `hero_animator.gd`).
##
## Méthode : poses-clés décrites par des CIBLES (pieds fixés au sol, bassin, inclinaisons du dos, de la nuque, poignée
## et direction de la lame, pointe posée au sol) résolues par `pose_builder.gd` (cinématique inverse à deux os), puis
## cuites à 30 images/s. Point de départ de la posture : le repos « Idle_Loop » et la garde « Sword_Idle » de la
## Universal Animation Library de Quaternius (CC0), regardés reciblés sur le Fantassin (`recibler_ual_fantassin.gd`)
## puis refaits ici avec un bassin fixe, des pieds plantés et une respiration lente (le clip Mixamo d'origine
## balançait les épaules de 20° et faisait glisser les pieds de 18 cm).
## Main droite : doigts jamais animés (main v22 fermée au repos). Lame : +Y du nœud `Epee` (même repère que le jeu).
## Moulinet et lancer : pistes de position / rotation du nœud `Epee` (l'épée tourne autour de la poignée ou quitte la
## main et y revient) ; les autres clips n'ont pas ces pistes, le lecteur les ramène à leur valeur initiale.
## godot --headless --path . -s tools/art/fabriquer_posture_fantassin.gd

const MODEL := "res://assets/models/characters/chr_fantassin_anim.glb"
const OUT := "res://assets/animations/fantassin_posture.res"
const PoseBuilder := preload("res://src/gameplay/player/pose_builder.gd")
const FPS := 30.0
const GROUND := 0.0
## Os animés (les 22 os Mixamo des clips du jeu) ; doigts, orteils, cape, épaulière : repos
const BONES := ["Hips", "Spine", "Spine1", "Spine2", "Neck", "Head", "LeftShoulder", "LeftArm", "LeftForeArm",
	"LeftHand", "RightShoulder", "RightArm", "RightForeArm", "RightHand", "LeftUpLeg", "LeftLeg", "LeftFoot",
	"LeftToeBase", "RightUpLeg", "RightLeg", "RightFoot", "RightToeBase"]
const EPEE_PATH := "Fantassin_Rig/Skeleton3D/mixamorig_RightHand/Epee"

var _model: Node3D
var _sk: Skeleton3D
var _epee: Node3D
var _epee_rest: Transform3D
var _blade_axis: Vector3        # +Y de l'épée dans le repère de la main
var _tip_local: Vector3         # pointe de la lame, repère de la main
var _pommel_local: Vector3
var _up := Vector3.UP
var _fwd: Vector3
var _right: Vector3
var _rest_ankle := {}
var _rest_toe_dir := {}
var _hips0: Vector3


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	_model = (load(MODEL) as PackedScene).instantiate() as Node3D
	root.add_child(_model)
	_sk = _model.find_child("Skeleton3D", true, false) as Skeleton3D
	_epee = _model.find_child("Epee", true, false) as Node3D
	_epee_rest = _epee.transform
	_blade_axis = _epee_rest.basis.y.normalized()
	var box := (_epee as MeshInstance3D).mesh.get_aabb()
	_tip_local = _epee_rest * Vector3(0, box.end.y, 0)
	_pommel_local = _epee_rest * Vector3(0, box.position.y, 0)
	var pb := PoseBuilder.new(_sk, _model)
	_fwd = pb.forward()
	_right = pb.bone_position("mixamorig_RightArm") - pb.bone_position("mixamorig_LeftArm")
	_right = (_right - _up * _right.dot(_up)).normalized()
	_hips0 = pb.bone_position("mixamorig_Hips")
	for side in ["Left", "Right"]:
		_rest_ankle[side] = pb.bone_position("mixamorig_%sFoot" % side)
		_rest_toe_dir[side] = (pb.bone_position("mixamorig_%sToeBase" % side) - pb.bone_position("mixamorig_%sFoot" % side)).normalized()
	var lib := AnimationLibrary.new()
	lib.add_animation("idle", _bake(_idle_keys(), true, false))
	lib.add_animation("idle_pointe", _bake(_scrape_keys(), false, false))
	lib.add_animation("idle_canne", _bake(_cane_keys(), false, false))
	lib.add_animation("idle_nuque", _bake(_neck_keys(), false, false))
	lib.add_animation("idle_moulinet", _bake(_twirl_keys(), false, true))
	lib.add_animation("idle_lancer", _bake(_throw_keys(), false, true))
	lib.add_animation("idle_epaule", _bake(_shoulder_keys(), false, false))
	lib.add_animation("idle_danse", _bake(_hop_keys(), false, false))
	lib.add_animation("idle_poignet", _bake(_flick_keys(), false, true))
	var err := ResourceSaver.save(lib, OUT)
	print("posture : ", lib.get_animation_list(), " -> ", OUT, " err=", err)
	quit(err)


# --- Repères ---------------------------------------------------------------------------------------------------------

## Vecteur du repère du héros : à droite, en haut, devant (m).
func v(right: float, up: float, fwd: float) -> Vector3:
	return _right * right + _up * up + _fwd * fwd


func dir(right: float, up: float, fwd: float) -> Vector3:
	return v(right, up, fwd).normalized()


# --- Pose de base ----------------------------------------------------------------------------------------------------

## Posture de garde basse : pieds écartés (gauche devant), bassin bas et tourné, buste droit, menton baissé, épée
## tenue basse sur le côté droit, pointe vers l'avant à quelques centimètres du sol, poing gauche le long du corps.
func base() -> Dictionary:
	return {
		"hips": v(0.0, -0.045, -0.01), "hips_yaw": -9.0, "hips_pitch": 4.0, "hips_roll": 0.0,
		"spine_pitch": -1.0, "spine_yaw": 2.0, "chest_pitch": -3.5, "chest_yaw": 3.0, "chest_roll": 0.0,
		"neck_pitch": 7.0, "neck_yaw": 3.0, "neck_roll": 0.0, "head_pitch": 5.0, "head_yaw": 1.0, "head_roll": 0.0,
		"clav_r": -2.0, "clav_l": -2.0,
		"grip": v(0.30, 0.87, 0.13), "blade": dir(0.34, -0.76, 0.52), "r_pole": dir(0.6, -0.15, -0.8),
		"tip": Vector3.ZERO, "tip_w": 0.0,
		"l_hand": v(-0.27, 0.86, 0.10), "l_pole": dir(-0.7, -0.1, -0.7), "l_dir": dir(-0.05, -1.0, 0.2),
		"l_pommel": 0.0,
		"spin": 0.0, "fly": 0.0, "fly_h": 0.0, "fly_spin": 0.0, "feet_up": 0.0,
	}


## Pieds : écart 0,42 m, gauche 10 cm devant, droit 10 cm derrière, pointes ouvertes.
const FEET := {"Left": [-0.205, 0.10, 12.0], "Right": [0.215, -0.10, -22.0]}


func _pose(p: Dictionary) -> PoseBuilder:
	var pb := PoseBuilder.new(_sk, _model)
	var pitch_axis := _up.cross(_fwd)
	pb.move_root("mixamorig_Hips", _hips0 + (p.hips as Vector3))
	pb.lean("mixamorig_Hips", _up, deg_to_rad(p.hips_yaw))
	pb.lean("mixamorig_Hips", pitch_axis, deg_to_rad(p.hips_pitch))
	pb.lean("mixamorig_Hips", _fwd, deg_to_rad(p.hips_roll))
	pb.lean("mixamorig_Spine", pitch_axis, deg_to_rad(p.spine_pitch))
	pb.lean("mixamorig_Spine", _up, deg_to_rad(p.spine_yaw))
	pb.lean("mixamorig_Spine2", pitch_axis, deg_to_rad(p.chest_pitch))
	pb.lean("mixamorig_Spine2", _up, deg_to_rad(p.chest_yaw))
	pb.lean("mixamorig_Spine2", _fwd, deg_to_rad(p.chest_roll))
	pb.lean("mixamorig_Neck", pitch_axis, deg_to_rad(p.neck_pitch))
	pb.lean("mixamorig_Neck", _up, deg_to_rad(p.neck_yaw))
	pb.lean("mixamorig_Neck", _fwd, deg_to_rad(p.neck_roll))
	pb.lean("mixamorig_Head", pitch_axis, deg_to_rad(p.head_pitch))
	pb.lean("mixamorig_Head", _up, deg_to_rad(p.head_yaw))
	pb.lean("mixamorig_Head", _fwd, deg_to_rad(p.head_roll))
	# Épaules : le côté droit monte en tournant vers la gauche du modèle autour de l'avant, le gauche à l'inverse
	pb.lean("mixamorig_RightShoulder", _fwd, deg_to_rad(p.clav_r) * signf(_right.cross(_fwd).dot(_up)) * -1.0)
	pb.lean("mixamorig_LeftShoulder", _fwd, deg_to_rad(p.clav_l) * signf(_right.cross(_fwd).dot(_up)))
	# Jambes : chevilles plantées, pointes ouvertes, genoux vers l'avant et un peu dehors
	for side: String in FEET:
		var f: Array = FEET[side]
		var ankle: Vector3 = _rest_ankle[side]
		var target := Vector3(0, ankle.y, 0) + _right * (float(f[0])) + _fwd * float(f[1]) + _up * float(p.feet_up)
		var yaw := Basis(_up, deg_to_rad(float(f[2])))
		var out := _right * signf(float(f[0]))
		pb.reach("mixamorig_%sUpLeg" % side, "mixamorig_%sLeg" % side, "mixamorig_%sFoot" % side, target,
			yaw * _fwd + out * 0.35)
		pb.aim("mixamorig_%sFoot" % side, "mixamorig_%sToeBase" % side, yaw * (_rest_toe_dir[side] as Vector3))
	# Main droite : poignée et lame ; avec `tip_w`, la pointe est posée sur `tip`
	var grip: Vector3 = p.grip
	var blade: Vector3 = (p.blade as Vector3).normalized()
	if float(p.tip_w) > 0.0:
		grip = grip.lerp(_solve_tip(pb, p.tip, blade, p.r_pole), float(p.tip_w))
	pb.reach("mixamorig_RightArm", "mixamorig_RightForeArm", "mixamorig_RightHand", grip, p.r_pole)
	pb.aim_axis("mixamorig_RightHand", _blade_axis, blade)
	# Jamais sous le sol ni dans la cuisse (transitions) : la pointe trop basse relève la poignée, la lame trop près
	# des jambes l'écarte vers l'extérieur et l'avant
	var hand_b := _sk.find_bone("mixamorig_RightHand")
	for k in 6:
		var low := GROUND + 0.004 - (pb.bone_global(hand_b) * _tip_local).y
		var clear := _leg_clearance(pb)
		if low <= 0.0005 and clear >= CLEAR_MIN:
			break
		if clear < CLEAR_MIN and float(p.tip_w) < 0.99:   # pointe posée : la cible prime, vérifiée par la mesure
			grip += (_right * 0.75 + _fwd * 0.35).normalized() * (CLEAR_MIN - clear + 0.002)
			pb.reach("mixamorig_RightArm", "mixamorig_RightForeArm", "mixamorig_RightHand", grip, p.r_pole)
			pb.aim_axis("mixamorig_RightHand", _blade_axis, blade)
		low = GROUND + 0.004 - (pb.bone_global(hand_b) * _tip_local).y
		if low > 0.0005:   # le sol passe en dernier : il a le dernier mot
			grip += _up * low
			pb.reach("mixamorig_RightArm", "mixamorig_RightForeArm", "mixamorig_RightHand", grip, p.r_pole)
			pb.aim_axis("mixamorig_RightHand", _blade_axis, blade)
	# Main gauche : libre ou posée sur le pommeau
	var lh: Vector3 = p.l_hand
	var ldir: Vector3 = p.l_dir
	if float(p.l_pommel) > 0.0:
		var hand := pb.bone_global(_sk.find_bone("mixamorig_RightHand"))
		var pommel := hand * _pommel_local
		lh = lh.lerp(pommel + _up * 0.06 - _right * 0.02, float(p.l_pommel))
		ldir = ldir.lerp(dir(0.5, -0.3, 0.6), float(p.l_pommel)).normalized()
	pb.reach("mixamorig_LeftArm", "mixamorig_LeftForeArm", "mixamorig_LeftHand", lh, p.l_pole)
	pb.aim("mixamorig_LeftHand", "mixamorig_LeftHandMiddle1", ldir)
	return pb


## Distance mini entre la lame (hors poing) et les jambes (capsules de 9 cm de rayon), m.
const CLEAR_MIN := 0.015


func _leg_clearance(pb: PoseBuilder) -> float:
	var hand := pb.bone_global(_sk.find_bone("mixamorig_RightHand"))
	var box := (_epee as MeshInstance3D).mesh.get_aabb()
	var best := INF
	for side in ["Left", "Right"]:
		var segs := [[pb.bone_position("mixamorig_%sUpLeg" % side), pb.bone_position("mixamorig_%sLeg" % side)],
			[pb.bone_position("mixamorig_%sLeg" % side), pb.bone_position("mixamorig_%sFoot" % side)]]
		for i in range(2, 13):
			var pt := hand * (_epee_rest * Vector3(0, lerpf(0.12, box.end.y, i / 12.0), 0))
			for sg: Array in segs:
				var a: Vector3 = sg[0]
				var ab: Vector3 = (sg[1] as Vector3) - a
				var t := clampf((pt - a).dot(ab) / ab.length_squared(), 0.0, 1.0)
				best = minf(best, pt.distance_to(a + ab * t) - 0.09)
	return best


## Poignée qui pose la pointe de la lame (dirigée selon `blade`) exactement sur `tip`.
func _solve_tip(pb: PoseBuilder, tip: Vector3, blade: Vector3, pole: Vector3) -> Vector3:
	var hand := _sk.find_bone("mixamorig_RightHand")
	var target := tip - blade * _tip_local.length()
	var saved := pb.get_locals()
	for k in 6:
		pb.reach("mixamorig_RightArm", "mixamorig_RightForeArm", "mixamorig_RightHand", target, pole)
		pb.aim_axis("mixamorig_RightHand", _blade_axis, blade)
		var now := pb.bone_global(hand) * _tip_local
		target += tip - now
	pb.set_locals(saved)
	return target


# --- Cuisson ---------------------------------------------------------------------------------------------------------

## `keys` = {"length": s, "keys": [[t, {surcharges}], …], "breath": amplitude, "fly": [t_lâcher, t_rattraper]}
func _bake(spec: Dictionary, loop: bool, with_epee: bool) -> Animation:
	var length := float(spec.length)
	var anim := Animation.new()
	anim.length = length
	anim.loop_mode = Animation.LOOP_LINEAR if loop else Animation.LOOP_NONE
	var player := _model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	var sk_path := str(player.get_node(player.root_node).get_path_to(_sk))
	var pos_track := anim.add_track(Animation.TYPE_POSITION_3D)
	anim.track_set_path(pos_track, NodePath(sk_path + ":mixamorig_Hips"))
	var rot := {}
	for b: String in BONES:
		var t := anim.add_track(Animation.TYPE_ROTATION_3D)
		anim.track_set_path(t, NodePath(sk_path + ":mixamorig_" + b))
		rot[b] = t
	var ep := -1
	var er := -1
	if with_epee:
		ep = anim.add_track(Animation.TYPE_POSITION_3D)
		anim.track_set_path(ep, NodePath(EPEE_PATH))
		er = anim.add_track(Animation.TYPE_ROTATION_3D)
		anim.track_set_path(er, NodePath(EPEE_PATH))
	var frames := roundi(length * FPS)
	var fly_g := Transform3D()
	for f in frames + 1:
		var time := length * float(f) / frames
		var p := _sample(spec, time)
		var pb := _pose(p)
		var locals := pb.get_locals()
		anim.position_track_insert_key(pos_track, time, locals[0].origin)
		for b: String in BONES:
			var i := _sk.find_bone("mixamorig_" + b)
			anim.rotation_track_insert_key(rot[b], time, locals[i].basis.get_rotation_quaternion().normalized())
		if with_epee:
			var hand := pb.bone_global(_sk.find_bone("mixamorig_RightHand"))
			var local := _epee_rest
			# Moulinet : l'épée tourne autour de la poignée, axe = largeur de la lame
			var spin := deg_to_rad(float(p.spin))
			if absf(spin) > 0.0:   # axe = la droite du héros, ramenée dans le repère de la main : moulinet sur le côté
				var axis := (hand.basis.orthonormalized().inverse() * _right).normalized()
				var pivot := _epee_rest.origin
				var r := Basis(axis, spin)
				local = Transform3D(r, pivot - r * pivot) * _epee_rest
			# Lancer : l'épée quitte la main au lâcher, parabole et deux tours dans le plan de face, retour exact
			if spec.has("fly"):
				var t0 := float(spec.fly[0])
				var t1 := float(spec.fly[1])
				if time <= t0 or f == 0:
					fly_g = hand * _epee_rest
				if time > t0 and time < t1:
					var s := (time - t0) / (t1 - t0)
					var center_local := Vector3(0, 0.38, 0)
					var c0 := fly_g * center_local
					var c := c0 + _up * (4.0 * float(spec.fly_h) * s * (1.0 - s))
					var b := Basis(_fwd, -TAU * float(spec.fly_turns) * s) * fly_g.basis
					var g := Transform3D(b, c - b * center_local)
					local = hand.affine_inverse() * g
			anim.position_track_insert_key(ep, time, local.origin)
			anim.rotation_track_insert_key(er, time, local.basis.get_rotation_quaternion().normalized())
	return anim


## Paramètres à l'instant `time` : poses-clés interpolées (ease in/out), plus la respiration.
func _sample(spec: Dictionary, time: float) -> Dictionary:
	var keys: Array = spec.keys
	var a: Array = keys[0]
	var b: Array = keys[0]
	for i in keys.size():
		if float(keys[i][0]) <= time:
			a = keys[i]
			b = keys[mini(i + 1, keys.size() - 1)]
	var span := float(b[0]) - float(a[0])
	var s := clampf((time - float(a[0])) / span, 0.0, 1.0) if span > 0.0 else 0.0
	s = s * s * (3.0 - 2.0 * s)
	var pa := _merged(a[1])
	var pb := _merged(b[1])
	# Une pose sans pointe posée n'a pas de cible de pointe : on garde celle de la pose voisine (sinon la cible
	# glisserait vers l'origine pendant la transition)
	if float(pa.tip_w) <= 0.0:
		pa.tip = pb.tip
	if float(pb.tip_w) <= 0.0:
		pb.tip = pa.tip
	var p := {}
	for k: String in pa:
		var x: Variant = pa[k]
		var y: Variant = pb[k]
		p[k] = lerp(x, y, s) if typeof(x) != TYPE_BOOL else x
	_breathe(p, spec, time)
	if spec.has("mod"):
		(spec.mod as Callable).call(p, time)
	return p


func _merged(over: Dictionary) -> Dictionary:
	var p := base()
	for k: String in over:
		p[k] = over[k]
	return p


## Respiration lente : le buste se redresse, les épaules montent, le bassin monte d'un rien ; la nuque compense.
## Période = durée du clip (bouclage exact). Aucun balancement latéral.
func _breathe(p: Dictionary, spec: Dictionary, time: float) -> void:
	var amp := float(spec.get("breath", 0.0))
	if amp <= 0.0:
		return
	var period := float(spec.get("breath_period", spec.length))
	var b := 0.5 - 0.5 * cos(TAU * time / period)
	var sway := sin(TAU * time / float(spec.length))   # léger report de poids, une fois par boucle
	p.chest_pitch = float(p.chest_pitch) - 1.6 * b * amp
	p.spine_pitch = float(p.spine_pitch) - 0.6 * b * amp
	p.neck_pitch = float(p.neck_pitch) + 1.4 * b * amp
	p.clav_r = float(p.clav_r) + 1.6 * b * amp
	p.clav_l = float(p.clav_l) + 1.6 * b * amp
	p.hips = (p.hips as Vector3) + _up * 0.004 * b * amp + _right * 0.004 * sway * amp
	p.grip = (p.grip as Vector3) + _up * 0.006 * b * amp
	p.l_hand = (p.l_hand as Vector3) + _up * 0.006 * b * amp


# --- Clips -----------------------------------------------------------------------------------------------------------

## Idle principal (2026-11-27, 2e passe, « la pose est trop sérieuse ») : 3,2 s en boucle, sur un rythme net de deux
## appuis. À chaque appui les genoux plient d'un coup sec (rebond de 2,6 cm, pieds plantés) et la tête accuse le
## temps avec un léger retard ; l'épée se balance dans la main une fois par boucle (avant puis arrière, mouvement
## franc : sinus « carré »), le buste et le regard l'accompagnent, la tête penche du côté de la lame. Le bassin ne
## part jamais sur le côté (pas de dandinement). Toutes les modulations valent 0 à t = 0 : les variantes, qui partent
## de la pose de base, s'enchaînent sans saut.
const IDLE_LEN := 3.2


func _idle_keys() -> Dictionary:
	return {"length": IDLE_LEN, "breath": 0.6, "breath_period": IDLE_LEN * 0.5, "keys": [[0.0, {}]],
		"mod": _idle_mod}


## Appui : descente sèche (14 % de la période) puis remontée (28 %), repos le reste du temps ; x en périodes.
static func _beat(x: float) -> float:
	x = fposmod(x, 1.0)
	if x < 0.14:
		var s := x / 0.14
		return s * s * (3.0 - 2.0 * s)
	if x < 0.42:
		var s := (x - 0.14) / 0.28
		return 1.0 - s * s * (3.0 - 2.0 * s)
	return 0.0


## Sinus « carré » : tient ses positions et passe de l'une à l'autre franchement ; 0 à x = 0.
static func _square(x: float, k := 2.5) -> float:
	return tanh(k * sin(TAU * x)) / tanh(k)


func _idle_mod(p: Dictionary, time: float) -> void:
	var ph := time / IDLE_LEN
	var d := _beat(ph * 2.0)
	var late := _beat(ph * 2.0 - 0.07)
	var sq := _square(ph)
	p.hips = (p.hips as Vector3) - _up * 0.026 * d
	p.hips_pitch = float(p.hips_pitch) + 2.0 * d
	p.chest_pitch = float(p.chest_pitch) + 1.5 * d
	p.neck_pitch = float(p.neck_pitch) - 1.5 * d + 3.5 * late
	p.chest_yaw = float(p.chest_yaw) + 3.5 * sq
	p.neck_roll = float(p.neck_roll) + 7.0 * sq
	p.head_roll = float(p.head_roll) + 3.0 * sq
	p.head_yaw = float(p.head_yaw) - 8.0 * sq
	# Balancement : la pointe monte franchement vers l'avant, recule à peine (jamais au ras du sol)
	var swing := 15.0 * sq if sq > 0.0 else 5.0 * sq
	p.blade = Basis(_right, deg_to_rad(swing)) * (p.blade as Vector3)
	p.grip = (p.grip as Vector3) + _fwd * 0.045 * sq - _up * 0.02 * d + _up * 0.03 * maxf(-sq, 0.0)
	p.l_hand = (p.l_hand as Vector3) - _fwd * 0.035 * sq - _up * 0.02 * d


## La pointe gratte le sol : il abaisse la lame, la pointe touche le sol devant à droite, la traîne lentement vers
## lui en suivant des yeux, la relève d'un coup sec et revient en garde.
func _scrape_keys() -> Dictionary:
	var g := Vector3(0, GROUND + 0.006, 0)
	var tip_a := g + _right * 0.66 + _fwd * 0.40
	var tip_b := g + _right * 0.56 + _fwd * 0.62
	var tip_c := g + _right * 0.36 + _fwd * 0.70
	var bend := {"hips": v(0.0, -0.085, 0.0), "hips_pitch": 11.0, "chest_pitch": 1.0, "neck_pitch": 12.0,
		"head_pitch": 8.0, "tip_w": 1.0}
	return {"length": 4.6, "keys": [
		[0.0, {}],
		[0.4, {"grip": v(0.40, 0.92, 0.24), "blade": dir(0.45, -0.62, 0.64), "hips_pitch": 6.0, "neck_pitch": 10.0,
			"hips": v(0.0, -0.06, 0.0)}],
		[0.9, _with(bend, {"tip": tip_a, "blade": dir(0.45, -0.86, 0.10), "neck_yaw": -9.0, "head_yaw": -6.0,
			"chest_yaw": -4.0})],
		[1.9, _with(bend, {"tip": tip_b, "blade": dir(0.35, -0.86, 0.30), "neck_yaw": -6.0, "head_yaw": -4.0,
			"chest_yaw": -1.0})],
		[2.9, _with(bend, {"tip": tip_c, "blade": dir(0.18, -0.86, 0.46), "neck_yaw": -2.0, "head_yaw": -2.0,
			"chest_yaw": 2.0, "r_pole": dir(0.8, -0.1, -0.5)})],
		[3.2, {"grip": v(0.38, 0.98, 0.32), "blade": dir(0.38, -0.22, 0.90), "hips_pitch": 5.0, "neck_pitch": 4.0,
			"chest_yaw": 4.0}],
		[4.6, {}],
	]}


## Appui sur l'épée comme sur une canne : lame plantée devant lui à droite (lisible depuis la caméra de dos), poids
## porté dessus, main gauche sur la hanche, longue respiration, puis il la relève.
func _cane_keys() -> Dictionary:
	var tip := Vector3(0, GROUND + 0.006, 0) + _right * 0.40 + _fwd * 0.42
	var lean := {"tip": tip, "tip_w": 1.0, "blade": dir(0.10, -1.0, 0.16), "r_pole": dir(0.9, -0.2, -0.4),
		"hips_pitch": 6.0, "hips_roll": -2.0, "hips": v(0.03, -0.05, 0.0), "chest_pitch": 1.0, "chest_roll": -3.0,
		"chest_yaw": -6.0, "neck_pitch": 9.0, "head_pitch": 6.0, "neck_roll": 4.0,
		"l_hand": v(-0.24, 1.0, -0.05), "l_pole": dir(-0.9, 0.0, -0.6), "l_dir": dir(0.6, -0.5, 0.2)}
	var deep := _with(lean, {"chest_pitch": -1.5, "clav_r": 2.5, "clav_l": 2.5, "neck_pitch": 6.0})
	return {"length": 5.0, "keys": [
		[0.0, {}],
		[0.7, lean],
		[2.1, deep],
		[3.4, lean],
		[5.0, {}],
	]}


## Nuque qui craque et épaule roulée : la tête penche lentement à gauche, part d'un coup à droite (craquement), puis
## l'épaule droite roule vers l'arrière ; l'épée reste basse.
func _neck_keys() -> Dictionary:
	return {"length": 3.4, "keys": [
		[0.0, {}],
		[0.6, {"neck_roll": 19.0, "head_roll": 10.0, "neck_pitch": 4.0, "head_yaw": -3.0}],
		[0.95, {"neck_roll": 21.0, "head_roll": 11.0, "neck_pitch": 4.0, "head_yaw": -4.0}],
		[1.1, {"neck_roll": -15.0, "head_roll": -10.0, "neck_pitch": 6.0, "head_yaw": 4.0}],
		[1.45, {"neck_roll": -12.0, "head_roll": -7.0, "neck_pitch": 6.0}],
		[1.9, {"clav_r": 13.0, "chest_roll": -3.0, "chest_pitch": -5.0}],
		[2.3, {"clav_r": 2.0, "chest_pitch": -6.0, "chest_yaw": 6.0}],
		[3.4, {}],
	]}


## Moulinet : il ramène l'épée devant sa hanche droite et la fait tourner deux fois autour de la poignée, sur le
## côté, puis la reprend basse.
func _twirl_keys() -> Dictionary:
	var up := {"grip": v(0.44, 1.02, 0.30), "blade": dir(0.10, 0.05, 1.0), "r_pole": dir(0.6, -0.6, -0.5),
		"chest_yaw": -2.0, "neck_yaw": -6.0, "head_yaw": -4.0, "neck_pitch": 9.0}
	return {"length": 3.0, "keys": [
		[0.0, {}],
		[0.5, up],
		[0.6, up],
		[1.9, _with(up, {"spin": -720.0})],
		[2.05, _with(up, {"spin": -720.0, "grip": v(0.42, 0.98, 0.26)})],
		[3.0, {"spin": -720.0}],
	]}


## Lancer et rattraper : l'épée monte en tournant deux fois sur elle-même devant lui, il la suit du regard et la
## rattrape dans le poing, qui encaisse le poids.
func _throw_keys() -> Dictionary:
	var ready := {"grip": v(0.24, 1.10, 0.34), "blade": dir(0.0, 1.0, 0.18), "r_pole": dir(0.8, -0.4, -0.3),
		"neck_pitch": 0.0, "head_pitch": -2.0}
	var watch := _with(ready, {"neck_pitch": -14.0, "head_pitch": -10.0, "chest_pitch": -5.0})
	return {"length": 3.4, "fly": [0.75, 1.75], "fly_h": 1.05, "fly_turns": 2.0, "keys": [
		[0.0, {}],
		[0.45, _with(ready, {"grip": v(0.26, 0.98, 0.30)})],
		[0.75, ready],
		[1.2, watch],
		[1.75, _with(ready, {"neck_pitch": -4.0})],
		[1.9, _with(ready, {"grip": v(0.25, 1.03, 0.33), "neck_pitch": 3.0})],
		[2.2, _with(ready, {"neck_pitch": 6.0})],
		[3.4, {}],
	]}


## Épée sur l'épaule en sifflotant : il hisse la lame sur l'épaule droite (pointe en l'air derrière lui, loin des
## lames dorsales), main gauche sur la hanche, tête penchée et menton levé ; il tapote trois fois l'épaule avec la
## lame en rebondissant sur les genoux, puis la redescend en garde.
func _shoulder_keys() -> Dictionary:
	var rest := {"grip": v(0.25, 1.28, 0.17), "blade": dir(0.45, 0.50, -0.74), "r_pole": dir(0.9, -0.5, -0.1),
		"l_hand": v(-0.24, 1.0, -0.05), "l_pole": dir(-0.9, 0.0, -0.6), "l_dir": dir(0.6, -0.5, 0.2),
		"neck_roll": -9.0, "head_roll": -4.0, "head_yaw": 12.0, "neck_pitch": -3.0, "head_pitch": -6.0,
		"chest_yaw": -5.0, "hips_roll": 1.5}
	return {"length": 4.6, "mod": _tap_mod, "keys": [
		[0.0, {}],
		[0.5, {"grip": v(0.34, 1.12, 0.32), "blade": dir(0.25, 0.85, 0.45), "r_pole": dir(0.8, -0.5, -0.3)}],
		[0.95, rest],
		[3.5, rest],
		[3.95, {"grip": v(0.36, 1.05, 0.30), "blade": dir(0.40, 0.20, 0.90), "r_pole": dir(0.8, -0.4, -0.4)}],
		[4.6, {}],
	]}


func _tap_mod(p: Dictionary, time: float) -> void:
	if time < 1.4 or time > 3.4:
		return
	var tap := _beat((time - 1.4) / 0.62) if time < 1.4 + 0.62 * 3.0 else 0.0
	p.blade = Basis(_right, deg_to_rad(-12.0) * tap) * (p.blade as Vector3)
	p.grip = (p.grip as Vector3) + _up * 0.03 * tap
	p.hips = (p.hips as Vector3) - _up * 0.022 * tap
	p.neck_roll = float(p.neck_roll) - 4.0 * tap


## Petit saut sur place : il plie, saute (pieds décollés de 7 cm, lame levée), retombe sur les mêmes appuis, rebondit
## et finit d'un moulinet du poignet pointe vers l'avant, « ta-da », avant de revenir en garde.
func _hop_keys() -> Dictionary:
	var tada := {"grip": v(0.42, 1.00, 0.32), "blade": dir(0.55, -0.20, 0.80), "r_pole": dir(0.8, -0.3, -0.4),
		"chest_yaw": -6.0, "head_yaw": -9.0, "neck_roll": -7.0, "l_hand": v(-0.32, 0.95, 0.02)}
	return {"length": 2.8, "keys": [
		[0.0, {}],
		[0.32, {"hips": v(0.0, -0.10, 0.0), "hips_pitch": 10.0, "chest_pitch": 4.0, "grip": v(0.33, 0.84, 0.22),
			"neck_pitch": 10.0}],
		[0.52, {"hips": v(0.0, 0.06, 0.0), "feet_up": 0.07, "grip": v(0.30, 1.22, 0.26), "blade": dir(0.20, 1.0, 0.20),
			"r_pole": dir(0.8, -0.5, -0.3), "neck_pitch": -6.0, "l_hand": v(-0.36, 1.05, 0.05), "hips_pitch": 0.0}],
		[0.72, {"hips": v(0.0, -0.09, 0.0), "hips_pitch": 9.0, "chest_pitch": 3.0, "grip": v(0.36, 0.92, 0.26),
			"blade": dir(0.40, 0.10, 0.90), "r_pole": dir(0.8, -0.4, -0.4), "neck_pitch": 9.0}],
		[0.95, _with(tada, {"hips": v(0.0, -0.025, 0.0)})],
		[1.2, tada],
		[1.9, tada],
		[2.8, {}],
	]}


## Rotation au poignet : il présente la lame à plat devant lui, la fait tourner d'un tour complet sur le côté d'un coup
## de poignet, puis d'un tour dans l'autre sens, et finit pointe vers l'ennemi, en garde, avant de la reposer.
func _flick_keys() -> Dictionary:
	var ready := {"grip": v(0.44, 1.12, 0.28), "blade": dir(0.10, 0.10, 1.0), "r_pole": dir(0.6, -0.6, -0.5),
		"neck_yaw": -5.0, "head_yaw": -5.0, "neck_pitch": 6.0}
	var guard := {"grip": v(0.40, 1.10, 0.36), "blade": dir(0.05, 0.12, 1.0), "r_pole": dir(0.6, -0.6, -0.5),
		"chest_yaw": -5.0, "neck_pitch": -2.0, "head_pitch": -3.0}
	return {"length": 3.0, "keys": [
		[0.0, {}],
		[0.4, ready],
		[0.5, ready],
		[1.0, _with(ready, {"spin": -360.0})],
		[1.12, _with(ready, {"spin": -360.0})],
		[1.65, _with(ready, {"spin": 0.0})],
		[1.95, guard],
		[2.35, guard],
		[3.0, {}],
	]}


func _with(a: Dictionary, b: Dictionary) -> Dictionary:
	var out := a.duplicate()
	for k: String in b:
		out[k] = b[k]
	return out
