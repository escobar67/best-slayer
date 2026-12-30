extends SceneTree
## Mesure le glissement des pieds et les à-coups d'un héros en mouvement (2026-12-30), sans écran.
##   godot --headless --path . --fixed-fps 60 -s res://tools/qa/mesure_pieds.gd -- <héros> [ancien]
## À refaire avec `--fixed-fps 144` : sur un écran rapide, le corps avance par ticks et le clip à chaque image.
## `ancien` coupe `hero_motion` (rendu d'avant). Affiche : glissement moyen et 90e centile (m/s) des pieds au sol, en
## course puis en coup ; à-coups = variation de vitesse angulaire des os d'une image à l'autre (rad/s), 99e centile et
## plus fort, sur les images qui suivent un changement de clip. En course : part des images où aucun pied n'est à moins de
## 5 cm du sol (talon ou plante ; le héros ne doit pas flotter).

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const BONES := ["Hips", "Spine2", "Head", "LeftArm", "LeftForeArm", "RightArm", "RightForeArm", "LeftUpLeg", "LeftLeg",
	"RightUpLeg", "RightLeg"]

var _hero: CharacterBody3D
var _sk: Skeleton3D
var _ap: AnimationPlayer
var _move := Vector2.ZERO
var _phase := ""
var _slip := {}
var _jolt: Array[float] = []
var _prev_feet: Array = []
var _prev_rot := {}
var _prev_w := {}
var _clip := ""
var _since := 99
var _worst: Array = []
var _shot := {}
var _depth := {}
var _float := [0, 0]
var steps := 0


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	await process_frame
	if args.size() > 1:
		(load("res://src/gameplay/player/hero_motion.gd") as GDScript).set("bypass", true)
	var world := Node3D.new()
	root.add_child(world)
	var floor_body := StaticBody3D.new()
	var shape := CollisionShape3D.new()
	shape.shape = WorldBoundaryShape3D.new()
	floor_body.add_child(shape)
	world.add_child(floor_body)
	_hero = (load("res://src/gameplay/player/player.tscn") as PackedScene).instantiate() as CharacterBody3D
	_hero.set("hero_id", args[0] if args.size() > 0 else "fantassin")
	world.add_child(_hero)
	await _hold(2.5)
	_sk = _hero.get_node("Body/Model").find_child("Skeleton3D", true, false) as Skeleton3D
	var anim := _hero.get_node_or_null("HeroAnimator")
	_ap = (anim if anim != null else _hero.get_node("RosterAnimator")).call("anim_player")
	var feet := _sk.get_node_or_null("HeroFeet")
	if feet != null:
		feet.connect("stepped", func(_s: int, _a: Vector3, _f: float) -> void: steps += 1)
	# La pose affichée n'existe que pendant ce signal (le squelette revient ensuite au clip). Un coup lancé pendant un tick
	# physique l'émet aussi, sans correction et sans rien afficher : on l'ignore.
	_sk.skeleton_updated.connect(func() -> void:
		if not Engine.is_in_physics_frame():
			_shot = _snapshot())
	process_frame.connect(func() -> void:
		if not _shot.is_empty():
			_measure(_shot)
			_shot = {})
	_phase = "course"
	_move = Vector2(0, -1)
	await _hold(1.6)
	_move = Vector2(1, 0)
	await _hold(1.2)
	print("pas en course : ", steps)
	_phase = "arret"
	_move = Vector2.ZERO
	await _hold(0.8)
	_phase = "coup"
	for k in 3:
		for i in 9:
			await _hold(0.1, InputFrame.ATTACK)
		await _hold(0.7)
	_phase = "coup-en-course"
	_move = Vector2(0, -1)
	await _hold(0.5)
	for i in 10:
		await _hold(0.1, InputFrame.ATTACK)
	_move = Vector2.ZERO
	await _hold(0.5)
	for p: String in _slip:
		var a: Array = _slip[p]
		a.sort()
		var sum := 0.0
		for v: float in a:
			sum += v
		print("%-15s glissement moyen %.2f m/s, p90 %.2f (%d mesures)" % [p, sum / a.size(), a[int(a.size() * 0.9)], a.size()])
	for p: String in _depth:
		var under: Array = (_depth[p] as Array).filter(func(v: float) -> bool: return v < -0.04)
		print("%-15s pied le plus bas %.1f cm sous le sol, %d images sur %d à plus de 4 cm" % [p, -100.0 * float((_depth[p] as Array).min()),
			under.size(), (_depth[p] as Array).size()])
	print("course : aucun pied au sol sur %d images sur %d" % _float)
	_jolt.sort()
	var tot := 0.0
	for v in _jolt:
		tot += v
	print("à-coups : moyen %.2f, p99 %.1f, max %.1f rad/s (%d)" % [tot / _jolt.size(), _jolt[int(_jolt.size() * 0.99)], _jolt[-1], _jolt.size()])
	_worst.sort_custom(func(a: Array, b: Array) -> bool: return a[0] > b[0])
	for w: Array in _worst.slice(0, 12):
		print("   %.0f %s %s %s +%d" % w)
	quit()


