extends Node3D
## Animations des ennemis riggés (présentation locale, ADR-0005 ; GDD IA ennemie, « States and Transitions ») :
## choisit le clip du modèle selon la phase d'IA (`ai_phase`), la vitesse (`velocity`) et la santé de l'ennemi.
## Ne modifie JAMAIS l'ennemi : il lit son état et ses signaux (`ai_phase_changed`, `died`).
## Clips attendus dans le GLB (tools/blender/build_enemies.py) : idle, move, attack_windup, attack, hit, death.
##
## À la mort, l'ennemi est libéré par son propre code (~0,23 s, inchangé) : le modèle passe alors dans une
## « dépouille » posée dans le monde, qui joue `death` et se dissout pendant la chute (src/vfx/enemy_dissolve.gd,
## feedback.json > enemy_dissolve ; avant le 2026-12-02 elle s'enfonçait d'un bloc dans le sol). Présentation seule :
## ni collision, ni groupe, ni signal. Le Pétard qui explose n'en laisse pas : l'explosion le remplace.

const Phase := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase
const AttackWeight := preload("res://src/gameplay/enemies/attack_weight_model.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const GameData := preload("res://src/core/game_data.gd")
const EnemyRagdoll := preload("res://src/gameplay/enemies/enemy_ragdoll.gd")
const EnemyDissolve := preload("res://src/vfx/enemy_dissolve.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const CrowdVariety := preload("res://src/vfx/crowd_variety.gd")
const EnemyVariety := preload("res://src/vfx/enemy_variety.gd")
## Priorité « ambiance » du budget de lisibilité (readability_model.gd > P4) pour les braises de la dissolution.
const P4_AMBIENT := 4

## Clips obligatoires d'un modèle d'ennemi riggé.
const CLIPS: Array[String] = ["idle", "move", "attack_windup", "attack", "hit", "death"]
## Fondu entre deux clips (s). Réglage visuel.
const BLEND := 0.12
## Vitesse horizontale (m/s) au-delà de laquelle l'ennemi est « en marche ».
const MOVE_THRESHOLD := 0.35
## Bornes de la vitesse de lecture de `move` (rapport vitesse réelle / vitesse de base de l'ennemi).
const MOVE_RATE_MIN := 0.6
const MOVE_RATE_MAX := 1.6
## Dépouille : temps où le corps reste au sol après la fin de `death`, puis durée et profondeur de l'enfoncement (s, m).
const CORPSE_HOLD := 0.35
const CORPSE_SINK_TIME := 0.45
const CORPSE_SINK_DEPTH := 0.9
## Propriétés lues (dans cet ordre) pour connaître la durée de préparation de l'attaque en cours.
const WINDUP_PROPS: Array[StringName] = [&"windup_time", &"_windup", &"_fuse"]

var enemy: Node3D
var player: AnimationPlayer
var enemy_id := ""
var current := ""
var _lock_left := 0.0
var _last_health := -1.0
var _last_live_phase := -1
var _dead := false
## Pantin de la dépouille (enemy_ragdoll.gd) ; null = mort animée.
var _pantin: PhysicalBoneSimulator3D
## Poids des attaques (2026-11-26) : réglages du type (vide = aucun), pose courante, arrêt de frame restant (s).
var _weight := {}
var _lean := 0.0
var _crouch := 0.0
var _hold_left := 0.0
var _clock := 0.0
## Variété de la foule (2026-12-08, crowd_variety.gd) : réglages (vide = ancien comportement) et graine de l'instance.
var _variety := {}
var _vid := 0
## Constat 10 de l'audit AAA (2026-12-11, enemy_variety.gd) : manière de frapper de l'instance, réaction au coup
## (ressort angulaire : angle, vitesse, coup lourd en cours), recul visuel et lacet du buste.
var _style := {}
var _fl := Vector2.ZERO
var _fl_v := Vector2.ZERO
var _fl_soft := false
var _step := Vector3.ZERO
var _yaw := 0.0


## Branche l'animateur sur `p_enemy` ; `model` est le GLB instancié (enfant de ce nœud).
func setup(p_enemy: Node3D, model: Node, p_enemy_id: String) -> void:
	enemy = p_enemy
	enemy_id = p_enemy_id
	player = model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	if player == null:
		return
	prepare_player(player)
	_variety = CrowdVariety.config(GameData.get_domain("feedback"))
	_vid = enemy.get_instance_id()
	_style = EnemyVariety.strike_style(_variety, _vid)
	_last_health = float(enemy.get("health"))
	if enemy.has_signal("ai_phase_changed"):
		enemy.connect("ai_phase_changed", _on_phase_changed)
	if enemy.has_signal("died"):
		enemy.connect("died", _on_died)
	_weight = AttackWeight.config_for(GameData.get_domain("feedback").get("enemy_weight", {}), enemy_id)
	if not _weight.is_empty():
		Combat.events().damage_taken.connect(_on_damage_taken)
	_play("idle")
	# désynchronise les ennemis apparus ensemble
	if player.has_animation("idle"):
		player.seek(fmod(float(enemy.get_instance_id() % 997) * 0.37, player.get_animation("idle").length), true)


## Boucles : idle et move (réglé sur les animations partagées du GLB, identique pour toutes les instances).
static func prepare_player(p: AnimationPlayer) -> void:
	for clip: String in CLIPS:
		if p.has_animation(clip):
			p.get_animation(clip).loop_mode = Animation.LOOP_LINEAR if clip in ["idle", "move"] else Animation.LOOP_NONE


## Clip voulu pour une phase d'IA (logique pure, testée). `speed` : vitesse horizontale ; `playing` : clip en cours.
## L'attaque reste jouée pendant la récupération (elle contient son retour au repos, et le bouclier baissé du Tank).
static func clip_for(phase: int, speed: float, playing: String) -> String:
	match phase:
		Phase.MOVE:
			return "move" if speed > MOVE_THRESHOLD else "idle"
		Phase.WINDUP:
			return "attack_windup"
		Phase.ACTIVE:
			return "attack"
		Phase.RECOVER:
			return "attack" if playing == "attack" else "idle"
		Phase.STUNNED:
			return "hit" if playing == "hit" else "idle"
		Phase.DEAD:
			return "death"
	return "idle"


## Vrai si un coup reçu dans cette phase joue `hit` : jamais pendant la préparation ni le coup, pour garder le
## télégraphe lisible (le flash de dégâts suffit alors).
static func hit_allowed(phase: int) -> bool:
	return phase == Phase.SPAWN or phase == Phase.MOVE or phase == Phase.RECOVER or phase == Phase.STUNNED


func _process(delta: float) -> void:
	if _dead or player == null or not is_instance_valid(enemy):
		return
	_lock_left -= delta
	var phase := int(enemy.get("ai_phase"))
	if _hold_left > 0.0:
		# Arrêt de frame : le coup a porté, le geste reste figé un instant (pose et clip)
		_hold_left -= delta
		player.speed_scale = 0.0
		if _hold_left <= 0.0:
			player.speed_scale = AttackWeight.recover_rate(_weight) if phase == Phase.RECOVER else 1.0
		return
	var health := float(enemy.get("health"))
	if health < _last_health and health > 0.0:
		_flinch(phase)
		if hit_allowed(phase):
			_play("hit", 1.0, true)
			_lock_left = player.current_animation_length
	_last_health = health
	_apply_weight(phase, delta)
	if _lock_left > 0.0:
		return
	var v: Vector3 = enemy.get("velocity")
	var speed := Vector2(v.x, v.z).length()
	var want := clip_for(phase, speed, current if player.is_playing() else "")
	if want == "move":
		var base := maxf(float(enemy.get("move_speed")), 0.1)
		_play(want, clampf(speed / base, MOVE_RATE_MIN, MOVE_RATE_MAX))
	elif want != current:
		_play(want)
	elif want == "attack" and phase == Phase.RECOVER and not _weight.is_empty():
		player.speed_scale = AttackWeight.recover_rate(_weight)   # retour au repos ralenti : geste lourd


## Pose ajoutée au modèle (ce nœud), lissée ; jamais à l'ennemi : anticipation, frappe et récupération (poids des
## attaques), manière de frapper de l'instance (enroulement du buste, armement plus ou moins profond) et réaction
## au dernier coup reçu (ressort angulaire, recul d'un pas sur un coup lourd).
func _apply_weight(phase: int, delta: float) -> void:
	_clock += delta
	var t := 0.0
	if phase == Phase.WINDUP:
		t = float(enemy.get("phase_time")) / maxf(_windup_time(), 0.05)
	elif phase == Phase.RECOVER:
		var rec: Variant = enemy.get("recover_time")
		t = float(enemy.get("phase_time")) / maxf(float(rec) if rec != null else 0.6, 0.05)
	var shake := 0.0
	if not _weight.is_empty():
		var target: Dictionary = AttackWeight.pose(phase, t, _weight)
		var rate := float(_weight.get("strike_snap", 40.0)) if phase == Phase.ACTIVE else float(_weight.get("smooth", 14.0))
		var k := 1.0 - exp(-rate * delta)
		var depth := float(_style.get("depth", 1.0))
		_lean = lerpf(_lean, float(target["lean"]) * depth, k)
		_crouch = lerpf(_crouch, float(target["crouch"]) * depth, k)
		shake = float(target["tremble"]) * float(_weight.get("tremble_m", 0.03))
	var yaw_target := EnemyVariety.strike_yaw(_style, _variety, phase, t, Phase.WINDUP, Phase.ACTIVE, Phase.RECOVER)
	var strike: Dictionary = _variety.get("strike", {})
	var yaw_rate := float(strike.get("snap", 30.0)) if phase == Phase.ACTIVE else float(strike.get("smooth", 10.0))
	_yaw = lerpf(_yaw, yaw_target, 1.0 - exp(-yaw_rate * delta))
	if _fl != Vector2.ZERO or _fl_v != Vector2.ZERO:
		var next := EnemyVariety.flinch_step(_variety, _fl, _fl_v, delta, _fl_soft)
		_fl = next[0]
		_fl_v = next[1]
		if _fl.length() < 0.001 and _fl_v.length() < 0.01:
			_fl = Vector2.ZERO
			_fl_v = Vector2.ZERO
			_fl_soft = false
	if _step != Vector3.ZERO:
		var back := float((_variety.get("flinch", {}) as Dictionary).get("step_return", 6.0))
		_step = _step.lerp(Vector3.ZERO, 1.0 - exp(-back * delta))
		if _step.length() < 0.002:
			_step = Vector3.ZERO
	rotation = Vector3(-_lean + _fl.x, _yaw, _fl.y)   # x : + = buste vers l'arrière (−_lean : penché avant)
	position = Vector3(sin(_clock * 55.0) * shake, -_crouch, 0.0) + _step


## Coup reçu : le corps visuel part dans le sens du coup (de face, de côté), plus fort et plus lent sur un coup
## lourd, à peine pendant la préparation et le coup (le télégraphe reste lisible). Présentation seule.
func _flinch(phase: int) -> void:
	if _variety.is_empty() or not is_instance_valid(enemy):
		return
	var origin: Vector3 = enemy.get("last_hit_origin")
	var push := enemy.global_position - origin
	if origin == Vector3.ZERO:
		push = Vector3.ZERO
	var local := global_basis.inverse() * push if is_inside_tree() else push
	var heavy := bool(enemy.get("last_hit_heavy"))
	var kick := EnemyVariety.flinch_kick(_variety, local, heavy, not hit_allowed(phase))
	_fl_v += kick["spin"] as Vector2
	_fl_soft = _fl_soft or bool(kick["soft"])
	_step += kick["step"] as Vector3


## Arrêt de frame de l'attaquant quand son coup touche un héros (feedback.json > enemy_weight > hit_hold_s).
func _on_damage_taken(packet: RefCounted, target: Object) -> void:
	if _dead or player == null or not is_instance_valid(enemy) or packet.source != enemy:
		return
	if not (target is Node) or not (target as Node).is_in_group("player") or int(packet.final_damage) <= 0:
		return
	_hold_left = maxf(_hold_left, float(_weight.get("hit_hold_s", 0.0)))


func _on_phase_changed(phase: int, _tick: int) -> void:
	if _dead or player == null:
		return
	if phase != Phase.DEAD:
		_last_live_phase = phase
	match phase:
		Phase.WINDUP:
			# La pose maximale tombe à la fin de la préparation, quelle que soit sa durée (graine, Élite, affixe)
			var length := player.get_animation("attack_windup").length if player.has_animation("attack_windup") else 0.5
			_play("attack_windup", length / maxf(_windup_time(), 0.2), true)
			_lock_left = 0.0
		Phase.ACTIVE:
			_play("attack", 1.0, true)
			_lock_left = player.current_animation_length * 0.5
		Phase.STUNNED:
			_play("hit", 1.0, true)
			_lock_left = player.current_animation_length


func _windup_time() -> float:
	for prop in WINDUP_PROPS:
		var value: Variant = enemy.get(prop)
		if value != null:
			return float(value)
	return 0.5


func _play(clip: String, rate := 1.0, restart := false) -> void:
	if not player.has_animation(clip):
		return
	# Chaque ennemi a son allure (idle, move, hit, death ; jamais la préparation ni le coup, calés sur le télégraphe)
	rate *= CrowdVariety.rate_mult(_variety, _vid, clip)
	if clip == current and not restart:
		player.speed_scale = rate
		return
	player.play(clip, BLEND)
	if restart:
		player.seek(0.0, true)
	else:
		# Une vague qui se met en marche ne marche plus au pas : chacun reprend sa boucle à sa propre phase
		var start := CrowdVariety.loop_start(_variety, _vid, clip, player.get_animation(clip).length)
		if start > 0.0:
			player.seek(start, true)
	player.speed_scale = rate
	current = clip


## Vrai si cette mort laisse une dépouille animée (le Pétard qui explose n'en laisse pas).
static func leaves_corpse(id: String, last_live_phase: int) -> bool:
	return not (id == "petard" and (last_live_phase == Phase.WINDUP or last_live_phase == Phase.ACTIVE))


func _on_died(_enemy: Node3D) -> void:
	if _dead or player == null:
		return
	_dead = true
	if not leaves_corpse(enemy_id, _last_live_phase):
		return
	_make_corpse.call_deferred(global_transform)


func _make_corpse(xf: Transform3D) -> void:
	var world := enemy.get_parent() if is_instance_valid(enemy) else null
	if world == null or not world.is_inside_tree():
		return
	# Les dépouilles vont dans un nœud dédié, pas parmi les ennemis : le code et les tests qui lisent les enfants
	# du gestionnaire de vagues ne doivent jamais tomber sur une dépouille
	var holder := world.get_node_or_null("Depouilles")
	if holder == null:
		holder = Node3D.new()
		holder.name = "Depouilles"
		world.add_child(holder)
		world.move_child(holder, 0)   # premier enfant : jamais pris pour « le dernier ennemi apparu »
	var corpse := Node3D.new()
	corpse.name = "Depouille"
	holder.add_child(corpse)
	reparent(corpse, false)
	transform = Transform3D.IDENTITY
	corpse.global_transform = xf
	scale = Vector3.ONE
	# l'alerte et le flash s'éteignent (leurs tweens appartenaient à l'ennemi, libéré)
	var mats: Array = enemy.get("_model_mats") if is_instance_valid(enemy) else []
	var tween := corpse.create_tween()
	for m: BaseMaterial3D in mats:
		tween.parallel().tween_property(m, "emission_energy_multiplier", 0.0, 0.15)
	var length := _fall_as_ragdoll(xf)
	if _pantin == null:
		var death_rate := CrowdVariety.rate_mult(_variety, _vid, "death")
		player.speed_scale = death_rate
		player.play("death", 0.05)
		current = "death"
		length = (player.get_animation("death").length if player.has_animation("death") else 0.5) / death_rate
		length += _stage_death(corpse, xf, death_rate)
	var cfg := EnemyDissolve.config(GameData.get_domain("feedback"))
	if not bool(cfg.get("enabled", true)):
		# Ancien comportement (réglage enabled = false) : le corps reste au sol puis s'enfonce d'un bloc
		tween.tween_interval(length + CORPSE_HOLD)
		tween.tween_property(corpse, "position:y", corpse.position.y - CORPSE_SINK_DEPTH, CORPSE_SINK_TIME) \
			.set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_IN)
		tween.tween_callback(corpse.queue_free)
		return
	# Dissolution (2026-12-02, GDD Feedback & juice) : commence pendant la chute, se termine corps dissous
	var plan := EnemyDissolve.timeline(cfg, length)
	var body_color: Variant = enemy.get("_base_color") if is_instance_valid(enemy) else null
	var tint := EnemyDissolve.edge_tint(body_color if body_color is Color else Color.WHITE, cfg)
	var size := float(enemy.get("_visual_scale")) if is_instance_valid(enemy) and enemy.get("_visual_scale") != null else 1.0
	var pattern_seed := EnemyDissolve.seed_for(corpse.get_instance_id())
	var dissolve := corpse.create_tween()
	dissolve.tween_interval(float(plan["start"]))
	dissolve.tween_callback(_start_dissolve.bind(corpse, cfg, tint, pattern_seed, size, float(plan["duration"])))


## Pantin articulé (2026-12-30, enemy_ragdoll.gd) : le corps quitte son clip et tombe de son poids, dans le sens du
## coup. Renvoie le temps (s) laissé à la chute pour le calendrier de la dissolution ; `_pantin` reste null si la mort
## animée doit prendre le relais.
func _fall_as_ragdoll(xf: Transform3D) -> float:
	var cfg: Dictionary = GameData.get_domain("feedback").get("enemy_ragdoll", {})
	if cfg.is_empty() or not is_instance_valid(enemy):
		return 0.0
	var origin: Vector3 = enemy.get("last_hit_origin")
	var killer: Variant = enemy.get("killer")
	if origin == Vector3.ZERO and killer is Node3D and is_instance_valid(killer):
		origin = (killer as Node3D).global_position
	var away := xf.origin - origin if origin != Vector3.ZERO else xf.basis.z   # l'avant est −Z : il part en arrière
	var carried: Variant = enemy.get("velocity")
	_pantin = EnemyRagdoll.drop(self, enemy_id, cfg, away, bool(enemy.get("last_hit_heavy")),
		carried if carried is Vector3 else Vector3.ZERO, CrowdVariety.signed(_vid, 131))
	if _pantin == null:
		return 0.0
	player.pause()
	current = "death"
	return float(cfg.get("fall_s", 2.2))


## Mise en scène propre à chaque mort (2026-12-08, crowd_variety.gd > death_plan) : la dépouille fait face au coup
## qui l'a tuée, glisse dans son sens (plus loin sur un coup lourd) et bascule d'un angle qui lui est propre.
## Façon de mourir (2026-12-11, enemy_variety.gd > death_style) : « chute » (en arrière), « avant » (tombe face au
## sol), « projete » (coup lourd : soulevé, jeté loin en tournant), « agonie » (la machine tressaute, son geste
## ralenti, puis lâche). Renvoie le temps (s) ajouté avant la fin de la chute. Présentation seule : la dépouille
## n'a ni collision ni groupe.
func _stage_death(corpse: Node3D, xf: Transform3D, death_rate: float) -> float:
	if _variety.is_empty() or not is_instance_valid(enemy):
		return 0.0
	var origin: Vector3 = enemy.get("last_hit_origin")
	var killer: Variant = enemy.get("killer")
	if origin == Vector3.ZERO and killer is Node3D and is_instance_valid(killer):
		origin = (killer as Node3D).global_position
	var heavy := bool(enemy.get("last_hit_heavy"))
	var plan := CrowdVariety.death_plan(_variety, _vid, xf.origin, origin, -xf.basis.z, heavy)
	var style := EnemyVariety.death_style(_variety, _vid, heavy)
	var sp := EnemyVariety.death_params(_variety, style)
	var push: Vector3 = plan["push"]
	var slide := float(plan["slide_m"]) * float(sp.get("slide_mult", 1.0))
	var tip := absf(float(plan["tip"])) * float(sp.get("tip_mult", 1.0))
	var slide_s := maxf(float(plan["slide_s"]) * float(sp.get("time_mult", 1.0)), 0.01)
	var yaw := float(plan["yaw"]) + CrowdVariety.signed(_vid, 89) * deg_to_rad(float(sp.get("spin_deg", 0.0)))
	if style == "avant":
		tip = -tip   # + = vers l'arrière (rotation.x = −penché avant, voir _apply_weight) : ici face au sol
	corpse.rotate_y(yaw)
	var delay := 0.0
	var extra := 0.0
	if style == "agonie":
		# La machine refuse de tomber : geste ralenti et secousses, puis la chute reprend à son allure
		delay = float(sp.get("hold_s", 0.4))
		var slow := clampf(float(sp.get("clip_slow", 0.3)), 0.05, 1.0)
		extra = delay * (1.0 - slow)
		player.speed_scale = death_rate * slow
		var shake_m := float(sp.get("shake_m", 0.04))
		var hz := float(sp.get("shake_hz", 22.0))
		var jolt := func(u: float) -> void:
			var a := shake_m * (1.0 - u * 0.5)
			position = Vector3(sin(u * delay * hz * TAU) * a, 0.0, cos(u * delay * hz * 0.7 * TAU) * a * 0.6)
		var hold := corpse.create_tween()
		hold.tween_method(jolt, 0.0, 1.0, delay)
		hold.tween_callback(func() -> void:
			position = Vector3.ZERO
			if player != null:
				player.speed_scale = death_rate)
	var tween := corpse.create_tween().set_parallel(true)
	if slide > 0.0:
		tween.tween_property(corpse, "position:x", corpse.position.x + push.x * slide, slide_s) \
			.set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT).set_delay(delay)
		tween.tween_property(corpse, "position:z", corpse.position.z + push.z * slide, slide_s) \
			.set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT).set_delay(delay)
	var lift := float(sp.get("lift_m", 0.0)) * (float(enemy.get("_visual_scale")) if enemy.get("_visual_scale") != null else 1.0)
	if lift > 0.0:
		# Projeté : arc soulevé puis retombée, le temps de la glissade
		var y0 := corpse.position.y
		var arc := corpse.create_tween()
		arc.tween_property(corpse, "position:y", y0 + lift, slide_s * 0.4).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_OUT)
		arc.tween_property(corpse, "position:y", y0, slide_s * 0.6).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_IN)
	if absf(tip) > 0.0001:
		tween.tween_property(self, "rotation:x", tip, slide_s * 1.6) \
			.set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_OUT).set_delay(delay)
	return extra


