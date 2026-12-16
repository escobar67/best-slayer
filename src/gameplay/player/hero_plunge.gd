extends RefCounted
## Attaque sautée du héros (GDD Héros & compétences > Par héros) : plongée et réception (estoc plongeant du Fantassin,
## Chute du rempart et ancre de Brèche, Piqué de Demain-9), attaque aérienne de Sévère qui lévite (Frappe céleste).
## Sorti de `player.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24, partie 3) : l'état
## (`_plunging`, `_plunge_dir`, `_plunge_recover`, `_air_cast_left`…) reste sur le héros, lu et écrit ici par `_h`.
## Le héros garde le relais `_plunge_stab` (tests).
##
## Exemple (fait par le pas du héros) :
##   var plunge := HeroPlunge.new(hero)
##   plunge.start()   # en l'air : le héros plonge, `land()` frappe la zone à la réception

const Combat := preload("res://src/gameplay/combat/combat.gd")
const DemainFx := preload("res://src/vfx/demain_fx.gd")
const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")
const Fx := preload("res://src/core/fx.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")

## Le héros (`player.gd`) : son état est lu et écrit ici.
var _h: CharacterBody3D


func _init(host: CharacterBody3D = null) -> void:
	_h = host


## Départ de la plongée : suspension éventuelle (estoc du Fantassin), puis chute ; ancre de rempart de Brèche.
func start() -> void:
	_h._attack_part.cancel()
	_h._clear_combo_flags()
	_h._plunging = true
	_h._plunge_dir = _h.aim_forward()
	_h.velocity.x *= 0.3
	_h.velocity.z *= 0.3
	_h._plunge_windup = int(_h._plunge_cfg.get("windup_ticks", 0))
	# Ancre de rempart (Brèche) : plongée lancée juste après la convergence de la Rupture
	_h._plunge_anchor = _h._roster_kit.rupture_anchor() if _h.hero_id == "breche" else Vector3.INF
	if _h._plunge_windup > 0:
		_h.velocity = Vector3(0.0, float(_h._plunge_cfg.get("windup_rise", 0.0)), 0.0)
		_h.body.rotation.y = atan2(-_h._plunge_dir.x, -_h._plunge_dir.z)   # il fait face à l'endroit où la lame va se planter
	else:
		_h.velocity.y = -float(_h._plunge_cfg["fall_speed"])
		_h._squash(Vector3(0.8, 1.25, 0.8))
		if _h.hero_id == "fantassin" and FantassinFx.enabled(_h):
			FantassinFx.plunge_dive(_h, _h._plunge_dir)
	_h.special_attack.emit("plunge")


## Point où la lame du Fantassin se plante à la réception de l'estoc plongeant (`plunge > stab_offset` devant lui).
func tip() -> Vector3:
	return _h.global_position + _h._plunge_dir * float(_h._plunge_cfg.get("stab_offset", 0.0))


## Estoc plongeant du Fantassin (2026-11-24, GDD Héros & compétences > Par héros) : c'est la lame qui frappe. Les
## ennemis sous la pointe (`stab_radius` autour de `_plunge_tip`) prennent le coup d'estoc (`stab_damage`, coup direct,
## `stab_rust_marks` marques d’Emprise) ; les autres dans le rayon prennent l'onde de choc (`damage`, coup de zone).
## Un ennemi n'est touché qu'une fois. Renvoie les ennemis touchés.
func stab(radius: float) -> Array:
	var tip := tip()
	var knockback := float(_h._plunge_cfg["knockback"])
	var damage_mult: float = _h.stat("plunge_damage_mult")
	var touched: Array = []
	var devour: Dictionary = _h.hero.get("combos", {}).get("plunge_devour", {})
	HitQuery.direct(_h)   # coup direct : rembobiné en Débordement en ligne (lot 10)
	for node: Node3D in HitQuery.disc(_h.get_world_3d(), tip, float(_h._plunge_cfg["stab_radius"]), HitQuery.LAYER_ENEMY, [_h]):
		# Estoc dévorant (audit des héros 2026-12-05, §3.2 n° 2) : la pointe arrache l'Emprise d'une cible pleine comme
		# la lame (dégâts par marque et éclat), sans réduire la recharge de la lame
		var rip := 0.0
		if not devour.is_empty() and _h.rust_marks_on(node) >= int(devour.get("min_marks", 3)):
			rip = _h.rust_rip(node, false)
			if rip > 0.0:
				_h.combo_cue.emit("plunge_devour")
		if Combat.hit(node, float(_h._plunge_cfg.get("stab_damage", _h._plunge_cfg["damage"])) * damage_mult + rip, _h.global_position, knockback,
				_h._hero_opts({"tag": "estoc_devorant" if rip > 0.0 else "plunge"})) > 0:
			_h._add_rust(node, int(_h._plunge_cfg.get("stab_rust_marks", 1)))
			touched.append(node)
	HitQuery.direct(_h)   # coup direct : rembobiné en Débordement en ligne (lot 10)
	for node: Node3D in HitQuery.disc(_h.get_world_3d(), _h.global_position, radius, HitQuery.LAYER_ENEMY, [_h]):
		if node in touched:
			continue
		if Combat.hit(node, float(_h._plunge_cfg["damage"]) * damage_mult, _h.global_position, knockback, _h._hero_opts({"area": true, "tag": "plunge"})) > 0:
			touched.append(node)
	return touched