func _hold(seconds: float, buttons := 0) -> void:
	for f in maxi(1, roundi(seconds * 60.0)):
		_hero.call("submit_frame", InputFrame.make(0, _move, float(_hero.get("pivot").rotation.y), buttons if f == 0 else 0))
		await physics_frame


## Pieds et rotations affichés à cet instant.
func _snapshot() -> Dictionary:
	var now: Array = []
	var low := INF
	# Entre deux ticks physiques, le corps devrait déjà avoir avancé de cela : le tremblement commun à tout le corps sur un
	# écran rapide n'est pas un glissement du pied
	var ahead := _hero.velocity * Engine.get_physics_interpolation_fraction() / Engine.physics_ticks_per_second
	ahead.y = 0.0
	for side in ["Left", "Right"]:
		var b := _sk.find_bone("mixamorig_%sToeBase" % side)
		var p := (_sk.global_transform * _sk.get_bone_global_pose(b)).origin + ahead
		var rest := (_sk.global_transform * _sk.get_bone_global_rest(b)).origin.y
		now.append([p, p.y - rest, p - ahead - _hero.global_position])
		var a := _sk.find_bone("mixamorig_%sFoot" % side)
		low = minf(low, minf(p.y - rest, (_sk.global_transform * _sk.get_bone_global_pose(a)).origin.y
			- (_sk.global_transform * _sk.get_bone_global_rest(a)).origin.y))
	var rot := {}
	for bone: String in BONES:
		var b := _sk.find_bone("mixamorig_" + bone)
		rot[bone] = _sk.get_bone_pose_rotation(b) if b >= 0 else Quaternion.IDENTITY
	return {"feet": now, "rot": rot, "low": low}


func _measure(shot: Dictionary) -> void:
	var dt := root.get_process_delta_time()
	var now: Array = shot["feet"]
	if _phase != "" and _hero.is_on_floor():
		if not _depth.has(_phase):
			_depth[_phase] = []
		_depth[_phase].append(float(shot["low"]))
		if _phase == "course":
			_float[1] += 1
			_float[0] += int(float(shot["low"]) > 0.05)
	if _prev_feet.size() == 2 and _hero.is_on_floor():
		for i in 2:
			if now[i][1] < 0.03 and _prev_feet[i][1] < 0.03:
				var d: Vector3 = now[i][0] - _prev_feet[i][0]
				# En course, un pied qui passe au ras du sol vers l'avant n'est pas un appui
				if _hero.velocity.length() > 2.0 and (now[i][2] - _prev_feet[i][2]).dot(_hero.velocity) > 0.0:
					continue
				if not _slip.has(_phase):
					_slip[_phase] = []
				_slip[_phase].append(Vector2(d.x, d.z).length() / dt)
	_prev_feet = now
	if _ap.current_animation != _clip:
		_clip = _ap.current_animation
		_since = 0
	_since += 1
	for bone: String in BONES:
		var q: Quaternion = (shot["rot"] as Dictionary)[bone]
		if _prev_rot.has(bone):
			var dq: Quaternion = q * (_prev_rot[bone] as Quaternion).inverse()
			if dq.w < 0.0:
				dq = -dq
			var w := Vector3(dq.x, dq.y, dq.z) * 2.0 / dt
			if _prev_w.has(bone) and _since < 12:
				_jolt.append((w - (_prev_w[bone] as Vector3)).length())
				_worst.append([_jolt[-1], bone, _phase, _clip, _since])
			_prev_w[bone] = w
		_prev_rot[bone] = q
