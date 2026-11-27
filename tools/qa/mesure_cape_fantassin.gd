extends SceneTree
## Cape vivante du Fantassin : scénario joué sur le modèle seul (2026-11-27) et mesures image par image.
## Course, arrêt, dash, virage, attaques, idle et variantes d'attente, téléportation ; le modèle avance dans le monde
## comme en jeu (vitesses de `fantassin.json`), la cape est simulée par `cape_vivante.gd`.
## Observations seulement : écart des articulations au repos, NaN, pénétration corps / lames (`cape_measure.gd`),
## temps de retombée après l'arrêt, coût processeur de la simulation (N modèles, simulation active puis coupée).
## godot --headless --fixed-fps 60 --path . -s tools/qa/mesure_cape_fantassin.gd [-- <n_modeles_cout>]

const MODEL := "res://assets/models/characters/chr_fantassin_anim.glb"
const HERO_JSON := "res://assets/data/heroes/fantassin.json"
const HeroAnimator := preload("res://src/gameplay/player/hero_animator.gd")
const CapeVivante := preload("res://src/gameplay/player/cape_vivante.gd")
const CapeMeasure := preload("res://tools/qa/cape_measure.gd")
## [nom, durée (s), vitesse (m/s), clip, virage (°/s), vitesse de lecture]
const SCENARIO := [
	["repos", 1.5, 0.0, "posture/idle", 0.0, 1.0],
	["course", 2.0, 7.0, "run", 0.0, 1.0],
	["arret", 2.0, 0.0, "posture/idle", 0.0, 1.0],
	["dash", 0.22, 20.0, "dash", 0.0, 3.0],
	["apres_dash", 1.5, 0.0, "posture/idle", 0.0, 1.0],
	["course_virage", 1.5, 7.0, "run", 240.0, 1.0],
	["arret_2", 1.0, 0.0, "posture/idle", 0.0, 1.0],
	["attaque_1", 0.42, 0.0, "attack_1", 0.0, 2.5],
	["attaque_2", 0.42, 0.0, "attack_2", 0.0, 2.5],
	["attaque_3", 0.65, 0.0, "attack_3", 0.0, 2.0],
	["repos_2", 1.0, 0.0, "posture/idle", 0.0, 1.0],
]

var _model: Node3D
var _ap: AnimationPlayer
var _cape: Node
var _m: RefCounted
var _fwd := Vector3.FORWARD
## Les modificateurs de squelette (ressorts) ne s'appliquent que pendant la mise à jour du squelette : on mesure dans
## le signal `skeleton_updated`, pas après l'image (les poses y sont déjà revenues à l'animation).
var _want_pen := false
var _snap := {}
var _rest_angle := INF   # angle d'équilibre de la chaîne au repos (fin du premier segment)


func _initialize() -> void:
	call_deferred("_run")


func _cfg() -> Dictionary:
	var data: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(HERO_JSON))
	return data.get("cape", {})


func _spawn() -> Node3D:
	var model := (load(MODEL) as PackedScene).instantiate() as Node3D
	root.add_child(model)
	var ap := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	ap.add_animation_library("quaternius", load("res://assets/animations/fantassin_quaternius.res"))
	var idle := HeroAnimator.install_posture(ap)
	ap.play(idle)
	return model


func _run() -> void:
	_model = _spawn()
	_ap = _model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	for clip in ["run", "idle"]:
		_ap.get_animation(clip).loop_mode = Animation.LOOP_LINEAR
	await process_frame
	_cape = CapeVivante.install(_model, _cfg())
	_m = CapeMeasure.new(_model)
	_m.sk.skeleton_updated.connect(_on_updated)
	var back: Vector3 = _m.get("_back_rest")
	_fwd = -(_m.sk.global_basis * back)
	_fwd.y = 0.0
	_fwd = _fwd.normalized()
	_want_pen = true
	await process_frame
	print("repos (avant simulation) : ", JSON.stringify(_snap.get("pen", {})))
	var report := {}
	for seg: Array in SCENARIO:
		report[seg[0]] = await _segment(seg)
	for clip: String in ["idle_pointe", "idle_canne", "idle_nuque", "idle_moulinet", "idle_lancer", "idle_epaule", "idle_danse",
			"idle_poignet"]:
		var full: String = "posture/" + clip
		if _ap.has_animation(full):
			report[clip] = await _segment([clip, _ap.get_animation(full).length, 0.0, full, 0.0, 1.0])
	# Téléportation (réapparition) : la simulation repart du repos
	_model.global_position += _fwd * 12.0
	await process_frame
	await process_frame
	var off: PackedFloat32Array = _snap.off
	report["teleport_ecart_max_cm"] = snappedf(_max(off) * 100.0, 0.1)
	for k: String in report:
		print(k, " : ", JSON.stringify(report[k]))
	await _cost()
	quit()


