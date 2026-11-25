extends Node
## Animations du héros (présentation locale, ADR-0005) : choisit le clip du modèle animé selon l'état du héros.
## Aucune logique de jeu ici : il lit l'état et les signaux du héros, ne modifie rien.
## Clips attendus (Mixamo) : idle, run, attack_1..3, throw, dash, jump, hit, death.

const BLEND := 0.1
const PoseBuilder := preload("res://src/gameplay/player/pose_builder.gd")
## Bibliothèque des poses fabriquées au chargement (estoc plongeant : `proc/plunge_dive`, `proc/plunge_plant`)
const PROC := "proc"
const EXTRA_MOTION := preload("res://assets/animations/fantassin_quaternius.res")
## Durée visée à l'écran pour chaque action ponctuelle (s) : les clips Mixamo sont accélérés pour tenir dedans.
const ACTION_TIME := {"attack_1": 0.42, "attack_2": 0.42, "attack_3": 0.65, "throw": 0.45, "dash": 0.22, "hit": 0.3, "quaternius/ultimate": 0.56}
## Moment de l'impact dans chaque clip d'attaque (fraction de sa durée, mesuré dans Blender) :
## le clip démarre à un décalage tel que l'impact visuel tombe pile au premier tick actif du coup.
const IMPACT := {"attack_1": 0.406, "attack_2": 0.568, "attack_3": 0.62}

var hero: CharacterBody3D
var player: AnimationPlayer
var _lock_left := 0.0
var _current := ""
var _last_health := -1.0
var _model: Node3D
var _spin: Tween
## Vrai pendant une séquence d'arrivée, de mort ou de relève (`HeroEntrance`) : l'animateur ne choisit plus de clip,
## les coups reçus et la locomotion n'interrompent pas la séquence.
var suspended := false


## Lecteur d'animation du modèle (lu par `HeroEntrance` pour y jouer ses séquences).
func anim_player() -> AnimationPlayer:
	return player


## Laisse le lecteur à `HeroEntrance` jusqu'à `resume`.
func suspend() -> void:
	suspended = true
	_lock_left = INF


## Reprend la main après une séquence : locomotion au prochain _process, avec le fondu habituel.
func resume() -> void:
	suspended = false
	_lock_left = 0.0
	_current = ""


func setup(p_hero: CharacterBody3D, model: Node) -> void:
	hero = p_hero
	_model = model as Node3D
	player = model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	if player == null:
		return
	player.add_animation_library("quaternius", EXTRA_MOTION)
	_build_plunge_poses(model)
	for loop_name in ["idle", "run"]:
		if player.has_animation(loop_name):
			player.get_animation(loop_name).loop_mode = Animation.LOOP_LINEAR
	hero.connect("attacked", _on_attacked)
	hero.connect("special_attack", _on_special)
	hero.connect("plunge_landed", _on_plunge_landed)
	hero.connect("skill_used", func() -> void: _action("throw"))
	hero.connect("ultimate_used", func() -> void: _action("quaternius/ultimate"))
	hero.connect("dashed", func(_d: Vector3) -> void: _action("dash"))
	hero.connect("jumped", func() -> void: _play("jump", 1.2))
	hero.connect("died", func() -> void: _lock_left = INF; _play("death", 1.0))
	hero.connect("respawned", func() -> void: _lock_left = 0.0; _current = "")
	hero.connect("health_changed", _on_health)


func _on_health(current: float, _maximum: float) -> void:
	if _last_health >= 0.0 and current < _last_health and current > 0.0:
		_action("hit")
	_last_health = current


func _on_attacked(step: int) -> void:
	_play_synced("attack_%d" % clampi(step + 1, 1, 3))