## Attaque aérienne d'un héros qui lévite : il reste suspendu, envoie ses outils au sol (onde de choc à
## `impact_tick`), puis redescend doucement. Une seule fois par envol.
func start_air_cast() -> void:
	var cfg: Dictionary = _h._levitation["air_cast"]
	_h._attack_part.cancel()
	_h._air_cast_used = true
	_h._air_cast_left = int(cfg["hover_ticks"])
	_h._air_cast_tick = 0
	_h.velocity = Vector3.ZERO
	_h.body.rotation.y = _h.aim_yaw
	_h._roster_kit.severe_air_cast_begin(float(cfg["impact_tick"]) / float(Engine.physics_ticks_per_second))
	_h.special_attack.emit("plunge")


## Un tick de l'attaque aérienne : impact au tick prévu, puis descente douce.
func process_air_cast() -> void:
	var cfg: Dictionary = _h._levitation["air_cast"]
	_h.velocity = Vector3.ZERO
	_h._air_cast_tick += 1
	_h._air_cast_left -= 1
	if _h._air_cast_tick == int(cfg["impact_tick"]):
		var hits: int = _h._roster_kit.severe_plunge()
		_h.add_shake(float(cfg.get("shake", 0.45)))
		if hits > 0:
			_h._hit_stop(Feedback.ms("heavy"))
		_h.plunge_landed.emit(hits)
	if _h._air_cast_left <= 0:
		_h.velocity.y = -float(cfg["descent_speed"])  # la descente repart en douceur


## Réception de la plongée : zone, estoc, faille de Brèche ; une touche ouvre le finisher du combo.
func land() -> void:
	_h._plunging = false
	_h._plunge_recover = int(_h._plunge_cfg["recover_ticks"])
	var radius := float(_h._plunge_cfg["radius"])
	var stab: bool = _h.hero_id == "fantassin" and float(_h._plunge_cfg.get("stab_radius", 0.0)) > 0.0
	var circle: Array = [] if _h.hero_id == "severe" else (stab(radius) if stab else \
		_h._damage_area_nodes(_h.global_position, radius, float(_h._plunge_cfg["damage"]), float(_h._plunge_cfg["knockback"]), "plunge"))
	var hits: int = _h._roster_kit.severe_plunge() if _h.hero_id == "severe" else circle.size()
	if _h.hero_id == "breche":
		_h._roster_kit.show_plunge(radius)
		# Chute du rempart : la faille court en ligne devant lui (un ennemi déjà pris dans le cercle est épargné)
		var anchor: Dictionary = _h.hero.get("combos", {}).get("rupture_anchor", {})
		if _h._plunge_anchor != Vector3.INF and Vector2(_h._plunge_anchor.x - _h.global_position.x, _h._plunge_anchor.z - _h.global_position.z).length() \
				<= float(anchor.get("max_distance", 2.5)):
			# Ancre de rempart : la faille repart du point de convergence, plus forte
			hits += int(_h._moves.plunge_line(_h._plunge_anchor, _h._plunge_dir, 0.0, circle, float(anchor.get("damage_mult", 2.0)), "ancre_rempart"))
			_h.combo_cue.emit("rupture_anchor")
		else:
			hits += int(_h._moves.plunge_line(_h.global_position, _h._plunge_dir, radius, circle))
		_h._plunge_anchor = Vector3.INF
	elif _h.hero_id == "fantassin" and FantassinFx.enabled(_h):
		FantassinFx.plunge_impact(_h.get_parent(), _h.global_position, radius, tip())
		_h._pulse_sword(4.2)
	elif _h.hero_id == "demain_9" and DemainFx.enabled(_h):
		DemainFx.dive_impact(_h.get_parent(), _h.global_position, radius)
	elif _h.hero_id != "severe":
		Fx.ground_hit(_h.get_parent(), _h.global_position, radius, Color(0.2, 1.0, 0.85, 0.9))
		_h._pulse_sword(4.2)
	_h.add_shake(0.6)
	if _h.hero_id != "severe":   # Sévère : son de la Frappe céleste déjà joué par `severe_plunge()`
		Audio.play(_h._attack_sfx("plunge", "finisher" if hits > 0 else "boss_slam"), _h.global_position)
	if hits > 0:
		# Une plongée réussie ouvre le dernier coup du combo après l'atterrissage.
		if _h.hero_id != "severe":
			_h._combo_step = _h.combo_damage.size() - 2
			_h._attack_runner.cancel(true)
			_h._attack_runner.combo_window_left = maxi(_h._attack_runner.combo_window_left, _h._plunge_recover + 14)
			_h._pending_combo_link = "plunge"
			_h.combo_cue.emit("plunge_followup")
		_h._hit_stop(Feedback.ms("heavy"))
	_h.velocity.x = 0.0
	_h.velocity.z = 0.0
	_h.plunge_landed.emit(hits)