## Début de la dissolution : matériaux remplacés, avancement 0 → 1, léger affaissement, braises et suie ; la
## dépouille est libérée quand le corps a entièrement disparu.
func _start_dissolve(corpse: Node3D, cfg: Dictionary, tint: Color, pattern_seed: float, size: float, duration: float) -> void:
	if not is_instance_valid(corpse) or not corpse.is_inside_tree():
		return
	var mats := EnemyDissolve.apply(self, cfg, tint, pattern_seed)
	_ash(corpse, cfg, tint, size, duration)
	if _pantin != null and is_instance_valid(_pantin):
		_dissolve_ragdoll(corpse, mats, duration)
		return
	var tween := corpse.create_tween()
	var found := find_children("*", "Skeleton3D", true, false)
	var skeleton: Skeleton3D = found[0] as Skeleton3D if not found.is_empty() else null
	var step := func(v: float) -> void:
		EnemyDissolve.set_progress(mats, v)
		if is_instance_valid(skeleton) and is_instance_valid(corpse):
			EnemyDissolve.set_axis(mats, EnemyDissolve.body_axis(skeleton, corpse.global_position))
	step.call(0.0)
	tween.tween_method(step, 0.0, 1.0, duration)
	tween.parallel().tween_property(corpse, "position:y", corpse.position.y - float(cfg.get("sink_m", 0.12)) * size,
		duration).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_IN)
	tween.tween_callback(corpse.queue_free)