## Attaque en dash : coup d'estoc rapide (clip 1, calé sur l'impact) ; attaque plongeante : clip 3 ralenti
## pendant la chute, accéléré à l'atterrissage.
func _on_special(kind: String) -> void:
	if suspended:
		return
	match kind:
		"charge":
			_hold_pose("attack_1", 0.3)   # Estoc chargé : la lame reste armée tant que le clic est maintenu
			return
		"charge_cancel":
			_lock_left = 0.0
			return
		"charge_release":
			_play_synced("attack_1", 0.3)
			return
		"rising":
			_play_synced("attack_2", 0.32)   # Lame montante
			return
		"spin":
			_spin_model()                   # Moulinet : tour complet du modèle pendant le coup
			return
	if kind == "dash":
		_play_synced("attack_1", 0.32)
	elif kind == "plunge" and player != null and player.has_animation(PROC + "/plunge_dive"):
		# Estoc plongeant (2026-11-24) : lame pointée vers le sol, tenue à deux mains, jambes repliées
		_lock_left = INF
		_current = PROC + "/plunge_dive"
		player.play(_current, float(_pose_cfg().get("dive_blend_s", 0.07)))
		player.speed_scale = 1.0
	elif kind == "plunge" and player != null and player.has_animation("attack_3"):
		var length := player.get_animation("attack_3").length
		_lock_left = INF
		_current = "attack_3"
		player.play("attack_3", BLEND)
		player.seek(length * 0.42, true)
		player.speed_scale = 0.35


## Fige le clip `clip` à la fraction `at` de sa durée (pose de charge), jusqu'au prochain coup.
func _hold_pose(clip: String, at: float) -> void:
	if suspended:
		return
	if player == null or not player.has_animation(clip):
		return
	_lock_left = INF
	_current = clip
	player.play(clip, BLEND)
	player.seek(player.get_animation(clip).length * at, true)
	player.speed_scale = 0.0


## Moulinet : le modèle fait un tour complet sur lui-même pendant le finisher (présentation seulement).
func _spin_model() -> void:
	if suspended:
		return
	if _model == null:
		return
	if _spin and _spin.is_valid():
		_spin.kill()
	var base := _model.rotation.y
	_spin = _model.create_tween()
	_spin.tween_property(_model, "rotation:y", base - TAU, 0.3).set_delay(0.12).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_OUT)
	_spin.tween_callback(func() -> void: _model.rotation.y = base)


func _on_plunge_landed(_hits: int) -> void:
	if suspended:
		return
	if player != null and _current == PROC + "/plunge_dive":
		# La lame se plante : un genou à terre, les deux mains sur la poignée, le temps de la récupération
		_current = PROC + "/plunge_plant"
		player.play(_current, float(_pose_cfg().get("plant_blend_s", 0.05)))
		player.speed_scale = 1.0
		_lock_left = float(_pose_cfg().get("plant_hold_s", 0.36))
		return
	if player == null or _current != "attack_3":
		return
	var length := player.get_animation("attack_3").length
	player.seek(length * float(IMPACT["attack_3"]), true)
	player.speed_scale = 2.4
	_lock_left = 0.35


func _play_synced(clip: String, visual_time := -1.0) -> void:
	if suspended:
		return
	if player == null or not player.has_animation(clip):
		return
	var runner: RefCounted = hero.get("_attack_runner")
	var phases: Array = runner.get("phases") if runner else [3, 3, 8]
	var windup := float(phases[0]) / 60.0
	var total := float(int(phases[0]) + int(phases[1]) + int(phases[2])) / 60.0
	var length := player.get_animation(clip).length
	var speed := length / (visual_time if visual_time > 0.0 else float(ACTION_TIME.get(clip, 0.42)))
	var start := maxf(0.0, float(IMPACT.get(clip, 0.5)) * length - windup * speed)
	_lock_left = maxf(total, (length - start) / speed * 0.85)
	_current = clip
	player.play(clip, BLEND)
	player.seek(start, true)
	player.speed_scale = speed


func _action(clip: String) -> void:
	if suspended:
		return
	if player == null or not player.has_animation(clip):
		return
	var t: float = ACTION_TIME.get(clip, 0.4)
	_lock_left = t
	_current = ""
	_play(clip, player.get_animation(clip).length / t)


func _play(clip: String, speed: float) -> void:
	if suspended:
		return
	if player == null or not player.has_animation(clip):
		return
	if clip == _current and player.is_playing():
		player.speed_scale = speed
		return
	_current = clip
	player.play(clip, BLEND)
	player.speed_scale = speed


func _process(delta: float) -> void:
	if player == null or hero == null or suspended:
		return
	if _lock_left > 0.0:
		_lock_left -= delta
		return
	var v := Vector2(hero.velocity.x, hero.velocity.z).length()
	if not hero.is_on_floor():
		if _current != "jump":
			_play("jump", 1.0)
	elif v > 0.6:
		_play("run", clampf(v / 7.0, 0.6, 1.6))
	else:
		_play("idle", 1.0)


# --- Estoc plongeant : poses fabriquées ------------------------------------------------------------------------------

