extends Node
## Anime les maquettes articulées sans déplacer le corps de collision.

const PoseBuilder := preload("res://src/gameplay/player/pose_builder.gd")
const DemainFx := preload("res://src/vfx/demain_fx.gd")
const DEMAIN_CAST := "temps/incantation"
const MOTION := preload("res://assets/animations/roster_quaternius.res")
const PROFILES := {
	"breche": {
		"idle": "Idle_Shield_Loop", "run": "Walk_Loop", "stride": 3.5,
		"combo": ["Punch_Cross", "Punch_Jab", "Shield_OneShot"],
		"dash": "Shield_Dash", "jump": "Jump_Start", "plunge": "Shield_OneShot",
		"skill": "OverhandThrow", "charge": "Idle_Shield_Loop", "ultimate": "Shield_OneShot",
	},
	# Sévère lévite : animations propres au modèle (tools/blender/build_severe.py), pas de cycle de marche.
	"severe": {
		"idle": "Idle", "run": "Float", "stride": 6.5, "air": "Hover", "land": "Land",
		"combo": ["Cast_Left", "Cast_Right", "Cast_Split"],
		"dash": "Dash", "jump": "Rise", "jump_time": 0.45, "plunge": "Air_Cast",
		"skill": "Seal", "charge": "Charge", "ultimate": "Crown",
	},
	"demain_9": {
		"idle": "Idle_Loop", "run": "Sprint_Loop", "stride": 8.0,
		"combo": ["kick_jab", "kick_hook", "kick_heel"],
		"dash": "Slide_Start", "jump": "flip_jump", "plunge": "kick_drop",
		"skill": "Slide_Start", "charge": "Crouch_Idle_Loop", "ultimate": "kick_skate",
	},
}
const BLEND := 0.09

var player: CharacterBody3D
var kit: RefCounted
var _visual: Node3D
var _profile: Dictionary
var _playback: AnimationPlayer
var _left_wall: Node3D
var _right_wall: Node3D
var _clock := 0.0
var _attack := 0.0
var _last_health := -1.0
var _lock_left := 0.0
var _priority := 0
var _hover := {}
var _hover_clock := 0.0
var _cast_left := 0.0
var _cast_duration := 0.0
var _cast_travelling := false
var _cast_height := 0.0
## Vrai pendant une séquence d'arrivée, de mort ou de relève (`HeroEntrance`) : plus de choix de clip ; lévitation et
## remparts continuent d'être placés ici.
var suspended := false
## Remparts de Brèche pendant une séquence (`set_walls`) : 0 = repliés devant elle, 1 = déployés ; chute 0 à 1 =
## posés au sol de part et d'autre du corps.
var _wall_spread := 1.0
var _wall_drop := 0.0


## Lecteur d'animation du modèle (lu par `HeroEntrance`).
func anim_player() -> AnimationPlayer:
	return _playback


## Laisse le lecteur à `HeroEntrance` jusqu'à `resume`.
func suspend() -> void:
	suspended = true
	_lock_left = INF


## Reprend la main après une séquence.
func resume() -> void:
	suspended = false
	_lock_left = 0.0
	_priority = 0


## Place les remparts pendant une séquence (`HeroEntrance`, piste `walls`).
func set_walls(spread: float, drop: float) -> void:
	_wall_spread = clampf(spread, 0.0, 1.0)
	_wall_drop = clampf(drop, 0.0, 1.0)


