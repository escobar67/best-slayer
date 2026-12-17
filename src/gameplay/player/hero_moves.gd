extends RefCounted
## Combos avancés des héros (2026-11-14, GDD Héros & compétences > « Combos avancés ») :
##   - clic maintenu : charge puis coup au relâchement (Estoc chargé, Mur d'acier, Éventail d'éclats, Élan) ;
##   - saut pendant le combo (clic puis saut) : Lame montante, Bond du bélier, Envol de braise ;
##   - finisher « pause » (clic, clic, courte pause, clic) : Moulinet, Talon à retardement ;
##   - attaque aérienne de Demain-9 : Piqué (coup de pied en diagonale qui rebondit sur une touche) ;
##   - échos retardés (Élan chargé à fond, Talon à retardement).
## Simulation du serveur, en ticks, sans hasard : mêmes entrées ⇒ mêmes coups. Les effets visuels passent par Fx et
## les animateurs lisent `special_attack` (« charge », « charge_cancel », « charge_release », « rising », « leap »,
## « ember_rise », « dive », « dive_bounce », « spin », « echo »). Réglages : bloc `combos` de la fiche du héros.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const Fx := preload("res://src/core/fx.gd")
const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")
const SevereFx := preload("res://src/vfx/severe_fx.gd")
const BrecheFx := preload("res://src/vfx/breche_fx.gd")
const DemainFx := preload("res://src/vfx/demain_fx.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const KitBolts := preload("res://src/gameplay/player/kit_bolts.gd")
const AttackRunner := preload("res://src/gameplay/combat/attack_runner.gd")

var player: CharacterBody3D
var hero_id := ""
## Bloc `combos` de la fiche du héros (vide : aucun combo avancé)
var cfg: Dictionary = {}
var accent := Color.WHITE

## Clic maintenu : ticks d'appui continu, puis charge en cours
var hold_ticks := 0
## L'appui en cours peut devenir une charge (faux s'il a servi à une plongée, un piqué, une percée…)
var _hold_eligible := false
var charging := false
var charge_ticks := 0
var _charge_ready_shown := false
var _charge_full_shown := false
## Ticks écoulés depuis la fin du dernier coup du combo (finisher « pause »)
var idle_ticks := 999
## Piqué de Demain-9
var diving := false
var dive_ticks := 0
var dive_bounces := 0
var dive_dir := Vector3.FORWARD
var _dive_hit: Dictionary = {}
## Échos retardés en attente : {ticks, kind ("sweep" | "wedge"), from, to, dir, reach, half_angle, radius, damage,
## knockback, tag}
var echoes: Array[Dictionary] = []
## Écho à poser à la fin de la ruée en cours (Élan chargé à fond)
var _echo_on_strike_end := false
## Ancre plongeante : la chaîne de Piqués en cours a été lancée ancre posée
var _anchored_chain := false


func _init(owner: CharacterBody3D, p_hero_id: String, p_cfg: Dictionary, p_accent := Color.WHITE) -> void:
	player = owner
	hero_id = p_hero_id
	cfg = p_cfg
	accent = p_accent


# --- Règles pures (testées sans scène) ------------------------------------------------------------------------------

## Part de charge (0..1) après `ticks` ticks de charge : 0 au seuil `min_ticks`, 1 à `full_ticks`, −1 sous le seuil.
## Exemple : min 18, full 54 → 18 ticks = 0,0 ; 36 ticks = 0,5 ; 60 ticks = 1,0 ; 10 ticks = −1.
static func charge_ratio(ticks: int, min_ticks: int, full_ticks: int) -> float:
	if ticks < min_ticks:
		return -1.0
	if full_ticks <= min_ticks:
		return 1.0
	return clampf(float(ticks - min_ticks) / float(full_ticks - min_ticks), 0.0, 1.0)


## Valeur d'un réglage [min, max] (ou d'un nombre seul) pour la part de charge `ratio` (0..1).
## Exemple : `scaled([22.0, 48.0], 0.5)` → 35.
static func scaled(value: Variant, ratio: float) -> float:
	if value is Array and (value as Array).size() >= 2:
		return lerpf(float(value[0]), float(value[1]), clampf(ratio, 0.0, 1.0))
	return float(value)


## Vrai si un clic arrivé `idle` ticks après la fin du 2e coup ouvre le finisher « pause » (bornes incluses).
static func is_pause_click(idle: int, pause_min: int, pause_max: int) -> bool:
	return idle >= pause_min and idle <= pause_max


## Dégâts du piqué au rebond n° `bounces` (0 = premier piqué) : base + bonus par rebond déjà réussi.
static func dive_damage(base: float, per_bounce: float, bounces: int) -> float:
	return base + per_bounce * float(maxi(bounces, 0))


## Vitesse du piqué : vers l'avant `dir` (horizontal) à `speed_h`, vers le bas à `speed_v`.
static func dive_velocity(dir: Vector3, speed_h: float, speed_v: float) -> Vector3:
	var flat := Vector3(dir.x, 0.0, dir.z).normalized()
	return flat * speed_h + Vector3.DOWN * speed_v


## Multiplicateur de dégâts d'un coup venu de `from` sur un héros tourné vers `facing`, en garde frontale
## (Mur d'acier) : `1 − block` dans le demi-angle frontal, 1 ailleurs.
static func front_block_multiplier(hero_pos: Vector3, facing: Vector3, from: Vector3, half_angle_deg: float, block: float) -> float:
	var to_source := Vector3(from.x - hero_pos.x, 0.0, from.z - hero_pos.z)
	var flat := Vector3(facing.x, 0.0, facing.z)
	if to_source.length_squared() < 0.0001 or flat.length_squared() < 0.0001:
		return 1.0
	var angle := rad_to_deg(flat.normalized().angle_to(to_source.normalized()))
	return 1.0 - clampf(block, 0.0, 1.0) if angle <= half_angle_deg else 1.0


# --- Clic maintenu : charge ----------------------------------------------------------------------------------------

func has_charge() -> bool:
	return cfg.has("charge")


func _charge_cfg() -> Dictionary:
	return cfg.get("charge", {})


## Lit le clic maintenu du tick. Démarre, entretient ou relâche la charge. Appelé avant les autres entrées.
func tick_input(frame: RefCounted) -> void:
	if player.is_attacking or diving:
		idle_ticks = 0
	else:
		idle_ticks = mini(idle_ticks + 1, 999)
	var held: bool = frame.is_held(InputFrame.ATTACK)
	if charging:
		if not _can_keep_charging():
			cancel_charge()
		elif held:
			charge_ticks += 1
			_charge_feedback()
		else:
			_release_charge()
		return
	if not held:
		hold_ticks = 0
		_hold_eligible = false
		return
	if frame.has(InputFrame.ATTACK):
		hold_ticks = 0           # nouvel appui : le compte repart
		_hold_eligible = true
	# un appui consommé par un coup spécial (plongée, piqué, percée, bélier) ne devient jamais une charge
	if player.get("_special_kind") != "" or player.get("_plunging") or diving or player.is_dashing \
			or not player.is_on_floor():
		_hold_eligible = false
	if not _hold_eligible or not has_charge():
		return
	hold_ticks += 1
	# la charge attend que le coup en cours ait frappé (jamais pendant sa préparation ni sa phase active)
	var phase: int = (player.get("_attack_runner") as RefCounted).get("phase")
	if hold_ticks >= int(_charge_cfg().get("hold_ticks", 16)) and _can_start_charge() \
			and phase != AttackRunner.Phase.WINDUP and phase != AttackRunner.Phase.ACTIVE:
		_start_charge()


func _can_start_charge() -> bool:
	return player.is_on_floor() and not player.get("_dead") and not player.is_dashing \
		and int(player.get("_strike_ticks_left")) <= 0 and int(player.get("_strike_recover")) <= 0 \
		and not player.get("_plunging") and int(player.get("_plunge_recover")) <= 0 \
		and int(player.get("_stagger_ticks")) <= 0 and float(player.get("_ult_windup_left")) < 0.0 \
		and int(player.get("_air_cast_left")) <= 0 and not diving


func _can_keep_charging() -> bool:
	return not player.get("_dead") and int(player.get("_stagger_ticks")) <= 0 and not player.is_dashing \
		and float(player.get("_ult_windup_left")) < 0.0


func _start_charge() -> void:
	player.call("_cancel_attack")
	player.call("_clear_combo_flags")
	(player.get("_attack_runner") as RefCounted).call("close_combo")
	charging = true
	charge_ticks = 0
	_charge_ready_shown = false
	_charge_full_shown = false
	player.emit_signal("special_attack", "charge")


## Charge relâchée trop tôt, coup reçu, dash, saut, compétence : la charge se perd sans coup.
func cancel_charge() -> void:
	_hold_eligible = false
	if not charging:
		return
	charging = false
	charge_ticks = 0
	hold_ticks = 0
	player.emit_signal("special_attack", "charge_cancel")


## Facteur de vitesse de déplacement pendant la charge (1 hors charge).
func move_factor() -> float:
	return float(_charge_cfg().get("move_factor", 0.4)) if charging else 1.0


## Part de charge actuelle (0..1), −1 si la charge n'a pas encore atteint son seuil.
func current_ratio() -> float:
	var c := _charge_cfg()
	return charge_ratio(charge_ticks, int(c.get("min_ticks", 18)), int(c.get("full_ticks", 54)))


func _charge_feedback() -> void:
	var ratio := current_ratio()
	var ground: Vector3 = player.global_position + Vector3.UP * 0.05
	# Sévère (effets refaits le 2026-11-22) : les braises s'amassent dans sa main, la flamme y grandit
	if hero_id == "severe" and SevereFx.enabled(player):
		var hand: Vector3 = player.global_position + Vector3.UP * 1.3
		var done := ratio >= 1.0 and not _charge_full_shown
		if ratio >= 0.0 and not _charge_ready_shown:
			_charge_ready_shown = true
			player.emit_signal("combo_cue", "charge_ready")
		if done:
			_charge_full_shown = true
			Audio.play(str(_charge_cfg().get("full_sound", "gem")), player.global_position)
			player.emit_signal("combo_cue", "charge_full")
			SevereFx.flame(player.get_parent(), hand - Vector3.UP * 0.6, 1.4, 0.6, 0.35, 2.6)
		if charge_ticks % 10 == 0:
			SevereFx.embers(player.get_parent(), hand, 4 + int(maxf(ratio, 0.0) * 8.0), 0.5, 0.5, 1.0)
		return
	# Demain-9 et Brèche (effets refaits le 2026-11-22) : pas d'anneaux au sol pendant la charge
	if (hero_id == "demain_9" and DemainFx.enabled(player)) or (hero_id == "breche" and BrecheFx.enabled(player)):
		var ready_now := ratio >= 0.0 and not _charge_ready_shown
		var full_now := ratio >= 1.0 and not _charge_full_shown
		if ready_now:
			_charge_ready_shown = true
			player.emit_signal("combo_cue", "charge_ready")
		if full_now:
			_charge_full_shown = true
			Audio.play(str(_charge_cfg().get("full_sound", "gem")), player.global_position)
			player.emit_signal("combo_cue", "charge_full")
		if charge_ticks % 12 == 0 or full_now:
			var at: Vector3 = player.global_position + Vector3.UP * 1.0
			if hero_id == "demain_9":
				DemainFx.time_shards(player.get_parent(), at, 2 + int(maxf(ratio, 0.0) * 4.0), 2.0, 0.2)
				if full_now:
					DemainFx.afterimage(player)
			else:
				BrecheFx.charge_pulse(player.get_parent(), player.global_position, ratio, full_now)
		return
	# Fantassin (effets refaits le 2026-11-22) : l'énergie est aspirée vers la lame, sans cercle au sol
	if hero_id == "fantassin" and FantassinFx.enabled(player):
		var sword: Vector3 = player.global_position + Vector3.UP * 1.2
		var full := ratio >= 1.0 and not _charge_full_shown
		if ratio >= 0.0 and not _charge_ready_shown:
			_charge_ready_shown = true
			player.emit_signal("combo_cue", "charge_ready")
		if full:
			_charge_full_shown = true
			Audio.play(str(_charge_cfg().get("full_sound", "gem")), player.global_position)
			player.emit_signal("combo_cue", "charge_full")
		if charge_ticks % 8 == 0 or full:
			FantassinFx.charge_pulse(player.get_parent(), sword, maxf(ratio, 0.0), full)
		if charge_ticks % 6 == 0:
			player.call("_pulse_sword", 1.0 + 3.0 * maxf(ratio, 0.0))
		return
	if ratio >= 0.0 and not _charge_ready_shown:
		_charge_ready_shown = true
		Fx.ground_hit(player.get_parent(), ground, 1.1, Color(accent, 0.7), 0.25)
		player.emit_signal("combo_cue", "charge_ready")
	if ratio >= 1.0 and not _charge_full_shown:
		_charge_full_shown = true
		Fx.ground_hit(player.get_parent(), ground, 1.8, Color(accent, 0.95), 0.32)
		Fx.nova(player.get_parent(), ground, 1.4, accent, 6, 0.2)
		Audio.play(str(_charge_cfg().get("full_sound", "gem")), player.global_position)
		player.emit_signal("combo_cue", "charge_full")
	if charge_ticks % 12 == 0:
		# Pulsation au sol pendant la charge : plus large et plus vive à mesure qu'elle monte
		var k := maxf(ratio, 0.0)
		Fx.ground_hit(player.get_parent(), ground, 0.7 + 0.9 * k, Color(accent, 0.3 + 0.45 * k), 0.2)
	if hero_id == "fantassin" and charge_ticks % 6 == 0:
		player.call("_pulse_sword", 1.0 + 3.0 * maxf(ratio, 0.0))


func _release_charge() -> void:
	var ratio := current_ratio()
	charging = false
	hold_ticks = 0
	if ratio < 0.0:
		charge_ticks = 0
		player.emit_signal("special_attack", "charge_cancel")
		return
	charge_ticks = 0
	var forward: Vector3 = player.call("aim_forward")   # vers le viseur (morceau 2 du viseur fixe)
	player.set("_attack_dir", forward)
	(player.get("body") as Node3D).rotation.y = atan2(-forward.x, -forward.z)
	player.emit_signal("special_attack", "charge_release")
	match hero_id:
		"fantassin", "demain_9":
			_release_lunge(forward, ratio)
		"breche":
			_release_push(forward, ratio)
		"severe":
			_release_fan(forward, ratio)


## Estoc chargé (Fantassin) / Élan (Demain-9) : ruée en ligne qui frappe chaque ennemi traversé une fois.
func _release_lunge(forward: Vector3, ratio: float) -> void:
	var c := _charge_cfg()
	var strike := {
		"damage": scaled(c.get("damage", 20.0), ratio),
		"knockback": scaled(c.get("knockback", 8.0), ratio),
		"strike_ticks": roundi(scaled(c.get("strike_ticks", 10), ratio)),
		"strike_speed": float(c.get("strike_speed", 26.0)),
		"hit_radius": float(c.get("hit_radius", 1.3)),
		"recover_ticks": int(c.get("recover_ticks", 8)),
		"rust_marks": int(c.get("rust_marks", 1)),
		"tag": "estoc_charge" if hero_id == "fantassin" else "elan",
	}
	_echo_on_strike_end = hero_id == "demain_9" and ratio >= 1.0 and c.has("echo_delay_ticks")
	if hero_id == "fantassin":
		player.call("arm_charged_thrust")   # Estoc chargé armé : relâché dans la fenêtre de rappel
	player.call("start_lunge", forward, strike, "charge")
	# Le souffle du coup chargé est `sfx > thrust` (joué au départ du coup) : l'ancien son de dash ne reste qu'en repli
	if str(player.call("_attack_sfx", "thrust")) == "":
		Audio.play("demain_dash" if hero_id == "demain_9" else "dash", player.global_position)


## Poussée des remparts (Brèche) : cône devant lui, portée, dégâts et recul selon la charge.
func _release_push(forward: Vector3, ratio: float) -> void:
	var c := _charge_cfg()
	var reach := scaled(c.get("reach", 4.0), ratio)
	var half := float(c.get("half_angle_deg", 55.0))
	var origin: Vector3 = player.global_position
	var hits := 0
	HitQuery.direct(player)   # coup direct : rembobiné en Débordement en ligne (lot 10)
	for node: Node3D in HitQuery.wedge(player.get_world_3d(), origin, forward, reach, half, HitQuery.LAYER_ENEMY, [player]):
		if Combat.hit(node, scaled(c.get("damage", 20.0), ratio), origin, scaled(c.get("knockback", 20.0), ratio),
				player.call("_hero_opts", {"tag": "poussee"})) > 0:
			hits += 1
	var front := origin + forward * reach * 0.55
	if BrecheFx.enabled(player):
		BrecheFx.push_cone(player.get_parent(), origin, forward, reach, half)
	else:
		Fx.ground_hit(player.get_parent(), front, reach * 0.45, Color(accent, 0.9), 0.3)
		Fx.ground_hit(player.get_parent(), front, reach * 0.5, Color(accent, 0.8), 0.3)
	player.call("add_shake", 0.35 + 0.35 * ratio)
	Audio.play(str(player.call("_attack_sfx", "thrust", "breche_coup")), origin)
	if hits > 0:
		player.call("_hit_stop", Feedback.ms("heavy"))
	player.set("_plunge_recover", int(c.get("recover_ticks", 12)))
	# Rupture chargée (audit des héros 2026-12-05, §3.2 n° 3) : à pleine charge, un clic rapide lance la Rupture
	var link: Dictionary = cfg.get("charged_rupture", {})
	if ratio >= 1.0 and not link.is_empty():
		player.set("_rupture_ticks", int(link.get("window_ticks", 12)))


## Nombre d'éclats de l'Éventail (audit des héros 2026-12-05) : `base_projectiles` + floor(`bonus` croissants bonus /
## `bonus_per_projectile`), au plus `max_projectiles`. Sans `bonus_per_projectile` : un éclat par croissant bonus. Pure.
## Exemple : base 2, 1 éclat pour 2 bonus, plafond 5 → bonus 0 : 2 ; bonus 3 : 3 ; bonus 6 ou plus : 5.
static func fan_count(c: Dictionary, bonus: int) -> int:
	var per := maxi(int(c.get("bonus_per_projectile", 1)), 1)
	var count := int(c.get("base_projectiles", 2)) + maxi(bonus, 0) / per
	return mini(count, int(c["max_projectiles"])) if c.has("max_projectiles") else count


## Éventail d'éclats (Sévère) : `count` éclats d'obsidienne en éventail droit devant elle.
func _release_fan(forward: Vector3, ratio: float) -> void:
	var c := _charge_cfg()
	var kit: RefCounted = player.get("_roster_kit")
	if kit == null:
		return
	var count := fan_count(c, roundi(player.call("stat", "crescent_count_add")))
	# Audit des héros 2026-12-05 : écart fixe entre deux éclats (`spread_step_deg`), l'éventail s'ouvre vraiment
	var spread := KitBolts.fan_spread(count, float(c["spread_step_deg"]), 180.0) if c.has("spread_step_deg") \
		else scaled(c.get("spread_deg", [30.0, 70.0]), ratio)
	var origin: Vector3 = player.global_position + Vector3.UP * 1.2 + forward * 0.6
	for direction: Vector3 in KitBolts.fan(forward, count, spread):
		kit.get("bolts").spawn(player.get_parent(), origin, direction, {
			"range": float(c.get("range", 9.0)), "speed": float(c.get("speed", 24.0)),
			"radius": float(c.get("hit_radius", 0.5)), "damage": scaled(c.get("damage", [14.0, 28.0]), ratio),
			"blast_radius": float(c.get("blast_radius", 1.5)), "blast_damage": scaled(c.get("blast_damage", [12.0, 30.0]), ratio), "piercing": true,
			"blast_on_contact": bool(c.get("blast_on_contact", false)),
			"knockback": float(c.get("knockback", 3.0)), "tag": "eventail", "skill": false})
	if SevereFx.enabled(player) and SevereFx.aaa():
		SevereFx.fan_release(player.get_parent(), origin, KitBolts.fan(forward, count, spread), ratio)
	else:
		Fx.nova(player.get_parent(), origin, 0.9, Color(1.0, 0.5, 0.18), count, 0.2)
	Audio.play(str(player.call("_attack_sfx", "thrust", "severe_coup")), player.global_position)
	player.set("_plunge_recover", int(c.get("recover_ticks", 8)))


# --- Saut pendant le combo (clic puis saut) ------------------------------------------------------------------------

## Appelé quand le héros saute. Renvoie vrai si un coup de saut a été joué. La charge en cours se perd.
func on_jump(was_attacking: bool, window_open: bool, was_on_floor: bool) -> bool:
	if charging:
		cancel_charge()
		return false
	if not cfg.has("jump_cancel") or not was_on_floor or not (was_attacking or window_open):
		return false
	var c: Dictionary = cfg["jump_cancel"]
	# Combo de l'audit des héros 2026-12-05 (§3.2 n° 5) : saut pendant la récupération d'un finisher qui a touché
	if hero_id == "fantassin" and c.has("finisher_mult") and was_attacking and bool(player.call("_is_finisher")) \
			and bool(player.get("_swing_landed")) \
			and int((player.get("_attack_runner") as RefCounted).get("phase")) == AttackRunner.Phase.RECOVERY:
		_rising_slash(player.call("aim_forward"), c, float(c["finisher_mult"]))
		player.emit_signal("combo_cue", "finisher_rising")
		return true
	# Audit des héros 2026-12-05 : `window_only`, le coup de saut ne part que dans la fenêtre d'enchaînement, plus
	# pendant la récupération d'un coup qu'il effaçait (boucle saut, estoc plongeant, finisher à 74 DPS)
	if bool(c.get("window_only", false)) and (was_attacking or not window_open):
		return false
	var forward: Vector3 = player.call("aim_forward")   # vers le viseur (morceau 2 du viseur fixe)
	match hero_id:
		"fantassin":
			_rising_slash(forward, c)
		"breche":
			# Bond dans la direction voulue (vers l'avant de la caméra sans direction) ; un saut de repli reste un saut
			var wanted: Vector3 = player.get("_last_input_dir")
			var dir := wanted.normalized() if wanted.length() > 0.1 else forward
			if dir.dot(forward) < float(c.get("min_forward_dot", -0.2)):
				return false
			var leap := float(c.get("leap_speed", 11.0))
			player.velocity.x = dir.x * leap
			player.velocity.z = dir.z * leap
			player.emit_signal("special_attack", "leap")
			if BrecheFx.enabled(player) and BrecheFx.aaa():
				BrecheFx.leap(player.get_parent(), player.global_position)
		"severe":
			_ember_rise(c)
		_:
			return false
	return true


## Lame montante (Fantassin) : taille ascendante devant lui, saut plus haut.
func _rising_slash(forward: Vector3, c: Dictionary, damage_mult := 1.0) -> void:
	player.call("_cancel_attack")
	player.set("_attack_dir", forward)
	player.velocity.y *= float(c.get("jump_mult", 1.15))
	var origin: Vector3 = player.global_position
	var hits := 0
	HitQuery.direct(player)   # coup direct : rembobiné en Débordement en ligne (lot 10)
	for node: Node3D in HitQuery.wedge(player.get_world_3d(), origin, forward, float(player.call("melee_reach")),
			float(c.get("half_angle_deg", 60.0)), HitQuery.LAYER_ENEMY, [player]):
		if Combat.hit(node, float(c.get("damage", 14.0)) * damage_mult, origin, float(c.get("knockback", 6.0)),
				player.call("_hero_opts", {"tag": "lame_montante"})) > 0:
			player.call("_add_rust", node, 1)
			hits += 1
	player.call("_show_sword_arc")
	player.call("_pulse_sword", 3.0)
	Fx.streak(player.get_parent(), origin + forward * 0.8 + Vector3.UP * 0.3, origin + forward * 1.2 + Vector3.UP * 2.6,
		Color(0.25, 0.8, 1.0, 0.9), 0.08, 0.2)
	if hits > 0:
		Audio.play("hit", origin)
		player.call("_hit_stop", Feedback.ms("hit"))
	player.emit_signal("special_attack", "rising")


## Envol de braise (Sévère) : couronne de braise au sol sous elle, qui repousse.
func _ember_rise(c: Dictionary) -> void:
	var kit: RefCounted = player.get("_roster_kit")
	var center: Vector3 = kit.call("_floor_point", player.global_position) if kit else player.global_position
	var radius := float(c.get("radius", 2.6))
	HitQuery.direct(player)   # coup direct : rembobiné en Débordement en ligne (lot 10)
	for node: Node3D in HitQuery.disc(player.get_world_3d(), center, radius, HitQuery.LAYER_ENEMY, [player]):
		Combat.hit(node, float(c.get("damage", 10.0)), center, float(c.get("knockback", 10.0)),
			player.call("_hero_opts", {"tag": "envol_braise", "type": "feu", "area": true}))
	if SevereFx.enabled(player) and SevereFx.aaa():
		# Attaques AAA (2026-11-24) : plus d'anneau au sol, une petite éruption de flammes en volume
		SevereFx.eruption(player.get_parent(), center, radius, float(SevereFx.cfg().get("aaa", {}).get("ember_rise_strength", 0.6)))
	else:
		Fx.ground_hit(player.get_parent(), center, radius, Color(1.0, 0.45, 0.14, 0.95), 0.35)
		Fx.ground_hit(player.get_parent(), center, radius * 0.7, Color(1.0, 0.42, 0.12), 0.3)
	Audio.play("severe_braise", center)
	player.emit_signal("special_attack", "ember_rise")


# --- Finisher « pause » ----------------------------------------------------------------------------------------------

## Vrai si ce clic doit ouvrir le finisher « pause » : le 2e coup est fini, la fenêtre de combo normale s'est
## refermée (un rythme régulier garde le finisher normal) et le clic arrive avant `pause_max` ticks.
func pause_finisher_ready(step: int, combo_size: int, window_left: int) -> bool:
	if not cfg.has("pause_finisher") or player.is_attacking or step != combo_size - 2 or window_left > 0:
		return false
	var c: Dictionary = cfg["pause_finisher"]
	return is_pause_click(idle_ticks, int(c.get("pause_min", 12)), int(c.get("pause_max", 40)))


func pause_cfg() -> Dictionary:
	return cfg.get("pause_finisher", {})


## Talon à retardement (Demain-9) : l'écho du talon refrappe la même zone après un délai.
func schedule_heel_echo(origin: Vector3, dir: Vector3, reach: float, half_angle: float, damage: float, knockback: float) -> void:
	var c := pause_cfg()
	echoes.append({"ticks": int(c.get("echo_delay_ticks", 21)), "kind": "wedge", "from": origin, "dir": dir,
		"reach": reach, "half_angle": half_angle, "damage": damage * float(c.get("echo_damage_ratio", 0.7)),
		"full_damage": damage, "knockback": knockback, "tag": "talon_echo"})
	Fx.ground_hit(player.get_parent(), origin + dir * reach * 0.5, reach * 0.5, Color(accent, 0.45),
		float(c.get("echo_delay_ticks", 21)) / float(Engine.physics_ticks_per_second))


# --- Ruées : écho de l'Élan --------------------------------------------------------------------------------------------

## Fin d'une ruée du héros (`kind` : « dash », « charge ») de `from` à `to`.
func on_strike_end(kind: String, from: Vector3, to: Vector3, damage: float, knockback: float) -> void:
	if kind != "charge" or not _echo_on_strike_end:
		return
	_echo_on_strike_end = false
	var c := _charge_cfg()
	var tag := "elan_echo"
	# Élan inversé (audit des héros 2026-12-05, §3.2 n° 3) : ancre posée, l'écho part de l'ancre vers Demain-9
	var kit: RefCounted = player.get("_roster_kit")
	if cfg.has("reverse_elan") and kit != null and kit.has_method("anchor_point"):
		var anchor: Vector3 = kit.call("anchor_point")
		if anchor != Vector3.INF and anchor.distance_to(to) > 0.5:
			from = anchor
			tag = "elan_inverse"
			player.emit_signal("combo_cue", "reverse_elan")
	echoes.append({"ticks": int(c.get("echo_delay_ticks", 24)), "kind": "sweep", "from": from, "to": to,
		"radius": float(c.get("hit_radius", 1.2)), "damage": damage * float(c.get("echo_damage_ratio", 0.6)),
		"full_damage": damage, "knockback": knockback, "tag": tag})
	Fx.streak(player.get_parent(), from + Vector3.UP * 0.4, to + Vector3.UP * 0.4, Color(accent, 0.5), 0.1,
		float(c.get("echo_delay_ticks", 24)) / float(Engine.physics_ticks_per_second))


## Paradoxe (Demain-9, audit des héros 2026-12-05, §3.2 n° 1) : un retour de `from` à `to` qui passe dans la zone d'un
## écho en attente le fait partir tout de suite, à `ratio` × les dégâts du coup d'origine, et marque ses cibles.
func trigger_paradox(from: Vector3, to: Vector3, ratio: float) -> void:
	if echoes.is_empty():
		return
	var keep: Array[Dictionary] = []
	var fired: Array[Dictionary] = []
	var a := Vector2(from.x, from.z)
	var b := Vector2(to.x, to.z)
	for echo: Dictionary in echoes:
		var center: Vector3
		var radius: float
		if str(echo["kind"]) == "sweep":
			# zone de l'Élan : le segment de la ruée, épaissi de son rayon
			var p := Geometry2D.get_closest_points_between_segments(a, b,
				Vector2((echo["from"] as Vector3).x, (echo["from"] as Vector3).z), Vector2((echo["to"] as Vector3).x, (echo["to"] as Vector3).z))
			if p[0].distance_to(p[1]) <= float(echo["radius"]):
				fired.append(echo)
			else:
				keep.append(echo)
			continue
		center = (echo["from"] as Vector3) + (echo["dir"] as Vector3) * float(echo["reach"]) * 0.5
		radius = float(echo["reach"]) * 0.5
		var c2 := Vector2(center.x, center.z)
		if Geometry2D.get_closest_point_to_segment(c2, a, b).distance_to(c2) <= radius:
			fired.append(echo)
		else:
			keep.append(echo)
	echoes = keep
	for echo: Dictionary in fired:
		echo["damage"] = float(echo.get("full_damage", echo["damage"])) * ratio
		echo["tag"] = "paradoxe"
		echo["mark"] = true
		player.emit_signal("combo_cue", "paradox")
		_fire_echo(echo)


## Fait avancer les échos ; un écho arrivé à terme frappe sa zone (une touche par ennemi).
func tick_echoes() -> void:
	if echoes.is_empty():
		return
	var keep: Array[Dictionary] = []
	for echo: Dictionary in echoes:
		echo["ticks"] = int(echo["ticks"]) - 1
		if int(echo["ticks"]) > 0:
			keep.append(echo)
			continue
		_fire_echo(echo)
	echoes = keep


func _fire_echo(echo: Dictionary) -> void:
	var world: World3D = player.get_world_3d()
	var targets: Array[Node3D] = []
	var origin: Vector3 = echo["from"]
	if str(echo["kind"]) == "sweep":
		targets = HitQuery.sweep(world, origin + Vector3.UP * 0.9, (echo["to"] as Vector3) + Vector3.UP * 0.9,
			float(echo["radius"]), HitQuery.LAYER_ENEMY, [player])
		if DemainFx.enabled(player):
			DemainFx.step(player.get_parent(), player, origin, echo["to"] as Vector3)
		else:
			Fx.streak(player.get_parent(), origin + Vector3.UP * 0.9, (echo["to"] as Vector3) + Vector3.UP * 0.9, accent, 0.12, 0.2)
	else:
		targets = HitQuery.wedge(world, origin, echo["dir"], float(echo["reach"]), float(echo["half_angle"]),
			HitQuery.LAYER_ENEMY, [player])
		if DemainFx.enabled(player):
			DemainFx.echo(player.get_parent(), origin + (echo["dir"] as Vector3) * float(echo["reach"]) * 0.5, float(echo["reach"]) * 0.5)
		else:
			Fx.ground_hit(player.get_parent(), origin + (echo["dir"] as Vector3) * float(echo["reach"]) * 0.5,
				float(echo["reach"]) * 0.45, accent, 0.25)
	var hits := 0
	for node: Node3D in targets:
		if Combat.hit(node, float(echo["damage"]), origin, float(echo["knockback"]),
				player.call("_hero_opts", {"tag": str(echo["tag"])})) > 0:
			hits += 1
			if bool(echo.get("mark", false)) and player.get("_roster_kit") != null:
				(player.get("_roster_kit") as RefCounted).call("mark", node)
	Audio.play(str(player.call("_attack_sfx", "echo", "demain_echo")), origin)
	if hits > 0:
		player.call("_hit_stop", Feedback.ms("hit"))
	player.emit_signal("special_attack", "echo")


# --- Chute du rempart (Brèche) -----------------------------------------------------------------------------------------

## Faille en ligne devant Brèche à la réception de sa plongée : de `start_dist` (bord du cercle d'impact) jusqu'à
## `length` m plus loin. Les ennemis déjà touchés par le cercle (à moins de `start_dist`) sont épargnés.
func plunge_line(center: Vector3, dir: Vector3, start_dist: float, already_hit: Array = [], damage_mult := 1.0,
		tag := "faille_ligne") -> int:
	if not cfg.has("plunge_line"):
		return 0
	var c: Dictionary = cfg["plunge_line"]
	var flat := Vector3(dir.x, 0.0, dir.z).normalized()
	var length := float(c.get("length", 4.5))
	var hits := 0
	HitQuery.direct(player)   # coup direct : rembobiné en Débordement en ligne (lot 10)
	for node: Node3D in HitQuery.box(player.get_world_3d(), center, flat, start_dist + length, float(c.get("half_width", 1.2)),
			HitQuery.LAYER_ENEMY, [player]):
		var offset := node.global_position - center
		if already_hit.has(node) or Vector2(offset.x, offset.z).length() <= start_dist:
			continue
		if Combat.hit(node, float(c.get("damage", 26.0)) * damage_mult, center, float(c.get("knockback", 18.0)),
				player.call("_hero_opts", {"tag": tag, "area": true})) > 0:
			hits += 1
	# Présentation : la faille court du bord du cercle vers l'avant (lueur violette de la Faille)
	var violet := Color(0.62, 0.32, 1.0)
	if BrecheFx.enabled(player):
		BrecheFx.spike_line(player.get_parent(), center + flat * start_dist, flat, length, 0.25)
		return hits
	var steps := 4
	var kit: RefCounted = player.get("_roster_kit")
	for i in steps:
		var at := center + flat * (start_dist + length * (float(i) + 0.5) / float(steps))
		if kit:
			# même sol fendu que le cercle d'impact, en segments qui s'éteignent l'un après l'autre
			kit.call("_fault_visual", kit.call("_floor_point", at), length / float(steps) * 0.75, 0.26 + 0.06 * float(i), 0.68)
		else:
			Fx.ground_hit(player.get_parent(), at, 0.9, violet, 0.22 + 0.05 * float(i))
	Fx.streak(player.get_parent(), center + flat * start_dist + Vector3.UP * 0.05,
		center + flat * (start_dist + length) + Vector3.UP * 0.05, Color(violet, 0.9), 0.18, 0.35)
	return hits


# --- Piqué de Demain-9 -------------------------------------------------------------------------------------------------

func has_dive() -> bool:
	return cfg.has("dive")


func can_dive() -> bool:
	return has_dive() and not diving and dive_bounces < int(cfg["dive"].get("max_bounces", 3)) \
		and not player.is_on_floor()


func start_dive() -> void:
	player.call("_cancel_attack")
	player.call("_clear_combo_flags")
	diving = true
	dive_ticks = 0
	_dive_hit.clear()
	# Ancre plongeante (audit des héros 2026-12-05, §3.2 n° 2) : un Piqué lancé ancre posée la garde ouverte en l'air
	var kit: RefCounted = player.get("_roster_kit")
	if cfg.has("anchored_dive") and kit != null and float(kit.get("return_left")) > 0.0 and not bool(kit.get("anchor_held")):
		kit.set("anchor_held", true)
		_anchored_chain = true
		player.emit_signal("combo_cue", "anchored_dive")
	dive_dir = player.call("aim_forward")   # vers le viseur (morceau 2 du viseur fixe)
	player.set("_attack_dir", dive_dir)
	(player.get("body") as Node3D).rotation.y = atan2(-dive_dir.x, -dive_dir.z)
	player.emit_signal("special_attack", "dive")
	Audio.play(str(player.call("_attack_sfx", "dash", "demain_dash")), player.global_position)


## Un tick de piqué : vitesse imposée et balayage du trajet de ce tick. Rebondit à la première touche.
func tick_dive() -> void:
	if not diving:
		return
	var c: Dictionary = cfg["dive"]
	dive_ticks += 1
	player.velocity = dive_velocity(dive_dir, float(c.get("speed_h", 15.0)), float(c.get("speed_v", 15.0)))
	var from: Vector3 = player.global_position + Vector3.UP * 0.6
	var to := from + player.velocity / float(Engine.physics_ticks_per_second)
	var damage := dive_damage(float(c.get("damage", 18.0)), float(c.get("damage_per_bounce", 4.0)), dive_bounces)
	damage *= float(player.call("stat", "pique_damage_mult"))
	var hits := 0
	HitQuery.direct(player)   # coup direct : rembobiné en Débordement en ligne (lot 10)
	for node: Node3D in HitQuery.sweep(player.get_world_3d(), from, to, float(c.get("hit_radius", 0.9)),
			HitQuery.LAYER_ENEMY, [player]):
		var key := node.get_instance_id()
		if _dive_hit.has(key):
			continue
		_dive_hit[key] = true
		if Combat.hit(node, damage, player.global_position - dive_dir, float(c.get("knockback", 8.0)),
				player.call("_hero_opts", {"tag": "pique"})) > 0:
			hits += 1
	# Invité, héros prédit (E19) ou marionnette : les répliques n'ont pas de collision, le rebond suit le contact prédit
	if hits == 0 and (bool(player.get("predicted")) or bool(player.get("puppet"))) and bool(player.call("predicted_contact", from, to,
			float(c.get("hit_radius", 0.9)))):
		hits = 1
	if hits > 0:
		_bounce(c)
	elif dive_ticks >= int(c.get("max_ticks", 30)):
		diving = false


func _bounce(c: Dictionary) -> void:
	diving = false
	dive_bounces += 1
	var anchored: Dictionary = cfg.get("anchored_dive", {})
	if _anchored_chain and dive_bounces == int(anchored.get("bounce", 3)):
		player.call("cut_skill_cooldown", float(anchored.get("refund_s", 0.5)))
		player.emit_signal("combo_cue", "anchored_dive_refund")
	player.velocity = -dive_dir * float(c.get("bounce_back", 3.0)) + Vector3.UP * float(c.get("bounce_up", 8.5))
	# Rebond en l'air sur la cible : éclats de temps au point de contact, rien au sol (2026-11-25, plus d'anneau)
	if DemainFx.enabled(player):
		DemainFx.time_shards(player.get_parent(), player.global_position + dive_dir * 0.4 + Vector3.UP * 0.5, 8, 4.0, 0.22)
	else:
		Fx.ground_hit(player.get_parent(), player.global_position, 1.0, Color(accent, 0.9), 0.2)
	Audio.play(str(player.call("_attack_sfx", "plunge", "demain_coup")), player.global_position)
	player.call("_hit_stop", Feedback.ms("hit"))
	player.call("add_shake", 0.3)
	player.emit_signal("special_attack", "dive_bounce")


## Piqué arrivé au sol sans toucher : petite récupération (le piqué raté se paie).
func dive_land() -> void:
	if not diving:
		return
	diving = false
	var c: Dictionary = cfg["dive"]
	player.set("_plunge_recover", int(c.get("miss_recover_ticks", 10)))
	player.velocity.x = 0.0
	player.velocity.z = 0.0
	Fx.ground_hit(player.get_parent(), player.global_position, 1.2, Color(accent, 0.6), 0.2)
	player.emit_signal("special_attack", "dive_land")


## Au sol : les rebonds du piqué se rechargent.
func on_floor() -> void:
	dive_bounces = 0
	if _anchored_chain:
		_anchored_chain = false
		var kit: RefCounted = player.get("_roster_kit")
		if kit != null:
			kit.set("anchor_held", false)


## Tout s'arrête (dash, mort, réapparition) ; les échos déjà lancés continuent sauf `clear_echoes`.
func cancel(clear_echoes := false) -> void:
	cancel_charge()
	hold_ticks = 0
	diving = false
	_echo_on_strike_end = false
	if clear_echoes:
		echoes.clear()