func _segment(seg: Array) -> Dictionary:
	var frames := roundi(float(seg[1]) * 60.0)
	_ap.play(str(seg[3]), 0.12)
	_ap.speed_scale = float(seg[5])
	var res := {"ecart_max_cm": 0.0, "corps_n": 0, "corps_max_cm": 0.0, "lames_n": 0, "lames_max_cm": 0.0, "nan": false,
		"retombe_s": -1.0, "angle_min": 999.0, "angle_max": -999.0, "angle_moy": 0.0, "lateral_max": 0.0}
	var sim: SpringBoneSimulator3D = _cape.get("simulator")
	for f in frames:
		if float(seg[4]) != 0.0:
			var turn := deg_to_rad(float(seg[4])) / 60.0
			_fwd = _fwd.rotated(Vector3.UP, turn)
			_model.rotate_y(turn)
		_model.global_position += _fwd * float(seg[2]) / 60.0
		_want_pen = f % 3 == 0
		await process_frame
		var off: PackedFloat32Array = _snap.off
		var mx := _max(off)
		for x in off:
			if is_nan(x):
				res.nan = true
		res.ecart_max_cm = maxf(res.ecart_max_cm, mx * 100.0)
		var ang: Vector2 = _snap.ang
		res.angle_min = minf(res.angle_min, ang.x)
		res.angle_max = maxf(res.angle_max, ang.x)
		res.angle_moy += ang.x / frames
		res.lateral_max = maxf(res.lateral_max, absf(ang.y))
		if res.retombe_s < 0.0 and float(seg[2]) == 0.0 and _rest_angle < INF and absf(ang.x - _rest_angle) < 3.0 \
				and f > 0:
			res.retombe_s = f / 60.0
		if res.retombe_s >= 0.0 and absf(ang.x - _rest_angle) > 3.0:
			res.retombe_s = -1.0   # repart : pas encore posée
		if f % 3 == 0 and _snap.has("pen"):
			var pen: Dictionary = _snap.pen
			res.corps_n = maxi(res.corps_n, pen.corps_n)
			res.corps_max_cm = maxf(res.corps_max_cm, pen.corps_max_cm)
			res.lames_n = maxi(res.lames_n, pen.lames_n)
			res.lames_max_cm = maxf(res.lames_max_cm, pen.lames_max_cm)
			res.nan = res.nan or pen.nan
	if _rest_angle == INF:
		_rest_angle = (_snap.ang as Vector2).x
	for k: String in res:
		if res[k] is float:
			res[k] = snappedf(res[k], 0.01)
	return res


func _on_updated() -> void:
	if _cape == null:
		return
	_snap = {"off": _m.joint_offsets(_cape.get("simulator")), "ang": _m.chain_angles(_cape.get("simulator"))}
	if _want_pen:
		_snap["pen"] = _m.penetration()
		_want_pen = false


func _max(a: PackedFloat32Array) -> float:
	var m := 0.0
	for x in a:
		m = maxf(m, x)
	return m


## Coût processeur : N Fantassins qui courent en rond, temps moyen d'une image avec la simulation active puis coupée.
func _cost() -> void:
	var args := OS.get_cmdline_user_args()
	var n := int(args[0]) if args.size() > 0 else 8
	var models: Array[Node3D] = []
	var sims: Array[SpringBoneSimulator3D] = []
	for i in n:
		var m := _spawn()
		m.position = Vector3(i * 3.0, 0, 20.0)
		var ap := m.find_child("AnimationPlayer", true, false) as AnimationPlayer
		ap.get_animation("run").loop_mode = Animation.LOOP_LINEAR
		ap.play("run")
		var c := CapeVivante.install(m, _cfg())
		models.append(m)
		sims.append(c.get("simulator"))
	var times := {}
	for active in [true, false, true, false]:
		for s in sims:
			s.active = active
		for w in 30:
			await process_frame
		var t0 := Time.get_ticks_usec()
		for f in 240:
			for m in models:
				m.rotate_y(0.05)
				m.position += m.global_basis.z * 0.1
			await process_frame
		var us := float(Time.get_ticks_usec() - t0) / 240.0
		var key := "actif" if active else "coupe"
		times[key] = minf(float(times.get(key, INF)), us)
	var per_hero := (float(times.actif) - float(times.coupe)) / n
	print("cout : %d modeles, image %.0f us (cape active) / %.0f us (coupee), simulation ~ %.1f us par heros" %
		[n, times.actif, times.coupe, per_hero])