func setup(owner: CharacterBody3D, visual: Node3D, owner_kit: RefCounted) -> void:
	player = owner
	kit = owner_kit
	_visual = visual
	_profile = PROFILES[kit.id]
	_left_wall = visual.find_child("RempartL", true, false) as Node3D
	_right_wall = visual.find_child("RempartR", true, false) as Node3D
	_playback = visual.get_node_or_null("Rig/RosterMotion") as AnimationPlayer
	if _playback == null and visual.has_node("Rig"):
		# Modèle livré avec ses propres animations (Sévère) : on utilise le lecteur importé du GLB.
		# À l'import, Godot retire le suffixe « _Loop » des clips et les met en boucle.
		_playback = visual.get_node("Rig").find_child("AnimationPlayer", true, false) as AnimationPlayer
	if _playback == null:
		_playback = prepare_visual(visual)
	_hover = player.get("hero").get("levitation", {})
	_profile = apply_bank(_profile, player.get("hero").get("animation_bank", {}), _playback)
	if kit.id == "demain_9":
		_install_demain_cast()
	if _profile.has("land"):
		player.connect("landed", func() -> void: _action(_profile.land, 0.34, 1))
	_playback.play(_profile.idle)
	player.connect("attacked", _on_attacked)
	player.connect("special_attack", _on_special)
	if kit.id == "breche":
		player.connect("plunge_landed", func(_hits: int) -> void: _slam_pose())
	player.connect("skill_used", _on_skill)
	if kit.id != "demain_9":
		player.connect("ultimate_windup", func(duration: float) -> void: _action(_profile.charge, duration, 3))
	player.connect("ultimate_used", _on_ultimate)
	player.connect("dashed", func(_direction: Vector3) -> void: _action(_profile.dash, 0.23, 1))
	player.connect("jumped", func() -> void: _action(_profile.jump, float(_profile.get("jump_time", 0.35)), 1))
	player.connect("health_changed", _on_health)
	player.connect("died", func() -> void: _action(str(_profile.get("death", "Death01")), 0.85, 4))
	player.connect("respawned", func() -> void:
		_lock_left = 0.0
		_priority = 0
		_attack = 0.0
		_playback.stop())


## Banque d'animations pro (prototype du 2026-12-03, `heroes/<id>.json > animation_bank`) : installe la bibliothèque
## reciblée (ex. `severe_banque.res`, Quaternius UAL, CC0) sur `playback` et renvoie une copie de `profile` dont les
## clips listés dans `cfg.clips` (mêmes clés que PROFILES, plus « hit », « death », « charge_hold » et « release »,
## la pose tenue et le coup de l'attaque chargée) pointent vers elle. Section absente,
## `enabled` faux ou bibliothèque manquante : `profile` inchangé (clips d'origine du modèle).
static func apply_bank(profile: Dictionary, cfg: Dictionary, playback: AnimationPlayer) -> Dictionary:
	if playback == null or not bool(cfg.get("enabled", false)) or not ResourceLoader.exists(str(cfg.get("library", ""))):
		return profile
	var lib_name := str(cfg.get("name", "banque"))
	if not playback.has_animation_library(lib_name):
		playback.add_animation_library(lib_name, load(str(cfg.library)) as AnimationLibrary)
	var out := profile.duplicate(true)
	var clips: Dictionary = cfg.get("clips", {})
	for key: String in clips:
		var value: Variant = clips[key]
		if value is Array:
			var list: Array = []
			for clip: String in value:
				list.append(lib_name + "/" + clip)
			out[key] = list
		else:
			out[key] = lib_name + "/" + str(value)
	for key: String in out:
		var v: Variant = out[key]
		for clip: String in (v if v is Array else [v] if v is String else []):
			if clip.begins_with(lib_name + "/") and not playback.has_animation(clip):
				push_warning("animation_bank : clip absent %s, profil d'origine gardé" % clip)
				return profile
	return out


static func prepare_visual(visual: Node3D) -> AnimationPlayer:
	# Les maquettes ont des pièces distinctes. Ajouter des coudes et des genoux
	# permet de les animer sans régénérer leurs matériaux ou leurs équipements.
	var motion := _pivot(visual, "Motion", Vector3.ZERO)
	for part in ["Torso", "LegL", "LegR"]:
		visual.get_node(part).reparent(motion, false)
	for side in ["L", "R"]:
		var arm := motion.get_node("Torso/Arm" + side) as Node3D
		var elbow := _pivot(arm, "Joint", Vector3(0, -0.25, 0))
		_move_parts(arm, elbow, ["Forearm", "Hand", "Cuff"])
		var leg := motion.get_node("Leg" + side) as Node3D
		var knee := _pivot(leg, "Joint", Vector3(0, -0.46, 0))
		_move_parts(leg, knee, ["Shin", "ShinFin", "Knee"])
		var ankle := _pivot(knee, "Ankle", Vector3(0, -0.39, 0))
		_move_parts(leg, ankle, ["Foot", "Sole", "HeelCore", "Lace"])
	var playback := AnimationPlayer.new()
	playback.name = "RosterMotion"
	visual.add_child(playback)
	playback.add_animation_library("", MOTION)
	return playback


