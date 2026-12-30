extends Node
## Anime les maquettes articulées sans déplacer le corps de collision.
## Modèles Tripo (en jeu) : chaque pièce du kit a son clip dédié (`KIT_CLIPS`, bibliothèque `kit` fabriquée par
## `tools/art/fabriquer_kit_heros.gd`), joué à vitesse 1, le moment d'impact calé sur l'effet de jeu ; démarrage et
## arrêt de course, impulsion et réception, coup reçu par direction (`HeroFlinch`) et gros coup (audit AAA
## 2026-12-09, constat 9). Sans cette bibliothèque (anciens modèles) : clips accélérés pour tenir la durée (`_action`).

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
const HeroFlinch := preload("res://src/gameplay/player/hero_flinch.gd")
const HeroMotion := preload("res://src/gameplay/player/hero_motion.gd")
## Bibliothèque des clips dédiés du kit, par héros (`tools/art/fabriquer_kit_heros.gd`, audit AAA 2026-12-09,
## constat 9). Crédits : `assets/animations/CREDITS-fantassin-posture.md`.
const KIT := "kit"
const KIT_PATHS := {
	"severe": "res://assets/animations/severe_tripo_kit.res",
	"demain_9": "res://assets/animations/demain_9_tripo_kit.res",
	"breche": "res://assets/animations/breche_tripo_kit.res",
}
## Moment de jeu → clip dédié du modèle Tripo, par héros. Les coups portent la méta `impact` (s). `skill_alt` = la
## relance de la compétence (Brèche : remparts lancés depuis la garde ; Demain-9 : retour à l'ancre) ;
## `jump_cancel` = coup sauté du combo (Envol de braise, Bond du bélier) ; `pause_finisher` = Talon à retardement.
const KIT_CLIPS := {
	"severe": {
		"attack_1": "kit/combo_1", "attack_2": "kit/combo_2", "attack_3": "kit/combo_3",
		"charge": "banque/Incantation", "charge_release": "kit/charge_release", "jump_cancel": "kit/ember_rise",
		"dash_attack": "kit/dash_attack", "plunge": "kit/plunge", "skill": "kit/skill",
		"ult_windup": "kit/ult_windup", "ultimate": "kit/ultimate", "dash": "kit/dash",
		"jump": "kit/jump_start", "air": "Hover", "land": "kit/land", "hit": "kit/hit_front",
		"hit_heavy": "kit/hit_heavy", "run_start": "kit/run_start", "run_stop": "kit/run_stop",
	},
	"demain_9": {
		"attack_1": "kit/combo_1", "attack_2": "kit/combo_2", "attack_3": "kit/combo_3",
		"pause_finisher": "kit/heel_echo", "charge": "Crouch_Idle_Loop", "charge_release": "kit/charge_release",
		"dash_attack": "kit/dash_attack", "dive": "kit/dive", "dive_bounce": "kit/dive_bounce",
		"dive_land": "kit/dive_land", "skill": "kit/skill_out", "skill_alt": "kit/skill_return",
		"ult_windup": DEMAIN_CAST, "ult_step": "kit/ult_step", "dash": "kit/dash",
		"jump": "kit/jump_start", "air": "Jump_Loop", "land": "kit/land", "hit": "kit/hit_front",
		"hit_heavy": "kit/hit_heavy", "run_start": "kit/run_start", "run_stop": "kit/run_stop",
	},
	"breche": {
		"attack_1": "kit/combo_1", "attack_2": "kit/combo_2", "attack_3": "kit/combo_3",
		"charge": "kit/charge_hold", "charge_release": "kit/charge_release", "jump_cancel": "kit/leap",
		"dash_attack": "kit/dash_attack", "plunge": "kit/plunge", "plunge_land": "kit/plunge_land",
		"skill": "kit/guard_up", "skill_alt": "kit/skill_throw", "ult_windup": "kit/ult_windup",
		"ultimate": "kit/ultimate", "dash": "kit/dash",
		"jump": "kit/jump_start", "air": "Jump_Loop", "land": "kit/land", "hit": "kit/hit_front",
		"hit_heavy": "kit/hit_heavy", "run_start": "kit/run_start", "run_stop": "kit/run_stop",
	},
}
## Vitesse de lecture des clips du kit : aucun geste n'est accéléré ni ralenti pour tenir la durée d'une action.
## Seule la course suit la vitesse au sol (cadence des pieds, `stride`).
const KIT_SPEED := 1.0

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
## Vrai quand la bibliothèque `kit` est posée (modèle Tripo) : clips dédiés, vitesse 1.
var kit_ready := false
## Réglages `heroes/<id>.json > poses > kit`.
var _kit_cfg := {}
## Réaction au coup par-dessus le clip (enfant du squelette).
var flinch: Node
## Enchaînement par élan et pieds plantés (modèle Tripo, 2026-12-30) : posés sur le squelette par `HeroMotion`.
var inertia: Node
var feet: Node
## Fin du clip en cours au-delà de la durée tenue : effacée dès que le héros se déplace (`tail_cancel`).
var _tail_left := 0.0
var _kick_clip := ""   # clip du dernier coup : sa jambe de frappe vaut tant qu'il joue
var _running := false
var _min_vy := 0.0
var _hit_pending := false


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
	_kit_cfg = ((player.get("hero") as Dictionary).get("poses", {}) as Dictionary).get("kit", {})
	kit_ready = install_kit(_playback, kit.id)
	if _playback.has_animation("kit/run"):
		_profile = _profile.duplicate()
		_profile["run"] = "kit/run"   # Brèche court (fabriquer_course_breche.gd) ; `Walk_Loop` glissait de 4 m/s
	if kit.id == "demain_9":
		_install_demain_cast()
	if kit_ready:
		_install_flinch()
		player.connect("landed", _on_landed)
		if player.has_signal("hurt"):
			player.connect("hurt", _on_hurt)
	elif _profile.has("land"):
		player.connect("landed", func() -> void: _action(_profile.land, 0.34, 1))
	_playback.play(_profile.idle)
	player.connect("attacked", _on_attacked)
	player.connect("special_attack", _on_special)
	if kit.id == "breche":
		player.connect("plunge_landed", func(_hits: int) -> void: _slam_pose())
	player.connect("skill_used", _on_skill)
	if kit.id != "demain_9":
		player.connect("ultimate_windup", _on_ultimate_windup)
	player.connect("ultimate_used", _on_ultimate)
	player.connect("dashed", func(_direction: Vector3) -> void:
		if not _kit_play("dash", 0.23, 1):
			_action(_profile.dash, 0.23, 1))
	player.connect("jumped", _on_jumped)
	player.connect("health_changed", _on_health)
	player.connect("died", _on_died)
	player.connect("respawned", func() -> void:
		_lock_left = 0.0
		_priority = 0
		_attack = 0.0
		_tail_left = 0.0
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
	if not _kit_strike("attack_%d" % (clampi(step, 0, 2) + 1), duration, 2, float(phases[0]) / 60.0):
		_action(_profile.combo[clampi(step, 0, 2)], duration, 2)
	_attack = 1.0


## Clips des combos avancés (2026-11-14) : pose de charge, coup au relâchement.
const CHARGE_CLIPS := {"breche": "Idle_Shield_Loop", "severe": "Charge", "demain_9": "Crouch_Idle_Loop"}
const RELEASE_CLIPS := {"breche": ["Shield_OneShot", 0.4], "severe": ["Cast_Split", 0.4], "demain_9": ["kick_mma", 0.32]}


func _on_special(kind: String) -> void:
	if suspended:
		return
	if kit_ready and _kit_special(kind):
		return
	match kind:
		"charge":
			# Pose tenue tant que le clic est maintenu (vitesse normale, le relâchement ou l'annulation la libère)
			_priority = 2
			_lock_left = 30.0
			_playback.speed_scale = 1.0
			_cut(str(_profile.get("charge_hold", CHARGE_CLIPS[kit.id])), BLEND)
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
				if not _kit_play("ult_windup", _cast_duration, 3):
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
	if kit_ready and _kit_slam():
		return
	_action("Shield_OneShot", 0.28, 2)
	_playback.seek(_playback.current_animation_length * 0.34)
	_attack = 1.0


func _on_skill() -> void:
	if kit_ready:
		# Brèche : la garde se pose (garde active ensuite), sinon les remparts partent ; Demain-9 : le pas vers l'avant
		# (ancre posée ensuite), sinon le retour à l'ancre
		var first: bool = kit.guard_left > 0.0 if kit.id == "breche" else kit.return_left > 0.0 if kit.id == "demain_9" \
			else true
		if _kit_strike("skill" if first else "skill_alt", float(_kit_cfg.get("skill_hold_s", 0.38)), 2):
			_attack = 0.0 if kit.id == "breche" and first else 1.0
			return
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
	elif not _kit_strike("ultimate", float(_kit_cfg.get("ultimate_hold_s", 0.72)), 3):
		_action(_profile.ultimate, 0.72, 3)
	_attack = 1.0


func _on_health(current: float, _maximum: float) -> void:
	if _last_health >= 0.0 and current < _last_health and current > 0.0:
		if kit_ready:
			_hit_pending = true   # `hurt` suit (direction, recul) ; sans lui (dégâts doux, réseau) : coup de face
		else:
			_action(str(_profile.get("hit", "Hit_Chest")), 0.26, 1)
	_last_health = current


## Enchaîne vers `clip` : par l'élan du corps (`HeroInertia`), ou par un fondu de `blend` s sur l'ancien modèle.
func _cut(clip: String, blend: float, lead := 0.0) -> void:
	if inertia != null:
		inertia.call("cut", clip, blend, lead)
	else:
		_playback.play(clip, blend)


func _action(clip: String, duration: float, priority: int) -> void:
	if suspended:
		return
	if priority < _priority:
		return
	_priority = priority
	_lock_left = INF if priority == 4 else duration
	_playback.speed_scale = _playback.get_animation(clip).length / maxf(duration, 0.01)
	_cut(clip, BLEND)
	_playback.seek(0.0)


func _process(delta: float) -> void:
	_lock_left = maxf(0.0, _lock_left - delta)
	var speed := Vector2(player.velocity.x, player.velocity.z).length()
	_clock += delta * lerpf(1.5, 10.0, clampf(speed / 5.0, 0.0, 1.0))
	_attack = move_toward(_attack, 0.0, delta * 4.6)
	var hit_pose := sin(_attack * PI)
	var guard: bool = kit.guard_left > 0.0 or (kit.id == "breche" and player.call("is_charging"))
	if kit_ready:
		_kit_locomotion(delta, speed, guard)
	elif _lock_left <= 0.0 and not suspended:
		_priority = 0
		var moving := speed > 0.6 and player.is_on_floor()
		var clip: String = _profile.run if moving else _profile.idle
		if not player.is_on_floor() and absf(player.velocity.y) > 0.5:
			clip = _profile.get("air", "Jump_Loop")
		if guard:
			clip = "Walk_Carry_Loop" if moving else "Idle_Shield_Loop"
		_playback.speed_scale = clampf(speed / float(_profile.stride), 0.55, 1.65) if moving else 1.0
		if _playback.assigned_animation != clip or not _playback.is_playing():
			_cut(clip, BLEND)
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
	# Modèle Tripo : le geste dure la préparation de l'ultime (joué à vitesse 1) ; ancien modèle : 1 s, accéléré
	var length := float(kit.ultimate_data.get("windup", 1.0)) if KIT_PATHS.has(kit.id) \
		and ResourceLoader.exists(str(KIT_PATHS[kit.id])) else 1.0
	for key in [0.0, 0.55, 1.0]:
		pose.set_locals(rest)
		for side in ["Left", "Right"]:
			var out := right if side == "Right" else -right
			var upper := (out * lerpf(0.22, 0.76, key) + Vector3.UP * lerpf(-0.96, 0.62, key) + front * 0.16).normalized()
			var lower := (out * 0.19 + Vector3.UP * lerpf(-0.9, 0.91, key) + front * lerpf(0.34, 0.30, key)).normalized()
			pose.aim(side + "Arm", side + "ForeArm", upper)
			pose.aim(side + "ForeArm", side + "Hand", lower)
		if clip == null:
			clip = pose.to_animation(path, length, "Hips")
		else:
			var sample := pose.to_animation(path, length, "Hips")
			for i in clip.get_track_count():
				if clip.track_get_type(i) == Animation.TYPE_ROTATION_3D:
					clip.rotation_track_insert_key(i, key * length, sample.track_get_key_value(i, 0))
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



# --- Modèles Tripo : clips dédiés du kit (audit AAA 2026-12-09, constat 9) -------------------------------------------

## Installe la bibliothèque des clips dédiés du kit de `hero_id` (`kit/…`) sur `playback`. Vrai si elle y est.
static func install_kit(playback: AnimationPlayer, hero_id: String) -> bool:
	if playback == null or not KIT_PATHS.has(hero_id):
		return false
	if not playback.has_animation_library(KIT) and ResourceLoader.exists(str(KIT_PATHS[hero_id])):
		playback.add_animation_library(KIT, load(str(KIT_PATHS[hero_id])) as AnimationLibrary)
	return playback.has_animation_library(KIT)


## Clip dédié au moment `key` (`KIT_CLIPS`), vide s'il manque sur le modèle.
func kit_clip(key: String) -> String:
	var clip := str((KIT_CLIPS.get(kit.id, {}) as Dictionary).get(key, "")) if kit != null else ""
	return clip if clip != "" and _playback != null and _playback.has_animation(clip) else ""


## Durée du clip dédié `key` (0 s'il manque).
func kit_clip_length(key: String) -> float:
	var clip := kit_clip(key)
	return _playback.get_animation(clip).length if clip != "" else 0.0


## Course en garde de Brèche : `kit/guard_run` (jambes de la vraie course) si elle existe, sinon l'ancienne marche.
func _guard_run_clip() -> String:
	return "kit/guard_run" if _playback.has_animation("kit/guard_run") else "Walk_Carry_Loop"


## Pose la réaction au coup sur le squelette, avant les autres modificateurs.
func _install_flinch() -> void:
	var sk := _visual.find_child("Skeleton3D", true, false) as Skeleton3D
	if sk == null:
		return
	flinch = HeroFlinch.new()
	flinch.name = "HeroFlinch"
	sk.add_child(flinch)
	sk.move_child(flinch, 0)
	flinch.call("configure", _kit_cfg, _playback)
	inertia = HeroMotion.install_inertia(sk, _playback)
	if _hover.is_empty():   # Sévère lévite : ses pieds ne touchent jamais le sol
		feet = HeroMotion.install_feet(sk, player, flinch)


## Joue `clip` à vitesse 1 depuis `from` (s), tenu `hold` s avec la priorité `priority` ; au-delà, la fin du clip
## s'efface si le héros se déplace. Faux si une action plus prioritaire est en cours ou pendant une séquence.
func _play_at_one(clip: String, hold: float, priority: int, from := 0.0, blend := BLEND, lead := 0.0) -> bool:
	if suspended or priority < _priority:
		return false
	_priority = priority
	_cut(clip, blend, lead)
	_playback.seek(from, true)
	_playback.speed_scale = KIT_SPEED
	_lock_left = hold
	_tail_left = maxf(0.0, _playback.get_animation(clip).length - from - hold) if hold != INF else 0.0
	return true


## Joue le clip dédié `key` à vitesse 1 (voir `_play_at_one`). Faux si le clip manque (repli : `_action`).
func _kit_play(key: String, hold: float, priority: int, from := 0.0, blend := BLEND) -> bool:
	var clip := kit_clip(key) if kit_ready else ""
	if clip == "":
		return false
	_play_at_one(clip, hold, priority, from, blend)
	return true


## Coup calé sur le jeu : le clip démarre de sorte que son impact (méta `impact`) tombe `lead` s après le signal (fin
## de l'armement pour un coup du combo ; `lead_s` des données pour un effet immédiat), et reste tenu `hold` s.
func _kit_strike(key: String, hold: float, priority: int, lead := -1.0) -> bool:
	var clip := kit_clip(key) if kit_ready else ""
	if clip == "":
		return false
	if lead < 0.0:
		lead = float(_kit_cfg.get("lead_s", 0.05))
	var anim := _playback.get_animation(clip)
	var impact := float(anim.get_meta("impact", 0.0))
	_play_at_one(clip, hold, priority, clampf(impact - lead, 0.0, anim.length), BLEND, lead)
	if feet != null:
		feet.set("kicking", ["left", "right"].find(str((_kit_cfg.get("kick_leg", {}) as Dictionary).get(key, ""))))
		_kick_clip = clip
	return true


## Coups spéciaux sur le modèle Tripo. Faux si `kind` n'a pas de clip dédié (l'ancien chemin s'en charge).
func _kit_special(kind: String) -> bool:
	match kind:
		"charge":
			_priority = 0
			return _kit_play("charge", 30.0, 2, 0.0, 0.15)   # pose tenue tant que le clic l'est
		"charge_cancel":
			_lock_left = 0.0
			_tail_left = 0.0
			_priority = 0
			return true
		"charge_release":
			_priority = 0
			_attack = 1.0
			return _kit_strike("charge_release", float(RELEASE_CLIPS[kit.id][1]), 2)
		"ember_rise", "leap":
			_attack = 1.0
			return _kit_strike("jump_cancel", float(_profile.get("jump_time", 0.35)), 2)
		"heel_echo":
			# Talon à retardement : remplace le coup de pied du finisher (même départ, calé sur la fin de l'armement)
			var phases: Array = player.get("_attack_runner").phases
			return _kit_strike("pause_finisher", float(int(phases[0]) + int(phases[1]) + int(phases[2])) / 60.0, 2,
				float(phases[0]) / 60.0)
		"dash":
			_attack = 1.0
			return _kit_strike("dash_attack", 0.26 if kit.id == "demain_9" else 0.42, 2)
		"plunge":
			var duration := 0.42
			if not _hover.is_empty():
				duration = float(_hover["air_cast"]["hover_ticks"]) / float(Engine.physics_ticks_per_second)
				# Sort aérien : l'impact tombe au tick d'impact du jeu
				_attack = 1.0
				return _kit_strike("plunge", duration, 2,
					float(_hover["air_cast"]["impact_tick"]) / float(Engine.physics_ticks_per_second))
			_attack = 1.0
			return _kit_play("plunge", duration, 2, 0.0, 0.08)
		"ram_impact":
			return _kit_slam()
		"dive":
			return _kit_play("dive", 0.5, 2, 0.0, 0.06)
		"dive_bounce":
			_priority = 0
			return _kit_play("dive_bounce", 0.4, 2, 0.0, 0.06)
		"dive_land":
			_priority = 0
			return _kit_play("dive_land", 0.2, 2, 0.0, 0.06)
		"echo_step":
			return _kit_strike("ult_step", float(kit.ultimate_data["step_interval"]), 3)
	return false


## Chute du rempart et bélier de Brèche : frappe au sol, impact au signal.
func _kit_slam() -> bool:
	_priority = mini(_priority, 2)
	_attack = 1.0
	return _kit_strike("plunge_land", 0.28, 2, 0.0)


func _on_ultimate_windup(duration: float) -> void:
	if not _kit_play("ult_windup", duration, 3):
		_action(_profile.charge, duration, 3)


func _on_jumped() -> void:
	var jump_time := float(_profile.get("jump_time", 0.35))
	if not _kit_play("jump", jump_time, 1, 0.0, 0.06):
		_action(_profile.jump, jump_time, 1)


func _on_died() -> void:
	var death := str(_profile.get("death", "Death01"))
	if kit_ready and _playback.has_animation(death):
		_play_at_one(death, INF, 4)   # mort jouée à vitesse 1, tenue jusqu'à la relève
	else:
		_action(death, 0.85, 4)


## Réception (modèle Tripo) : jouée si la chute était assez rapide et qu'aucun geste n'est en cours. En course, elle
## est brève (la course reprend) ; à l'arrêt, les genoux amortissent jusqu'au bout.
func _on_landed() -> void:
	var fall := -_min_vy
	_min_vy = 0.0
	if suspended or _lock_left > 0.0 or fall < float(_kit_cfg.get("land_min_fall_speed", 4.0)):
		return
	var moving := Vector2(player.velocity.x, player.velocity.z).length() > 0.6
	var hold := float(_kit_cfg.get("land_lock_moving_s", 0.12)) if moving else kit_clip_length("land") * 0.6
	if _kit_play("land", hold, 1, 0.0, 0.05):
		_running = moving


## Coup reçu (modèle Tripo) : gros recul → gros coup ; sinon coup de face, et le buste penche à l'opposé de
## l'attaquant (de côté, de dos ou de face).
func _on_hurt(origin: Vector3, knockback: float) -> void:
	if suspended or not kit_ready:
		return
	_hit_pending = false
	var push := player.global_position - origin
	push.y = 0.0
	if knockback >= float(_kit_cfg.get("heavy_knockback", 12.0)):
		_kit_play("hit_heavy", float(_kit_cfg.get("hit_heavy_hold_s", 0.5)), 1)
		return
	_kit_play("hit", float(_kit_cfg.get("hit_hold_s", 0.26)), 1)
	if flinch != null:
		flinch.call("push", push)


## Locomotion du modèle Tripo : garde, course (cadence = vitesse au sol), démarrage, arrêt, saut, repos ; la fin d'un
## geste au-delà de sa durée tenue continue tant que le héros ne bouge pas.
func _kit_locomotion(delta: float, speed: float, guard: bool) -> void:
	if _hit_pending:
		_hit_pending = false
		if _kit_play("hit", float(_kit_cfg.get("hit_hold_s", 0.26)), 1) and flinch != null:
			flinch.call("push", Vector3.ZERO, 0.6)
	var on_floor := player.is_on_floor()
	if not on_floor:
		_min_vy = minf(_min_vy, player.velocity.y)
	if feet != null:
		feet.set("running", _lock_left <= 0.0 and _playback.assigned_animation == kit_clip("run_start"))
		if _playback.assigned_animation != _kick_clip:
			feet.set("kicking", -1)
		feet.set("braking", kit_clip("run_stop") != "" and _playback.assigned_animation == kit_clip("run_stop"))
	if _lock_left > 0.0 or suspended:
		return
	_priority = 0
	var moving := speed > 0.6 and on_floor
	if _tail_left > 0.0:
		_tail_left -= delta
		var leaving := speed > 0.6 or not on_floor or guard
		if not (leaving and bool(_kit_cfg.get("tail_cancel", true))) and _playback.is_playing():
			return
		_tail_left = 0.0
	var clip: String = _profile.run if moving else _profile.idle
	if not on_floor and absf(player.velocity.y) > 0.5:
		if _playback.assigned_animation == kit_clip("jump") and _playback.is_playing():
			return
		clip = _profile.get("air", "Jump_Loop")
	elif guard:
		clip = _guard_run_clip() if moving else "Idle_Shield_Loop"
	elif moving and not _running:
		_running = true
		var current := _playback.assigned_animation
		if (current == _profile.idle or current == kit_clip("run_stop")) \
				and _kit_play("run_start", kit_clip_length("run_start") * 0.9, 0, 0.0, 0.08):
			return
	elif not moving and on_floor and _running:
		_running = false
		if _playback.assigned_animation == _profile.run \
				and _kit_play("run_stop", kit_clip_length("run_stop") * 0.8, 0, 0.0, 0.08):
			return
	if moving and _playback.assigned_animation == kit_clip("run_start"):
		# La course reprend au même instant de son cycle que la fin du démarrage (fabriqué ainsi)
		var at := _playback.current_animation_position
		_cut(clip, 0.08)
		_playback.seek(fmod(at, _playback.get_animation(clip).length), true)
	_playback.speed_scale = HeroMotion.run_pace(feet, _kit_cfg, speed, float(_profile.stride)) if moving else KIT_SPEED
	if feet != null:
		feet.set("running", moving and clip in [_profile.run, _guard_run_clip()])
	if _playback.assigned_animation != clip or not _playback.is_playing():
		_cut(clip, BLEND)
