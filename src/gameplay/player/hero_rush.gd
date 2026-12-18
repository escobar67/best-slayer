extends RefCounted
## Ruées du héros (GDD Contrôleur du héros, règle 3 et F4 ; Combat, « Percée enchaînée ») : départ, pas et fin du dash
## (effets par héros, Bélier de Brèche, Dague Phase, rattrapage de la lame), attaque en dash (« percée ») et ruées en
## ligne (Estoc chargé, Élan) : balayage entre deux ticks, une touche par ennemi, récupération et enchaînements.
## Partie 4 : plancher de recharge (`cooldown_min`, `floor_left`) et verrous du dash (`dash_ready`, `runner_locked`).
## Sorti de `player.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24, partie 3) : l'état
## (`is_dashing`, `_dash_direction`, `_strike_cfg`, `_strike_ticks_left`…) reste sur le héros, lu et écrit ici par
## `_h` ; les dégâts restent décidés par l'autorité (`Combat.hit`) ; les légendaires (`_item_fx`) gardent leurs appels
## (`on_dash_end` en fin de dash, `on_hits` sur la percée). Le héros garde des relais (`_start_dash`, `start_lunge`,
## `_start_dash_attack`, `_try_dash_catch`, `_process_dash_strike`).
##
## Exemple (fait par le pas du héros) :
##   var rush := HeroRush.new(hero)
##   rush.start_dash(input_dir)   # puis `process_dash` à chaque tick jusqu'à `end_dash`