static func _pivot(parent: Node3D, label: String, position: Vector3) -> Node3D:
	var node := Node3D.new()
	node.name = label
	node.position = position
	parent.add_child(node)
	return node


static func _move_parts(source: Node3D, target: Node3D, prefixes: Array) -> void:
	for child in source.get_children():
		for prefix: String in prefixes:
			if str(child.name).begins_with(prefix):
				child.reparent(target)
				break


func _on_attacked(step: int) -> void:
	var phases: Array = player.get("_attack_runner").phases
	var duration := maxf(0.12, float(int(phases[0]) + int(phases[1]) + int(phases[2])) / 60.0)
	_action(_profile.combo[clampi(step, 0, 2)], duration, 2)
	_attack = 1.0


## Clips des combos avancés (2026-11-14) : pose de charge, coup au relâchement.
const CHARGE_CLIPS := {"breche": "Idle_Shield_Loop", "severe": "Charge", "demain_9": "Crouch_Idle_Loop"}
const RELEASE_CLIPS := {"breche": ["Shield_OneShot", 0.4], "severe": ["Cast_Split", 0.4], "demain_9": ["kick_mma", 0.32]}


func _on_special(kind: String) -> void:
	if suspended:
		return
	match kind:
		"charge":
			# Pose tenue tant que le clic est maintenu (vitesse normale, le relâchement ou l'annulation la libère)
			_priority = 2
			_lock_left = 30.0
			_playback.speed_scale = 1.0
			_playback.play(str(_profile.get("charge_hold", CHARGE_CLIPS[kit.id])), BLEND)
			return
		"charge_cancel":
			_lock_left = 0.0
			_priority = 0
			return
		"charge_release":
			_priority = 0
			_action(str(_profile.get("release", RELEASE_CLIPS[kit.id][0])), float(RELEASE_CLIPS[kit.id][1]), 2)
			_attack = 1.0
			return
		"leap", "ember_rise", "echo", "heel_echo", "spin", "rising":
			return
	if kit.id == "demain_9":
		match kind:
			"dash": _action("kick_skate", 0.26, 2)
			"dive":
				# Piqué : jambe tendue figée pendant la descente (image d'impact du coup plongeant)
				_action("kick_drop", 0.5, 2)
				_playback.seek(_playback.current_animation_length * 0.38, true)
				_playback.speed_scale = 0.0
			"dive_bounce":
				_priority = 0
				_action("flip_jump", 0.4, 2)            # rebond : salto arrière
			"dive_land":
				_priority = 0
				_action("kick_drop", 0.20, 2)
				_playback.seek(_playback.current_animation_length * 0.38)
			"demain_ultimate_windup":
				_cast_duration = float(kit.ultimate_data["windup"])
				if not bool(player.call("simulates_locally")):
					Audio.play(player._attack_sfx("ult_windup", "ultimate"), player.global_position)
					if DemainFx.enabled(player):
						DemainFx.ultimate_windup(player, _cast_duration)
				else:
					_cast_duration = float(player.get("_ult_windup_left"))
				_cast_left = _cast_duration
				_cast_travelling = false
				_action(DEMAIN_CAST if _playback.has_animation(DEMAIN_CAST) else _profile.charge, _cast_duration, 3)
			"demain_ultimate_land":
				_cast_travelling = false
			"echo_step":
				_action("kick_mma", float(kit.ultimate_data["step_interval"]), 3)
				_playback.seek(0.20)
		return
	if kind == "ram_impact":
		_slam_pose()
		return
	var duration := 0.42
	if kind == "plunge" and not _hover.is_empty():
		duration = float(_hover["air_cast"]["hover_ticks"]) / float(Engine.physics_ticks_per_second)
	_action(_profile.plunge if kind == "plunge" else _profile.dash, duration, 2)
	_attack = 1.0