## Réglages des poses (`assets/data/heroes/fantassin.json > poses > plunge`) ; distances en mètres, angles en radians.
func _pose_cfg() -> Dictionary:
	var data: Variant = hero.get("hero") if hero != null else null
	return ((data as Dictionary).get("poses", {}) as Dictionary).get("plunge", {}) if data is Dictionary else {}


## Fabrique les deux poses de l'estoc plongeant à partir de cibles (mains, pieds, sens de la lame) : le modèle n'a
## pas de clip pour ce coup. `dive` = pendant la chute, `plant` = lame plantée à l'atterrissage.
func _build_plunge_poses(model: Node) -> void:
	var sk := model.find_child("Skeleton3D", true, false) as Skeleton3D
	var sword := model.find_child("Epee*", true, false) as Node3D
	var cfg := _pose_cfg()
	if sk == null or sword == null or not (sword.get_parent() is BoneAttachment3D) or cfg.is_empty():
		return
	# Axe de la lame (+Y de l'épée) dans le repère de la main qui la tient
	var blade_axis := sword.transform.basis.y.normalized()
	var lib := AnimationLibrary.new()
	var path := str(player.get_node(player.root_node).get_path_to(sk))
	for pose: String in ["dive", "plant"]:
		var c: Dictionary = cfg.get(pose, {})
		var pb := PoseBuilder.new(sk, model as Node3D)
		var up := Vector3.UP
		var fwd := pb.forward()
		var right := pb.bone_position("mixamorig_RightArm") - pb.bone_position("mixamorig_LeftArm")
		right = (right - up * right.dot(up)).normalized()
		var pitch_axis := up.cross(fwd)    # tourner autour de cet axe penche vers l'avant
		var hips := pb.bone_position("mixamorig_Hips")
		pb.move_root("mixamorig_Hips", hips + up * float(c.get("hips_up", 0.0)) + fwd * float(c.get("hips_forward", 0.0)))
		pb.lean("mixamorig_Hips", pitch_axis, float(c.get("hips_pitch", 0.0)))
		pb.lean("mixamorig_Spine", pitch_axis, float(c.get("spine_pitch", 0.0)))
		pb.lean("mixamorig_Neck", pitch_axis, float(c.get("neck_pitch", 0.0)))
		# Jambes : [écart vers l'avant, hauteur sous la hanche] puis sens du genou [avant, haut]
		for leg: Array in [["Right", "back"], ["Left", "front"]]:
			var side := str(leg[0])
			var l: Dictionary = c.get(str(leg[1]) + "_leg", {})
			var hip := pb.bone_position("mixamorig_%sUpLeg" % side)
			var foot := hip + fwd * float(l.get("forward", 0.0)) + up * float(l.get("up", -0.7))
			pb.reach("mixamorig_%sUpLeg" % side, "mixamorig_%sLeg" % side, "mixamorig_%sFoot" % side, foot,
				fwd * float(l.get("knee_forward", 1.0)) + up * float(l.get("knee_up", 0.0)))
			pb.aim("mixamorig_%sFoot" % side, "mixamorig_%sToeBase" % side,
				fwd * float(l.get("toe_forward", 1.0)) + up * float(l.get("toe_up", 0.0)))
		# Mains : la droite tient la poignée devant la poitrine, la gauche se pose sur le pommeau, juste au-dessus
		var chest := pb.bone_position("mixamorig_Spine2")
		var grip := chest + fwd * float(c.get("grip_forward", 0.4)) + up * float(c.get("grip_up", 0.2))
		var elbow_out := float(c.get("elbow_out", 1.0))
		var elbow_up := float(c.get("elbow_up", -0.4))
		pb.reach("mixamorig_RightArm", "mixamorig_RightForeArm", "mixamorig_RightHand", grip + right * 0.03,
			right * elbow_out + up * elbow_up)
		pb.aim_axis("mixamorig_RightHand", blade_axis, -up + fwd * float(c.get("blade_forward", 0.0)))
		pb.reach("mixamorig_LeftArm", "mixamorig_LeftForeArm", "mixamorig_LeftHand",
			grip - right * 0.03 + up * float(c.get("pommel_up", 0.11)), -right * elbow_out + up * elbow_up)
		lib.add_animation("plunge_" + pose, pb.to_animation(path, 0.5))
	player.add_animation_library(PROC, lib)

