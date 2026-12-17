extends RefCounted
## Attaque de base du héros (GDD Combat F4, Contrôleur du héros F7) : appui d'attaque (combo, finisher « pause »,
## renvois vers la percée, l'attaque sautée ou le rattrapage), coups du combo au corps à corps (secteur balayé, orbes
## renvoyés, Finisher Explosif, Gant de Surcharge, légendaires de comportement), combo des remparts de Brèche,
## croissants de Sévère, coupe de retour, touches à distance (`ranged_attack_connected`) et curseur de visée du HUD.
## Sorti de `player.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24, partie 3) : l'état
## (`_combo_step`, `_attack_runner`, `_special_kind`, `_return_cut`…) reste sur le héros, lu et écrit ici par `_h` ;
## les dégâts restent décidés par l'autorité (`Combat.hit`). Le héros garde des relais (`_request_attack`,
## `_start_attack`, `_cancel_attack`, `_is_finisher`, `ranged_attack_connected`, `aim_preview`…).
##
## Exemple (fait par le pas du héros) :
##   var attack := HeroAttack.new(hero)
##   attack.request()   # clic d'attaque : coup du combo, percée, attaque sautée ou clic gardé

const AimAssistRules := preload("res://src/gameplay/player/aim_assist_rules.gd")
const AimRules := preload("res://src/gameplay/player/aim_rules.gd")
const AttackRunner := preload("res://src/gameplay/combat/attack_runner.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const DemainFx := preload("res://src/vfx/demain_fx.gd")
const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")
const Fx := preload("res://src/core/fx.gd")
const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const SevereFx := preload("res://src/vfx/severe_fx.gd")

## Le héros (`player.gd`) : son état est lu et écrit ici.
var _h: CharacterBody3D


func _init(host: CharacterBody3D = null) -> void:
	_h = host


## Appui d'attaque : Rupture chargée, rattrapage, percée, attaque sautée, clic gardé ou coup suivant du combo.
func request() -> void:
	# Rupture chargée (Brèche, audit des héros 2026-12-05, §3.2 n° 3) : un clic juste après une Poussée à pleine charge
	# lance la Rupture tout de suite, sans attendre la récupération de la Poussée
	if _h._rupture_ticks > 0 and not _h._dead and _h._stagger_ticks <= 0 and _h.is_on_floor() and not _h.is_attacking and not _h.is_dashing:
		_h._rupture_ticks = 0
		_h._plunge_recover = 0
		_h._combo_step = _h.combo_damage.size() - 2
		_h._attack_runner.combo_window_left = maxi(_h._attack_runner.combo_window_left, 1)
		start()
		_h.combo_cue.emit("charged_rupture")
		return
	if _h._dead or _h._stagger_ticks > 0 or _h._plunging or _h._plunge_recover > 0 or _h._breche_locked() or _h._severe_casting() or _h._demain_casting():
		return
	if _h._moves.charging or _h._moves.diving:
		return
	# Audit des héros 2026-12-05 : la garde (−75 % de dégâts subis) ne laisse plus frapper au combo ;
	# on en sort par le lancer (2e appui), le dash ou l'expiration
	if _h.is_guarding() and not _h.is_dashing:
		return
	if _h.hero_id == "breche" and _h.is_dashing:
		if not _h._ram_armed:
			_h._ram_armed = true
			_h.special_attack.emit("dash")
		return
	# Rattrapage en dash : le clic qui suit est le finisher (pendant le dash ou juste après), pas la percée
	if _h._dash_catch_ticks > 0 and _h.is_on_floor() and not _h.is_attacking:
		_h._dash_catch_ticks = 0
		if _h.is_dashing:
			_h._rush_part.end_dash()
		_h._ticks_since_dash = 999
		_h._combo_step = _h.combo_damage.size() - 2
		_h._attack_runner.combo_window_left = maxi(_h._attack_runner.combo_window_left, 1)
		_h._pause_ready = false
		start()
		return
	# Attaque en dash : pendant le dash, ou juste après (fenêtre courte) au sol
	if _h.is_dashing or (_h.hero_id != "breche" and _h._ticks_since_dash <= int(_h._dash_attack_cfg["window_ticks"]) and not _h.is_attacking):
		_h._rush_part.start_dash_attack()
		return
	# Attaque sautée : en l'air, le héros plonge et frappe la zone à l'atterrissage
	var airborne_ticks := 1 if _h.hero_id == "severe" and _h._jumped_since_floor else 4
	# En l'air : aussi depuis la récupération d'un coup (clic, saut, clic : Chute du rempart, Frappe céleste…)
	var attack_done: bool = not _h.is_attacking or (_h._special_kind == "" and _h._attack_runner.phase == AttackRunner.Phase.RECOVERY)
	if not _h.is_on_floor() and _h._ticks_since_floor >= airborne_ticks and attack_done:
		if _h.levitates():
			if not _h._air_cast_used:
				_h._plunge_part.start_air_cast()
		elif _h._moves.has_dive():
			if _h._moves.can_dive():
				_h._moves.start_dive()   # Demain-9 : Piqué (coup de pied en diagonale, rebond sur une touche)
		else:
			_h._plunge_part.start()
		return
	if _h.is_attacking:
		# Le clic est gardé en mémoire pour un enchaînement fluide, mais seulement dans la mémoire d'entrée (F7) avant
		# la fin d'un coup du combo : un clic au début d'un finisher ne déclenche plus un coup de plus (audit, point 6).
		# Les ruées (percée, coup chargé) le gardent sur toute leur durée (GDD, « Percée enchaînée »).
		if _h._special_kind != "" or _h._attack_runner.ticks_left() <= _h._input_buffer_ticks():
			_h._attack_buffered = true
		return
	start()


## Coup suivant du combo (ou finisher « pause »), vers le viseur ; Sévère lance le croissant prêt.
## Lacet de la frappe : la visée, aimantée vers un ennemi proche dans `aim > assist > melee_snap_deg` (option « Aide à la
## visée »). Seule la frappe tourne, jamais la caméra.
func melee_yaw() -> float:
	if not _h.is_inside_tree() or not bool(_h._setting_gameplay("aim_assist", true)):
		return _h.aim_yaw
	var cfg: Dictionary = (_h._aim_cfg() as Dictionary).get("assist", {})
	var cone := float(cfg.get("melee_snap_deg", 0.0))
	if cone <= 0.0:
		return _h.aim_yaw
	var points: Array = []
	for enemy: Node in _h.get_tree().get_nodes_in_group("enemy"):
		var e := enemy as Node3D
		if e != null and e.is_inside_tree() and e.get("is_dead") != true:
			points.append(e.global_position)
	return AimAssistRules.melee_snap_yaw(_h.global_position, _h.aim_yaw, points, cone, float(cfg.get("melee_snap_range_m", 4.5)))


func start() -> void:
	_h._attack_buffered = false
	if _h.hero_id == "severe":
		var crescent_step: int = _h._roster_kit.crescents.next_step()
		if crescent_step < 0:
			# Aucun croissant prêt (retour, séparation) : le clic reste en mémoire et part au retour d'un croissant
			# (`_process_attack` le relance à chaque tick ; un dash ou un étourdissement l'efface). Audit, point 6.
			_h._attack_buffered = true
			return
		_h._combo_step = crescent_step
	consume_return_cut()
	_h._combo_link = _h._pending_combo_link if _h._attack_runner.combo_window_left > 0 else ""
	_h._pending_combo_link = ""
	_h._variant = ""
	if _h.hero_id != "severe":
		if _h._pause_ready and _h._moves.pause_finisher_ready(_h._combo_step, _h.combo_damage.size(), _h._attack_runner.combo_window_left):
			# Clic, clic, pause, clic : finisher « pause » (Moulinet, Talon à retardement)
			_h._combo_step = _h.combo_damage.size() - 1
			_h._variant = "pause"
		elif _h._attack_runner.combo_window_left > 0:
			_h._combo_step = (_h._combo_step + 1) % _h.combo_damage.size()
		else:
			_h._combo_step = 0
	_h._attack_runner.close_combo()
	_h.is_attacking = true
	_h._combo_hit_live = true
	_h._pause_ready = false
	var finisher := is_finisher()
	_h._attack_runner.start(AttackRunner.scaled_phases(_h._finisher_phases if finisher else _h._attack_phases, _h.stat("attack_speed_mult")))
	# On frappe vers le viseur (centre de l'écran), en hauteur aussi (décision de Juan David du 2026-12-02)
	var strike_yaw := melee_yaw()
	_h._attack_dir = Vector3.FORWARD.rotated(Vector3.UP, strike_yaw)
	_h._aim_dir = AimRules.vector(strike_yaw, _h.aim_pitch)
	_h.body.rotation.y = strike_yaw
	if _h.hero_id == "severe":
		_h._roster_kit.crescents.reserve(float(_h._attack_runner.phases[0]) / float(Engine.physics_ticks_per_second))
	elif _h.hero_id != "breche":
		if _h.hero_id == "demain_9":
			_h.velocity += _h._attack_dir * (4.5 if finisher else 3.4)
		else:
			_h.velocity += _h._attack_dir * (5.0 if finisher else 2.5)
		_h._hit_fx.play_slash()
	_h._swing_hits.reset()
	_h._swing_cut_done = false
	_h._swing_landed = false
	Combat.events().attack_started.emit(_h, _h._combo_step)
	_h.attacked.emit(_h._combo_step)
	if _h._variant == "pause":
		_h.special_attack.emit("spin" if _h.hero_id == "fantassin" else "heel_echo")


## Durée d'un coup du combo à la vitesse d'attaque actuelle, en secondes.
func duration_now() -> float:
	return float(AttackRunner.scaled_phases(_h._attack_phases, _h.stat("attack_speed_mult")).reduce(func(acc, t): return acc + t, 0)) / 60.0


## Un tick du coup en cours : ticks actifs (touches, remparts, croissants), fin du coup et clic gardé.
func process(_delta: float) -> void:
	var ev: String = _h._attack_runner.step()
	if not _h.is_attacking:
		if _h._attack_buffered:
			start()
		return
	if ev == "active":
		if _h.hero_id == "breche":
			if _h._attack_runner.active_index == 1:
				fire_rempart_combo()
		elif _h.hero_id == "severe":
			if _h._attack_runner.active_index == 1:
				var thrown: bool = _h._roster_kit.crescents.cast(_h._combo_step, _h._aim_dir)
				# Attaques AAA (2026-11-24) : souffle du lancer et flamme au poing (le finisher a son propre son)
				if thrown and _h._combo_step < 2 and _h._attack_sfx("swing") != "":
					Audio.play(_h._attack_sfx("swing"), _h.global_position)
				if thrown and SevereFx.enabled(_h) and SevereFx.aaa():
					SevereFx.cast_flick(_h.get_parent(), _h.global_position + Vector3.UP * 1.25 + _h._attack_dir * 0.3, _h._attack_dir,
						_h._combo_step >= 2)
		else:
			if _h._attack_runner.active_index == 1:
				_h._show_sword_arc()
			deal_hits(_h._attack_runner.active_index, int(_h._attack_runner.phases[1]))
	elif ev == "done":
		_h.is_attacking = false
		_h._pause_ready = _h._special_kind == "" and _h._combo_hit_live and _h._combo_step == _h.combo_damage.size() - 2 and _h.is_on_floor()
		_h._special_kind = ""
		if is_finisher():
			_h._attack_runner.close_combo()
		if _h._attack_buffered:
			if _h.is_on_floor():
				start()
			else:
				_h._attack_buffered = false
				request()   # clic gardé pendant un coup puis saut : attaque sautée du héros


## Brèche : lance les remparts du coup en cours (Finisher Explosif au finisher).
func fire_rempart_combo() -> void:
	var hit := current_hit()
	_h._roster_kit.rempart_combo(_h._aim_dir, _h._combo_step, _h.attack_range, _h.hero["attack"], {
		"damage": hit[0], "knockback": hit[1], "tag": hit[2], "combo_link": _h._combo_link,
	})
	if is_finisher():
		trigger_ranged_finisher(_h.global_position + _h._attack_dir * 1.5)


## Objet « Finisher Explosif » d'un héros à distance : explosion au point `center`.
func trigger_ranged_finisher(center: Vector3) -> void:
	if _h.special_count("finisher_blast") > 0:
		var radius := ItemDB.special_param("finisher_blast", "radius", 3.5)
		var damage: float = ItemDB.special_param("finisher_blast", "damage", 22.0) * _h.special_count("finisher_blast")
		_h._damage_area(center, radius, damage, 8.0, "finisher_blast")
		Fx.ground_hit(_h.get_parent(), center, radius, Color(1.0, 0.55, 0.15, 0.9))


## Un tir du héros a touché `enemy` : marque d'Emprise, légendaires (`_item_fx.on_hits`), Gant de Surcharge.
func ranged_attack_connected(enemy: Node3D) -> void:
	_h._add_rust(enemy)
	_h._item_fx.on_hits(1, enemy.global_position)
	if _h.special_count("overcharge_chain") > 0:
		_h._hits_for_chain += 1
		if _h._hits_for_chain >= int(ItemDB.special_param("overcharge_chain", "hits_needed", 5.0)):
			_h._hits_for_chain = 0
			trigger_chain()


## Coupe le coup en cours (dash, étourdissement, réapparition) ; garde le combo s'il n'était pas fini.
func cancel() -> void:
	_h._variant = ""
	_h._strike_recover = 0
	_h._return_cut = false
	_h._return_cut_mult = 1.0
	_h._lunge_invuln_above = -1
	_h._pending_combo_link = ""
	_h._attack_runner.cancel(_h.is_attacking and not is_finisher() and _h._special_kind == "")
	_h.is_attacking = false
	_h._special_kind = ""
	_h._attack_buffered = false


## Vrai si le coup en cours est le dernier du combo (hors coup spécial).
func is_finisher() -> bool:
	return _h._special_kind == "" and _h._combo_step == _h.combo_damage.size() - 1


## [dégâts, recul, étiquette] du coup en cours
func current_hit() -> Array:
	if _h._special_kind == "dash":
		return [float(_h._dash_attack_cfg["damage"]) + return_cut_bonus(), float(_h._dash_attack_cfg["knockback"]), "dash_attack"]
	if _h._variant == "pause" and _h.hero_id == "fantassin":
		var spin: Dictionary = _h._moves.pause_cfg()
		return [_h.combo_damage[_h._combo_step] * float(spin.get("damage_mult", 0.85)) + return_cut_bonus(),
			float(spin.get("knockback", _h.combo_knockback[_h._combo_step])), "moulinet"]
	return [_h.combo_damage[_h._combo_step] + return_cut_bonus(), _h.combo_knockback[_h._combo_step], "finisher" if is_finisher() else "combo"]


## Au départ d'un coup : la coupe de retour est armée si la lame vient de revenir, puis consommée.
func consume_return_cut() -> void:
	_h._return_cut_mult = 1.0
	_h._return_cut = _h._return_cut_ticks > 0
	_h._return_cut_ticks = 0
	if _h._return_cut:
		_h.combo_cue.emit("return_cut_spent")


## Dégâts bonus de la coupe de retour armée (0 sinon).
func return_cut_bonus() -> float:
	return float(_h.hero.get("skill", {}).get("return_cut_bonus", 6.0)) * _h.stat("recall_cut_mult") * _h._return_cut_mult if _h._return_cut else 0.0


## Tick actif k sur n (GDD Combat F4) : secteur balayé de droite à gauche (inversé au coup 2) ;
## une cible très proche est touchée dès le premier tick ; une seule touche par cible et par coup (HitRegistry).
func deal_hits(k: int, n: int) -> void:
	var finisher := is_finisher()
	var hit_count := 0
	var hit_bodies: Array = []
	var any_crit := false
	var world := _h.get_world_3d()
	var hero_angle: float = _h.attack_half_angle_deg
	var hero_range: float = _h.attack_range
	match _h.hero_id:
		"fantassin":
			hero_range = _h.melee_reach()
		"demain_9":
			hero_angle = [24.0, 41.0, 61.0][_h._combo_step]
			hero_range *= 0.90 if _h._combo_step == 1 else 1.0
	var targets: Array = []
	if _h._variant == "pause" and _h.hero_id == "fantassin":
		# Moulinet : tour complet, tout ce qui est à portée autour de lui est touché au premier tick actif
		if k == 1:
			# Le tour complet porte plus loin que la lame (`radius_mult`) : c'est le coup qui dégage autour de lui
			var spin_range: float = hero_range * float(_h._moves.pause_cfg().get("radius_mult", 1.0))
			HitQuery.direct(_h)   # coup direct : rembobiné en Débordement en ligne (lot 10)
			targets = HitQuery.disc(world, _h.global_position, spin_range, HitQuery.LAYER_ENEMY, [_h])
			if FantassinFx.enabled(_h):
				FantassinFx.moulinet(_h.get_parent(), _h.global_position, _h._attack_dir, spin_range, _h.stat("sword_reach_mult"))
			else:
				Fx.ground_hit(_h.get_parent(), _h.global_position + Vector3.UP * 0.9, spin_range, Color(_h.SWORD_ENERGY, 0.85), 0.22)
	else:
		var sec: Vector2 = AttackRunner.sector(k, n, hero_angle, _h._combo_step == 1)
		var sec_dir: Vector3 = _h._attack_dir.rotated(Vector3.UP, -deg_to_rad((sec.x + sec.y) * 0.5))
		var sec_half := absf(sec.y - sec.x) * 0.5 + 2.0
		# Secteur incliné vers le viseur autour de la poitrine : viser le ciel ne touche plus les ennemis au sol éloignés
		HitQuery.direct(_h)   # coup direct : rembobiné en Débordement en ligne (lot 10)
		targets = HitQuery.wedge(world, _h.global_position, sec_dir, hero_range, sec_half, HitQuery.LAYER_ENEMY, [_h],
			2.6, -0.4, _h.aim_pitch, float(_h._aim_cfg().get("origin_height", 1.2)))
		if k == 1:
			HitQuery.direct(_h)   # coup direct : rembobiné en Débordement en ligne (lot 10)
			targets.append_array(HitQuery.disc(world, _h.global_position, 0.4, HitQuery.LAYER_ENEMY, [_h]))
	if _h._variant == "pause" and _h.hero_id == "demain_9" and k == 1:
		# Talon à retardement : l'écho du talon refrappe la même zone un peu plus tard
		_h._moves.schedule_heel_echo(_h.global_position, _h._attack_dir, hero_range, hero_angle, _h.combo_damage[_h._combo_step],
			_h.combo_knockback[_h._combo_step])
	for node: Node3D in targets:
		if not _h._swing_hits.try_register(node):
			continue
		var crit := Combat.roll_crit(_h.stat("crit_chance"))
		any_crit = any_crit or crit
		var cur := current_hit()
		var landed := Combat.hit(node, cur[0], _h.global_position, cur[1], _h._hero_opts({
			"is_crit": crit, "tag": cur[2], "combo_link": _h._combo_link, "recall_charged": _h._return_cut, "cadenced": true,
			"type": "feu" if _h.hero_id == "severe" else "physique",
		}))
		if landed <= 0:
			continue
		if _h._roster_kit:
			_h._roster_kit.on_melee_hit(node, finisher)
		var marks := int(_h._moves.pause_cfg().get("rust_marks", 1)) if _h._variant == "pause" and _h.hero_id == "fantassin" else 1
		_h._add_rust(node, marks + _h._recall_rust_extra())
		var eb := node.get_node_or_null("Body")
		if eb:
			hit_bodies.append(eb)
		hit_count += 1
	if hit_count > 0:
		_h._swing_landed = true
	if hit_count > 0 and not _h._swing_cut_done:
		# Augment « Mesure d'avance » (Demain-9) : une seule réduction par coup, quel que soit le nombre de cibles
		_h._swing_cut_done = true
		var cut: float = _h.stat("kick_cooldown_cut")
		var shortened := HeroKit.cooldown_after_cut(_h._skill_cooldown_left, cut,
			float(_h.hero.get("skill", {}).get("cooldown_cut_floor", 0.0)))
		if shortened < _h._skill_cooldown_left:
			_h._skill_cooldown_left = shortened
			_h.combo_cue.emit("tempo_cut")
			if _h.hero_id == "demain_9" and DemainFx.enabled(_h):
				DemainFx.time_shards(_h.get_parent(), _h.global_position + Vector3.UP * 1.2, 4, 3.0, 0.15)
			else:
				Fx.ground_hit(_h.get_parent(), _h.global_position + Vector3.UP * 0.1, 0.8, Color(Roster.COLORS.get(_h.hero_id, Color.WHITE), 0.7), 0.16)
	# Renvoyer les orbes ennemis d'un coup d'épée (zones de détection « orbe » : calque 8)
	var orb_count := 0
	for area in HitQuery.wedge(world, _h.global_position, _h._attack_dir, _h.melee_reach() + 0.5, minf(_h.attack_half_angle_deg + 15.0, 89.0), HitQuery.LAYER_PROJECTILE, [_h]):
		var orb := area.get_parent() as Node3D
		if orb != null and orb.is_in_group("enemy_projectile") and _h._swing_hits.try_register(orb):
			orb.call("reflect", _h._attack_dir, _h)
			Combat.events().projectile_reflected.emit(orb, _h)
			orb_count += 1
	# Objet « Finisher Explosif »
	var blast: int = _h.special_count("finisher_blast")
	if finisher and blast > 0 and k == 1:
		var center: Vector3 = _h.global_position + _h._attack_dir * 1.5
		var radius := ItemDB.special_param("finisher_blast", "radius", 3.5)
		hit_count += _h._damage_area(center, radius, ItemDB.special_param("finisher_blast", "damage", 22.0) * blast, 8.0, "finisher_blast")
		Fx.ground_hit(_h.get_parent(), center, radius, Color(1.0, 0.55, 0.15, 0.9))
		_h.add_shake(0.4)
	# Légendaires de comportement : onde tranchante, attaques catalysées (item_behaviors.gd)
	if hit_count > 0:
		var first := hit_bodies[0] as Node3D if not hit_bodies.is_empty() and is_instance_valid(hit_bodies[0]) else null
		_h._item_fx.on_hits(hit_count, first.global_position if first != null else _h.global_position + _h._attack_dir * 1.5)
	# Objet « Gant de Surcharge »
	if hit_count > 0 and _h.special_count("overcharge_chain") > 0:
		_h._hits_for_chain += hit_count
		if _h._hits_for_chain >= int(ItemDB.special_param("overcharge_chain", "hits_needed", 5.0)):
			_h._hits_for_chain = 0
			trigger_chain()
	if hit_count > 0:
		Audio.play(_h._attack_sfx("impact", str(Roster.HIT_SOUNDS.get(_h.hero_id, "finisher" if finisher else "hit"))), _h.global_position)
	if orb_count > 0:
		Audio.play("reflect", _h.global_position)
	if hit_count + orb_count > 0:
		# Paliers de force de frappe (2026-12-03) : finisher > critique > coup ; arrêt, secousse et kick lus dans
		# feedback.json (hitstop_ms, shake, shake > kick). Présentation locale seulement (ADR-0005).
		var tier := "finisher" if finisher else ("crit" if any_crit else "hit")
		_h._hit_stop(Feedback.ms(tier), hit_bodies)
		_h.add_shake(Feedback.trauma(tier))
		if hit_count > 0:
			_h.add_kick("light" if tier == "hit" else tier, _h._attack_dir)


## Curseur de visée du HUD (2026-12-02), lecture seule : direction du prochain coup (celle de la caméra, comme
## `_start_attack`), portée, point de convergence des remparts, prochain coup du combo (`step`, −1 quand Sévère n'a
## aucun croissant prêt) et s'il s'agit du finisher. Aucun effet sur la simulation.
func aim_preview() -> Dictionary:
	var n: int = _h.combo_damage.size()
	var cs: int = _h._combo_as_host()   # héros prédit : le combo tel que l'hôte le compte (il fait foi)
	var step := 0
	if _h._pause_ready and _h._moves != null and _h._moves.pause_finisher_ready(cs, n, _h._attack_runner.combo_window_left):
		step = n - 1   # clic, clic, pause : le prochain clic ouvre le finisher « pause » (comme `_start_attack`)
	elif n > 0 and cs >= 0 and (_h.is_attacking or _h._attack_runner.combo_window_left > 0):
		step = (cs + 1) % n
	var reach: float = _h.melee_reach()
	var convergence := 0.0
	if _h.hero_id == "severe" and _h._roster_kit != null and _h._roster_kit.crescents != null:
		step = _h._roster_kit.crescents.next_step()
	elif _h.hero_id == "breche":
		reach = _h.attack_range * _h.stat("rempart_range_mult")
		convergence = float(_h.hero.get("attack", {}).get("convergence", 0.0)) * _h.stat("rempart_range_mult")
	return {"dir": _h.aim_forward(), "reach": reach, "convergence": convergence,
		"step": step, "finisher": n > 0 and step == n - 1, "dead": _h._dead}


## Objet « Gant de Surcharge » : éclair en chaîne vers les ennemis les plus proches.
func trigger_chain() -> void:
	var stacks: int = _h.special_count("overcharge_chain")
	var max_range := ItemDB.special_param("overcharge_chain", "range", 9.0)
	var targets_count := int(ItemDB.special_param("overcharge_chain", "targets_base", 2.0)) + stacks
	var base := ItemDB.special_param("overcharge_chain", "damage", 15.0)
	var candidates: Array = HitQuery.disc(_h.get_world_3d(), _h.global_position, max_range, HitQuery.LAYER_ENEMY, [_h])
	candidates.sort_custom(func(a: Node3D, b: Node3D) -> bool:
		return a.global_position.distance_squared_to(_h.global_position) < b.global_position.distance_squared_to(_h.global_position))
	var from := _h.global_position + Vector3(0.0, 1.2, 0.0)
	for i in mini(targets_count, candidates.size()):
		var enemy := candidates[i] as Node3D
		var to := enemy.global_position + Vector3(0.0, 0.9, 0.0)
		Fx.beam(_h.get_parent(), from, to, Color(0.55, 0.85, 1.0))
		Combat.hit(enemy, base, _h.global_position, 2.0, _h._hero_opts({"type": "foudre", "tag": "chain"}))
		from = to