func _slam_pose() -> void:
	_action("Shield_OneShot", 0.28, 2)
	_playback.seek(_playback.current_animation_length * 0.34)
	_attack = 1.0


func _on_skill() -> void:
	var clip: String = _profile.skill
	if kit.id == "breche" and kit.guard_left > 0.0:
		clip = "Idle_Shield_Loop"
	elif kit.id == "demain_9" and kit.return_left <= 0.0:
		clip = "kick_skate"
	_action(clip, 0.38, 2)
	_attack = 1.0 if clip != "Idle_Shield_Loop" else 0.0


func _on_ultimate() -> void:
	if kit.id == "demain_9":
		_cast_left = 0.0
		_cast_travelling = true
		if not bool(player.call("simulates_locally")):
			Audio.play(player._attack_sfx("ult_release", "demain_echo"), player.global_position)
			if DemainFx.enabled(player):
				DemainFx.ultimate_release(player)
	else:
		_action(_profile.ultimate, 0.72, 3)
	_attack = 1.0


func _on_health(current: float, _maximum: float) -> void:
	if _last_health >= 0.0 and current < _last_health and current > 0.0:
		_action(str(_profile.get("hit", "Hit_Chest")), 0.26, 1)
	_last_health = current


func _action(clip: String, duration: float, priority: int) -> void:
	if suspended:
		return
	if priority < _priority:
		return
	_priority = priority
	_lock_left = INF if priority == 4 else duration
	_playback.speed_scale = _playback.get_animation(clip).length / maxf(duration, 0.01)
	_playback.play(clip, BLEND)
	_playback.seek(0.0)


func _process(delta: float) -> void:
	_lock_left = maxf(0.0, _lock_left - delta)
	var speed := Vector2(player.velocity.x, player.velocity.z).length()
	_clock += delta * lerpf(1.5, 10.0, clampf(speed / 5.0, 0.0, 1.0))
	_attack = move_toward(_attack, 0.0, delta * 4.6)
	var hit_pose := sin(_attack * PI)
	var guard: bool = kit.guard_left > 0.0 or (kit.id == "breche" and player.call("is_charging"))
	if _lock_left <= 0.0 and not suspended:
		_priority = 0
		var moving := speed > 0.6 and player.is_on_floor()
		var clip: String = _profile.run if moving else _profile.idle
		if not player.is_on_floor() and absf(player.velocity.y) > 0.5:
			clip = _profile.get("air", "Jump_Loop")
		if guard:
			clip = "Walk_Carry_Loop" if moving else "Idle_Shield_Loop"
		_playback.speed_scale = clampf(speed / float(_profile.stride), 0.55, 1.65) if moving else 1.0
		if _playback.assigned_animation != clip or not _playback.is_playing():
			_playback.play(clip, BLEND)
	if kit.id == "demain_9":
		_update_demain_hover(delta)
	if not _hover.is_empty():
		# Lévitation : le modèle reste au-dessus du sol avec un léger balancement ; il se pose à la mort.
		_hover_clock += delta
		var height := float(_hover["hover_height"]) + sin(_hover_clock * 2.4) * float(_hover["bob_height"])
		if _priority == 4 or bool(player.get("_dead")):
			height = 0.0
		_visual.position.y = lerpf(_visual.position.y, height, 1.0 - exp(-8.0 * delta))
	if _left_wall and _right_wall:
		for wall: Node3D in [_left_wall, _right_wall]:
			wall.visible = not kit.rempart_in_flight(wall)
			var side := -1.0 if wall == _left_wall else 1.0
			var x := side * (0.37 if guard else 0.69 + hit_pose * 0.24)
			var z := -0.42 if guard else 0.18 - hit_pose * 0.8
			var y := 1.31 + sin(_clock * 1.7) * 0.04
			# Séquences (HeroEntrance) : repliés en coquille devant elle, puis déployés ; à sa mort, posés au sol
			x = lerpf(side * 0.3, x, _wall_spread)
			z = lerpf(-0.5, z, _wall_spread)
			x = lerpf(x, side * 1.05, _wall_drop)
			y = lerpf(y, 0.32, _wall_drop)
			z = lerpf(z, 0.1, _wall_drop)
			var destination := _visual.to_global(Vector3(x, y, z))
			wall.position = wall.position.lerp(wall.get_parent_node_3d().to_local(destination), 1.0 - exp(-16.0 * delta))
			wall.rotation.y = side * lerpf(0.55, 0.38 if guard else 0.08, _wall_spread)
			wall.rotation.z = side * 1.35 * _wall_drop