## Dissolution d'un pantin : elle suit le corps là où il est tombé, de la tête vers les pieds, sans enfoncement.
func _dissolve_ragdoll(corpse: Node3D, mats: Array[ShaderMaterial], duration: float) -> void:
	var skeleton := _pantin.get_parent() as Skeleton3D
	var step := func(v: float) -> void:
		EnemyDissolve.set_progress(mats, v)
		if is_instance_valid(_pantin) and is_instance_valid(corpse):
			var head := corpse.global_position + EnemyDissolve.body_axis(skeleton, corpse.global_position)
			var line := EnemyRagdoll.body_line(_pantin, head)
			EnemyDissolve.set_axis(mats, line["axis"])
			EnemyDissolve.set_origin(mats, line["feet"])
	step.call(0.0)
	var tween := corpse.create_tween()
	tween.tween_method(step, 0.0, 1.0, duration)
	tween.tween_callback(corpse.queue_free)


## Braises pâles et suie qui montent du corps (P4 : réduites puis coupées par le budget de lisibilité, et absentes
## en qualité d'effets basse).
func _ash(corpse: Node3D, cfg: Dictionary, tint: Color, size: float, duration: float) -> void:
	var fb := corpse.get_node_or_null("/root/Feedback")
	var budget := 1.0
	if fb != null:
		if fb.has_method("fx_quality") and int(fb.call("fx_quality")) <= 0:
			return
		if fb.has_method("register_effect"):
			budget = float(fb.call("register_effect", P4_AMBIENT, duration))
	if budget <= 0.0:
		return
	var world := corpse.get_parent()
	var at := corpse.global_position + Vector3.UP * 0.7 * size
	if _pantin != null and is_instance_valid(_pantin):
		at = EnemyRagdoll.body_line(_pantin, corpse.global_position)["hips"]
	FxBursts.emit(world, FxBursts.EMBERS, at, Vector3.UP, tint, roundi(float(cfg.get("embers", 10)) * budget),
		1.0, float(cfg.get("ember_size", 0.9)) * size, duration)
	var soot := Color(str(cfg.get("smoke_color", "#2B2523")))
	soot.a = float(cfg.get("smoke_alpha", 0.55))
	FxBursts.emit(world, FxBursts.SMOKE, at, Vector3.UP, soot, roundi(float(cfg.get("smoke", 4)) * budget),
		0.6, 0.6 * size, duration)