const BrecheFx := preload("res://src/vfx/breche_fx.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const DemainFx := preload("res://src/vfx/demain_fx.gd")
const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")
const Fx := preload("res://src/core/fx.gd")
const GameData := preload("res://src/core/game_data.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const ImpactSparks := preload("res://src/vfx/impact_sparks.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const SevereFx := preload("res://src/vfx/severe_fx.gd")

## Le héros (`player.gd`) : son état est lu et écrit ici.
var _h: CharacterBody3D


func _init(host: CharacterBody3D = null) -> void:
	_h = host


## Départ du dash : direction, effets du héros, Bélier de Brèche, recharge, point de départ (`_dash_from`), Dague Phase.
func start_dash(input_dir: Vector3) -> void:
	_h._moves.cancel()
	_h._clear_combo_flags()
	_h._dash_direction = input_dir if input_dir.length() > 0.1 else -_h.body.global_basis.z
	_h._dash_direction.y = 0.0
	_h._dash_direction = _h._dash_direction.normalized()
	_h.is_dashing = true
	_h._read_this_dash = false
	_h._pvp_fx.on_dash_start()   # Sabots de foudre (objet PvP) : distance ×2 si chargé
	Audio.play("severe_glisse" if _h.levitates() else _h._attack_sfx("dash", "dash"), _h.global_position)
	if _h.hero_id == "severe" and SevereFx.enabled(_h):
		SevereFx.dash(_h.get_parent(), _h.global_position, _h._dash_direction, _h)
	elif _h.hero_id == "demain_9" and DemainFx.enabled(_h):
		DemainFx.dash(_h.get_parent(), _h, _h.global_position, _h._dash_direction)
	elif _h.hero_id == "breche" and BrecheFx.enabled(_h):
		if BrecheFx.aaa():
			BrecheFx.ram_start(_h.get_parent(), _h, _h.global_position, _h._dash_direction)
		else:
			BrecheFx.rift(_h.get_parent(), _h.global_position, 2.0, 0.9, 0.35)
			BrecheFx.float_chips(_h.get_parent(), _h.global_position, 5, 0.6, 0.6)
	elif _h.hero_id != "fantassin":
		Fx.ground_hit(_h.get_parent(), _h.global_position, 1.4 if _h.hero_id == "breche" else 0.65, Color(Roster.COLORS[_h.hero_id], 0.8))
		ImpactSparks.spawn(_h.get_parent(), _h.global_position + Vector3(0.0, 0.4, 0.0), -_h._dash_direction, Roster.COLORS[_h.hero_id], 7, 6.0, 0.3)
	elif FantassinFx.enabled(_h):
		FantassinFx.dash_start(_h.get_parent(), _h.global_position, _h._dash_direction)
	_h._plunging = false
	_h._dash_ticks_left = _h.dash_ticks
	if _h.hero_id == "breche":
		_h._ram_armed = false
		_h._roster_kit.begin_ram()
		# Bélier blindé (audit des héros 2026-12-05, §3.2 n° 2) : la garde est consommée, son stock arme l'onde d'arrivée
		_h._ram_stock = _h._roster_kit.take_guard_for_ram()
		if _h._ram_stock > 0.0:
			_h._ram_armed = true
			_h.combo_cue.emit("armored_ram")
		_h.velocity = _h._dash_direction * _h.dash_speed * _h.stat("dash_speed_mult")
	if not _h.is_on_floor():
		_h._air_dash_used = true
	_h._dash_cooldown_left = _h._dash_cooldown_total()
	_h._dash_age_ticks = 0
	_h._dash_from = _h.global_position
	_h._squash(Vector3(1.25, 0.8, 1.25))
	# Objet « Dague Phase » : écho qui frappe au point de départ
	var echo: int = _h.special_count("dash_echo")
	if echo > 0:
		var radius := ItemDB.special_param("dash_echo", "radius", 2.8)
		_h._damage_area(_h.global_position, radius, ItemDB.special_param("dash_echo", "damage", 10.0) * echo, 4.0, "dash_echo")
		Fx.ground_hit(_h.get_parent(), _h.global_position, radius, Color(0.6, 0.8, 1.0, 0.9))
	_h.dashed.emit(_h._dash_direction)


## Un tick de dash (sauf Brèche, avancé par `finish_ram_tick`) ; rattrapage de la lame du Fantassin.
func process_dash(_delta: float) -> void:
	_h.velocity = _h._dash_direction * _h.dash_speed * _h.stat("dash_speed_mult")
	if _h.hero_id == "breche":
		return
	if _h.hero_id == "fantassin":
		try_dash_catch()
	_h._dash_ticks_left -= 1
	if _h._dash_ticks_left <= 0:
		end_dash()


## Rattrapage en dash (audit des héros 2026-12-05, §3.2 n° 1 ; `combos > dash_catch`) : un dash qui passe à moins de
## `radius` m de la lame principale en vol la rattrape (remise de recharge du rattrapage) et ouvre le finisher.
func try_dash_catch() -> void:
	var c: Dictionary = _h.hero.get("combos", {}).get("dash_catch", {})
	if c.is_empty() or _h._boomerangs.is_empty() or not is_instance_valid(_h._boomerangs[0]):
		return
	var blade: Node3D = _h._boomerangs[0]
	var chest := _h.global_position + Vector3(0.0, 1.1, 0.0)
	# `min_flight_s` : une lame qui vient de partir ne compte pas (lancer puis dash collé = rattrapage gratuit)
	if float(blade.get("flight_time")) < float(c.get("min_flight_s", 0.0)) \
			or blade.global_position.distance_to(chest) > float(c.get("radius", 1.2)) or not bool(blade.call("catch_now")):
		return
	_h._dash_catch_ticks = int(c.get("finisher_ticks", 24))
	_h._combo_step = _h.combo_damage.size() - 2
	_h._pulse_sword(3.5)
	_h.combo_cue.emit("dash_catch")
	_h.special_attack.emit("dash_catch")


## Brèche : segment du Bélier depuis `start`, fin au mur ou au dernier tick, onde d'arrivée si armée.
func finish_ram_tick(start: Vector3) -> void:
	_h._roster_kit.ram_segment(start, _h.global_position, _h._ram_cfg)
	_h._dash_ticks_left -= 1
	if _h._dash_ticks_left > 0 and not _h.is_on_wall():
		return
	end_dash()
	if _h._ram_armed:
		_h._ram_armed = false
		_h._plunge_recover = int(_h._dash_attack_cfg["recover_ticks"])
		# Audit des héros 2026-12-05 : avec l'onde, la recharge court depuis la fin de sa récupération
		# (boucle Bélier + onde invulnérable toutes les secondes, environ 80 DPS)
		if bool(_h._dash_attack_cfg.get("cooldown_after_recover", false)):
			_h._dash_cooldown_left = _h._dash_cooldown_total() + float(_h._plunge_recover) / _h.TICKS_PER_SECOND
		_h.velocity.x = 0.0
		_h.velocity.z = 0.0
		_h.special_attack.emit("ram_impact")
		_h._roster_kit.ram_burst(_h._dash_attack_cfg, _h._ram_stock)
		_h._ram_stock = 0.0


## Fin du dash : légendaires de fin de dash (`_item_fx.on_dash_end`), élan de course gardé.
func end_dash() -> void:
	_h.is_dashing = false
	_h._item_fx.on_dash_end(_h._dash_from, _h.global_position)   # Pas de foudre (dash_through)
	_h._pvp_fx.on_dash_end(_h._dash_from, _h.global_position)   # Pas du fossoyeur (objet PvP)
	_h._ticks_since_dash = 0
	_h.velocity.x = _h._dash_direction.x * _h.move_speed * _h.stat("move_speed_mult")
	_h.velocity.z = _h._dash_direction.z * _h.move_speed * _h.stat("move_speed_mult")


## Attaque en dash = « percée » : le héros fonce à pleine vitesse sur une courte distance, invulnérable,
## et frappe chaque ennemi traversé (une fois chacun). Petite récupération à la fin : c'est un engagement.
func start_dash_attack() -> void:
	var dir: Vector3 = _h._dash_direction if (_h.is_dashing or _h._ticks_since_dash < 999) and _h._dash_direction.length() > 0.1 \
			else _h.aim_forward()
	_h.break_spawn_guard()   # l'attaque en dash est une attaque (P-Réapparition, PvP)
	_h.is_dashing = false
	_h._ticks_since_dash = 999   # une seule attaque en dash par dash
	_h._attack_part.consume_return_cut()
	var cfg: Dictionary = _h._dash_attack_cfg.duplicate()
	cfg["tag"] = "dash_attack"
	start_lunge(dir, cfg, "dash")
	Audio.play("severe_glisse" if _h.levitates() else _h._attack_sfx("dash", "dash"), _h.global_position)
	_h.special_attack.emit("dash")


## Ruée en ligne (attaque en dash, Estoc chargé, Élan) : le héros fonce dans `dir` pendant `strike_ticks` ticks à
## `strike_speed` m/s et frappe une fois chaque ennemi traversé. `cfg` : damage, knockback, strike_ticks,
## strike_speed, hit_radius, recover_ticks, tag, rust_marks (marques d’Emprise par touche, 1 par défaut).
func start_lunge(dir: Vector3, cfg: Dictionary, kind: String) -> void:
	_h._clear_combo_flags()
	_h._attack_buffered = false
	_h._special_kind = kind
	_h._strike_cfg = cfg
	_h._strike_from = _h.global_position
	_h._seal_carried = false
	_h._dash_strike_connected = false
	_h._pending_combo_link = ""
	_h._combo_step = -1
	_h._attack_runner.close_combo()
	_h.is_attacking = true
	_h._attack_dir = Vector3(dir.x, 0.0, dir.z).normalized()
	_h.body.rotation.y = atan2(-_h._attack_dir.x, -_h._attack_dir.z)
	_h._strike_ticks_left = int(cfg.get("strike_ticks", 10))
	# Estoc chargé armé : les n premiers ticks de cette ruée sont invulnérables
	_h._lunge_invuln_above = _h._strike_ticks_left - _h._lunge_invuln_pending if _h._lunge_invuln_pending > 0 else -1
	_h._lunge_invuln_pending = 0
	_h._strike_recover = 0
	_h._swing_hits.reset()
	_h._show_sword_arc()
	if not _h.levitates():
		_h._squash(Vector3(1.3, 0.8, 1.3))
	Combat.events().attack_started.emit(_h, -1)


## Un tick de ruée : balayage entre deux ticks, une touche par ennemi, légendaires (`_item_fx.on_hits`), récupération.
func process_strike() -> void:
	_h._strike_ticks_left -= 1
	var speed := float(_h._strike_cfg.get("strike_speed", 26.0))
	_h.velocity.x = _h._attack_dir.x * speed
	_h.velocity.z = _h._attack_dir.z * speed
	_h.velocity.y = 0.0 if not _h.is_on_floor() else _h.velocity.y   # la percée ne tombe pas
	# Balayage entre la position actuelle et la suivante : rien ne passe entre deux ticks
	var from := _h.global_position + Vector3(0.0, 0.9, 0.0)
	var to := from + _h.velocity / float(Engine.physics_ticks_per_second)
	var hit_count := 0
	var hit_bodies: Array = []
	var any_crit := false
	var damage: float = float(_h._strike_cfg["damage"]) + _h._attack_part.return_cut_bonus()
	# Sceau porté (Sévère, audit des héros 2026-12-05, §3.2 n° 1) : la Comète entraîne le Sceau qu'elle traverse
	if _h.hero_id == "severe" and _h._special_kind == "dash" and not _h._seal_carried and _h._roster_kit:
		_h._seal_carried = _h._roster_kit.carry_seal(from, to, _h._attack_dir)
	HitQuery.direct(_h)   # coup direct : rembobiné en Débordement en ligne (lot 10)
	for node in HitQuery.sweep(_h.get_world_3d(), from, to, float(_h._strike_cfg.get("hit_radius", 1.3)), HitQuery.LAYER_ENEMY, [_h]):
		if not _h._swing_hits.try_register(node):
			continue
		var crit := Combat.roll_crit(_h.stat("crit_chance"))
		any_crit = any_crit or crit
		var landed := Combat.hit(node, damage, _h.global_position - _h._attack_dir,
				float(_h._strike_cfg["knockback"]),
				_h._hero_opts({"is_crit": crit, "tag": str(_h._strike_cfg.get("tag", "dash_attack")), "recall_charged": _h._return_cut}))
		if landed <= 0:
			continue
		if _h._roster_kit and _h._special_kind == "dash":
			_h._roster_kit.on_dash_hit(node)
		_h._add_rust(node, int(_h._strike_cfg.get("rust_marks", 1)) + _h._recall_rust_extra())
		var eb := node.get_node_or_null("Body")
		if eb:
			hit_bodies.append(eb)
		hit_count += 1
	if hit_count == 0 and (_h.predicted or _h.puppet) and not _h._dash_strike_connected and _h.predicted_contact(from, to, float(_h._strike_cfg.get("hit_radius", 1.3))):
		_h._dash_strike_connected = true   # invité : contact prédit (récupération de la percée de Demain-9), l'hôte décide du coup
	if hit_count > 0:
		_h._dash_strike_connected = true
		_h._item_fx.on_hits(hit_count, _h.global_position + _h._attack_dir * 1.2)
		# Revue AAA (2026-11-25) : le son de touche du héros (avant : « hit » commun) ; l'attaque en dash et le coup
		# chargé sont des coups lourds (arrêt « heavy », secousse de finisher), comme le dit `feedback.json > heavy_tags`
		Audio.play(_h._attack_sfx("impact", "hit"), _h.global_position)
		# Paliers (2026-12-03) : critique > coup spécial lourd > coup pour l'arrêt ; secousse de finisher pour le spécial
		var special: bool = _h._special_kind in ["dash", "charge"]
		var stop_kind := "crit" if any_crit else ("heavy" if special else "hit")
		_h._hit_stop(Feedback.ms(stop_kind), hit_bodies)
		_h.add_shake(Feedback.trauma("finisher" if special else stop_kind))
		_h.add_kick("finisher" if special else ("crit" if any_crit else "light"), _h._attack_dir)
	if _h._strike_ticks_left <= 0:
		_h._strike_recover = int(_h._strike_cfg.get("recover_ticks", 8))
		if _h.hero_id == "demain_9" and not _h._dash_strike_connected and _h._special_kind == "dash":
			_h._strike_recover = int(_h._dash_attack_cfg["miss_recover_ticks"])
		_h._moves.on_strike_end(_h._special_kind, _h._strike_from, _h.global_position, damage, float(_h._strike_cfg["knockback"]))
		_h.velocity.x = _h._attack_dir.x * _h.move_speed * 0.5
		_h.velocity.z = _h._attack_dir.z * _h.move_speed * 0.5


## Récupération de la ruée : à la fin, enchaînement ouvert si elle a touché et clic gardé relancé.
func process_strike_recover() -> void:
	if _h._strike_recover <= 0:
		return
	_h._strike_recover -= 1
	if _h._strike_recover <= 0 and (_h._special_kind == "dash" or _h._special_kind == "charge"):
		var kind: String = _h._special_kind
		_h.is_attacking = false
		_h._special_kind = ""
		_h._return_cut = false
		if _h._dash_strike_connected and kind == "dash":
			_h._combo_step = 0
			_h._attack_runner.cancel(true)
			_h._pending_combo_link = "dash"
			_h.combo_cue.emit("dash_followup")
		elif _h._dash_strike_connected:
			# Coup chargé qui touche : le clic suivant est le finisher
			_h._combo_step = _h.combo_damage.size() - 2
			_h._attack_runner.cancel(true)
			_h._pending_combo_link = "charge"
			_h.combo_cue.emit("charge_followup")
		if _h._attack_buffered:
			_h._attack_buffered = false
			_h._attack_part.start()


## Plancher absolu de la recharge du dash : durée du dash + `hero_controller.json > dash > cooldown_min_extra_seconds`
## (décision de Juan David du 2026-11-21 : pas de dash enchaîné qui rend invulnérable presque tout le temps).
## Exemple : Demain-9 (dash de 10 ticks) → 10 / 60 + 0,25 = 0,417 s, même avec la réduction maximale.
func cooldown_min() -> float:
	var dash_cfg: Dictionary = GameData.get_domain("hero_controller").get("dash", {})
	return float(_h.dash_ticks) / float(Engine.physics_ticks_per_second) \
		+ float(dash_cfg.get("cooldown_min_extra_seconds", 0.25))


## Part du plancher de F4 qui reste à courir : le dash n'est jamais prêt avant `dash_cooldown_min()` après son début.
## Exemple : Fantassin (dash de 9 ticks), kill au tick du départ → 0,4 s ; 30 ticks plus tard → 0,4 − 0,5 → 0.
func floor_left() -> float:
	return maxf(cooldown_min() - float(_h._dash_age_ticks) / _h.TICKS_PER_SECOND, 0.0)


## Vrai si un dash peut partir maintenant (recharge finie, pas étourdi, dash aérien libre, pas de verrou de héros).
func dash_ready() -> bool:
	return _h._dash_cd_ticks <= 0 and _h._stagger_ticks <= 0 and (_h.is_on_floor() or not _h._air_dash_used) \
			and not _h._breche_locked() and not runner_locked() and not _h._severe_casting()


## Demain-9 : vrai pendant son ultime ou la récupération d'une percée ratée (pas de dash).
func runner_locked() -> bool:
	return _h.hero_id == "demain_9" and (_h._demain_casting() or (_h._strike_recover > 0 and not _h._dash_strike_connected))