## Trois poses du squelette : bras près du torse, ouverts, puis au-dessus des épaules.
func _install_demain_cast() -> void:
	var rig := _visual.get_node_or_null("Rig")
	var skeletons := rig.find_children("*", "Skeleton3D", true, false) if rig else []
	if skeletons.is_empty():
		return
	var skeleton := skeletons[0] as Skeleton3D
	var pose := PoseBuilder.new(skeleton, rig)
	# Noms des anciens squelettes ; `PoseBuilder.bone` trouve aussi les os préfixés du modèle Tripo (2026-12-07)
	for bone in ["LeftArm", "LeftForeArm", "LeftHand", "RightArm", "RightForeArm", "RightHand"]:
		if pose.bone(bone) < 0:
			return
	var rest := pose.get_locals()
	var right := (pose.bone_position("RightArm") - pose.bone_position("LeftArm")).normalized()
	var front := Vector3.UP.cross(right)
	var root := _playback.get_node(_playback.root_node)
	var path := str(root.get_path_to(skeleton))
	var clip: Animation
	for key in [0.0, 0.55, 1.0]:
		pose.set_locals(rest)
		for side in ["Left", "Right"]:
			var out := right if side == "Right" else -right
			var upper := (out * lerpf(0.22, 0.76, key) + Vector3.UP * lerpf(-0.96, 0.62, key) + front * 0.16).normalized()
			var lower := (out * 0.19 + Vector3.UP * lerpf(-0.9, 0.91, key) + front * lerpf(0.34, 0.30, key)).normalized()
			pose.aim(side + "Arm", side + "ForeArm", upper)
			pose.aim(side + "ForeArm", side + "Hand", lower)
		if clip == null:
			clip = pose.to_animation(path, 1.0, "Hips")
		else:
			var sample := pose.to_animation(path, 1.0, "Hips")
			for i in clip.get_track_count():
				if clip.track_get_type(i) == Animation.TYPE_ROTATION_3D:
					clip.rotation_track_insert_key(i, key, sample.track_get_key_value(i, 0))
	var library := AnimationLibrary.new()
	library.add_animation("incantation", clip)
	_playback.add_animation_library("temps", library)


func _update_demain_hover(delta: float) -> void:
	_cast_left = maxf(0.0, _cast_left - delta)
	var local_sim := bool(player.call("simulates_locally"))
	if local_sim and float(player.get("_ult_windup_left")) < 0.0:
		_cast_left = 0.0
	if local_sim:
		_cast_travelling = kit.ultimate_travelling()
	var height := 0.0
	if bool(player.get("_dead")):
		_cast_left = 0.0
		_cast_travelling = false
	if not suspended:
		if _cast_left > 0.0:
			height = float(kit.ultimate_data["hover_height"]) * smoothstep(0.0, 0.78,
				1.0 - _cast_left / maxf(_cast_duration, 0.01))
		elif _cast_travelling:
			height = float(kit.ultimate_data["hover_height"])
	_cast_height = move_toward(_cast_height, height, float(kit.ultimate_data["hover_height"])
		* delta / float(kit.ultimate_data["landing_time"]))
	_visual.position.y = _cast_height
