extends RefCounted
## Compétences du roster. Les déplacements passent par la collision du héros.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const SevereCrescents := preload("res://src/gameplay/player/severe_crescents.gd")
const SevereFx := preload("res://src/vfx/severe_fx.gd")
const BrecheFx := preload("res://src/vfx/breche_fx.gd")
const DemainFx := preload("res://src/vfx/demain_fx.gd")
const Fx := preload("res://src/core/fx.gd")
const GroundScars := preload("res://src/vfx/ground_scars.gd")
const FAULT_SHADER := preload("res://assets/shaders/breche_fault_wave.gdshader")
const OUTBOUND := 0.16
const VOLLEY_TIME := 0.44
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")
const KitBolts := preload("res://src/gameplay/player/kit_bolts.gd")
const GUARD_ARMOR_SOURCE := "kit:blindage_reactif"
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")

var player: CharacterBody3D
var id: String
var skill_data: Dictionary
var ultimate_data: Dictionary
var accent: Color
var guard_left := 0.0
var stored_impact := 0.0
var _volleys: Array[Dictionary] = []
var _waves: Array[Dictionary] = []
var _dash_hits: Dictionary = {}
var return_left := 0.0
var _anchor := Vector3.ZERO
var _anchor_fx: MeshInstance3D
var _zone := Vector3.ZERO
var _zone_fx: MeshInstance3D
var _zone_left := 0
## Pulsations du Sceau posé (pour compter celles déjà tombées à la détonation)
var _zone_total := 0
var _pulse_in := 0.0
var _marks: Dictionary = {}
var _clock := 0.0
## Passif « Braise royale » (Sévère, audit des héros 2026-12-05) : braises posées par ennemi,
## identifiant d'instance → [nombre, instant d'expiration sur `_clock`]
var _braises := {}
var _mark_sweep_in := 1.0
var _ultimate_targets: Array[WeakRef] = []
var _ultimate_origin := Vector3.ZERO
var _ultimate_return := false
var _step_in := 0.0
var _echoes: Array[Vector3] = []
var _echo_left := 0.0
var _echo_damage := 0.0
var _zero_point_echoes := 0
## Légendaire « Point zéro » : dégâts nominaux des appuis et des échos de l'ultime, dont une part est rejouée à la fin
var _zero_point_pool := 0.0
var _runner_passive: Dictionary
var _heal_reserve := 0.0
var _severe_attack: Dictionary
## Sol roussi du Sceau de braise (rendu « Peint », effets refaits le 2026-11-22)
var _seal_scorch: MeshInstance3D
## Mur de garde de Brèche (rendu « Peint », effets refaits le 2026-11-22)
var _guard_wall: MeshInstance3D
## Ancrage de l'Aller-retour de Demain-9 (rendu « Peint »)
var _anchor_shards: Node3D
var crescents: SevereCrescents
## Projectiles ajoutés par les augments de Sévère (flammèches du sceau, tessons du finisher).
var bolts := KitBolts.new()
## Armure gagnée en garde pendant la partie (augment « Blindage réactif » de Brèche).
var guard_armor := 0.0
var _unique_guard_burst_used := false
var _crown_echo_in := -1.0
var _crown_echo_dir := Vector3.FORWARD
var _crown_scale := 1.0
## Vrai pendant la seconde vague de « Double couronne » : ses touches posent des braises (`ultimate.echo_braises`)
var _crown_echo_wave := false
var _crown_pyres: Array[Dictionary] = []
var _pyres_remaining := 0
var _citadel_pending: Dictionary = {}
## Instant (horloge du kit) où Brèche a posé sa garde : fenêtre de l'augment « Parade parfaite ».
var _guard_posed_at := -100.0
## Instant à partir duquel « Temps rendu » peut de nouveau remplir la réserve de Temps volé.
var _reserve_ready_at := 0.0
## Combos de Brèche (audit des héros 2026-12-05, §3.2) : fin de la fenêtre de Riposte de faille (horloge du kit)
var _riposte_until := -100.0
## Ancre de rempart : instant et point de la dernière convergence de la Rupture
var last_convergence_at := -100.0
var last_convergence_point := Vector3.ZERO
## Ancre plongeante (Demain-9) : le temps de l'ancre est suspendu tant qu'un Piqué lancé ancre posée n'a pas atterri
var anchor_held := false
## Talon suspendu (Demain-9) : instant (horloge du kit) à partir duquel la remise de dash peut revenir
var _heel_ready_at := 0.0
## Bastion relevé : murs debout ({center, dir, visual}) et temps restant
var _bastion_walls: Array[Dictionary] = []
var _bastion_left := 0.0


func _init(owner: CharacterBody3D, hero_id: String, data: Dictionary) -> void:
	player = owner
	id = hero_id
	skill_data = data.get("skill", {})
	ultimate_data = data.get("ultimate", {})
	accent = Roster.COLORS[id]
	_runner_passive = data.get("passive", {})
	_heal_reserve = float(_runner_passive.get("heal_capacity", 0.0))
	_severe_attack = data.get("attack", {})


func setup_crescents(model: Node3D) -> void:
	crescents = SevereCrescents.new()
	crescents.setup(player, model, _severe_attack, _clip_path, _crescent_hit, _crescent_split,
		Roster.data(id).get("orbit", {}))


func _crescent_hit(enemy: Node3D, step: int, origin: Vector3) -> void:
	if step == SevereCrescents.ULTIMATE_HIT:
		if Combat.hit(enemy, float(ultimate_data["damage"]) * _crown_scale * player.stat("skill_damage_mult"), origin,
				float(ultimate_data["knockback"]), player._hero_opts({"tag": "couronne", "type": "feu", "area": true,
				"chain_extra": player.stat("skill_damage_mult")})) > 0:
			impact_feel(enemy, "ultimate")
			if _crown_echo_wave:
				for i in roundi(float(ultimate_data.get("echo_braises", 0)) * player.stat("couronne_echo_mult")):
					_add_braise(enemy)
			if _pyres_remaining > 0:
				_plant_crown_pyre(enemy.global_position)
		return
	var damage := float(_severe_attack["combo_damage"][step])
	if step == 2:
		damage += crescents.finisher_bonus()
	var crit := Combat.roll_crit(player.stat("crit_chance"))   # même tirage, au même moment qu'avant
	var landed := Combat.hit(enemy, damage, origin,
		float(_severe_attack["combo_knockback"][step]), player._hero_opts({
			"tag": "finisher" if step == 2 else "combo", "type": "feu",
			"is_crit": crit,
		}))
	if landed > 0:
		_add_braise(enemy)
		on_melee_hit(enemy, step == 2)
		player.ranged_attack_connected(enemy)
		impact_feel(enemy, "heavy" if step == 2 else "projectile", crit)
		Audio.play(player._attack_sfx("impact", "severe_coup"), enemy.global_position)
		if _severe_new_fx():
			SevereFx.crescent_hit(player.get_parent(), enemy.global_position + Vector3.UP * 0.8, enemy.global_position - origin,
				step == 2)


func _crescent_split(center: Vector3) -> void:
	_launch_shards(center)
	player.trigger_ranged_finisher(_floor_point(center))
	player.add_shake(0.42)
	Audio.play(player._attack_sfx("finisher", "severe_couronne"), center)


func has_recast() -> bool:
	return guard_left > 0.0 or return_left > 0.0


func recast_ratio() -> float:
	if guard_left > 0.0:
		return clampf(guard_left / float(skill_data.get("guard_time", 1.35)), 0.0, 1.0)
	if return_left > 0.0:
		return clampf(return_left / _anchor_duration(), 0.0, 1.0)
	return -1.0


func _anchor_duration() -> float:
	return float(skill_data.get("return_time", 1.35)) * player.stat("anchor_time_mult")


func _braise_radius() -> float:
	return float(skill_data.get("radius", 2.5)) * player.stat("braise_radius_mult")


func guard_multiplier() -> float:
	return float(skill_data.get("guard_damage_mult", 0.25)) if guard_left > 0.0 else 1.0


## Réglages d'un combo du héros (`combos > name` de sa fiche), vide s'il n'existe pas.
func _combo(name: String) -> Dictionary:
	return (player.get("hero") as Dictionary).get("combos", {}).get(name, {})


## Coup encaissé en garde (`attacker` : la source du coup, si connue). Remplit le stock ; une parade (coup juste après
## la pose de la garde) le remplit d'un coup et étourdit l'attaquant.
func store_impact(damage: float, soft := false, attacker: Node = null) -> void:
	# Riposte de faille : un vrai coup encaissé en garde ouvre la fenêtre de relance
	if not soft and guard_left > 0.0 and not _combo("riposte").is_empty():
		_riposte_until = _clock + float(_combo("riposte").get("window_s", 0.3))
	if not soft and not _unique_guard_burst_used and player.special_count("unique_guard_burst") > 0:
		_unique_guard_burst_used = true
		_area(player.global_position, ItemDB.special_param("unique_guard_burst", "radius", 3.2),
			ItemDB.special_param("unique_guard_burst", "damage", 24.0), "unique_guard_burst")
		Fx.ground_hit(player.get_parent(), player.global_position,
			ItemDB.special_param("unique_guard_burst", "radius", 3.2), Color(accent, 0.9))
	var cap: float = float(skill_data.get("impact_cap", 32.0)) * player.stat("rempart_guard_mult")
	stored_impact = minf(stored_impact + damage * float(skill_data.get("impact_conversion", 2.0)), cap)
	# Parade (de base depuis l'audit des héros 2026-12-05, `skill.parry_window_s` ; l'augment « Parade parfaite »
	# l'élargit) : un vrai coup encaissé juste après la pose de la garde remplit le stock et étourdit l'attaquant
	var window := maxf(float(skill_data.get("parry_window_s", 0.0)), player.stat("perfect_guard_time"))
	if HeroKit.is_perfect_guard(_clock - _guard_posed_at, window, soft) and stored_impact < cap:
		stored_impact = cap
		_guard_posed_at = -100.0
		var stun := float(skill_data.get("parry_stun_s", 0.0))
		if stun > 0.0 and is_instance_valid(attacker) and attacker.is_in_group("enemy") and attacker.has_method("stun"):
			attacker.call("stun", stun)
		if _guard_wall != null:
			BrecheFx.guard_hit(_guard_wall, true)
		else:
			Fx.ground_hit(player.get_parent(), player.global_position, 2.2, Color(1.0, 0.93, 0.7, 0.95), 0.3)
			Fx.nova(player.get_parent(), player.global_position, 2.0, Color(accent, 0.9), 6, 0.2)
		player.add_shake(0.35)
		player.combo_cue.emit("perfect_guard")
	var gained := HeroKit.guard_armor_after(guard_armor, float(skill_data.get("guard_armor_step", 0.0)),
			float(skill_data.get("guard_armor_cap", 0.0)), player.stat("guard_armor_add"))
	if gained > guard_armor:
		set_guard_armor(gained)
		if _guard_wall != null:
			BrecheFx.guard_hit(_guard_wall, false)
		else:
			Fx.ground_hit(player.get_parent(), player.global_position, 1.1, Color(accent, 0.9), 0.25)


## Fixe l'armure gagnée en garde (augment « Blindage réactif ») : un seul modificateur, remplacé à chaque gain.
## Elle dure toute la partie et alimente le passif « Acier résonant ».
## Lancer des Remparts impériaux depuis la garde : le stock s'ajoute aux dégâts. 2e appui ou, avec `auto_throw`,
## expiration de la garde avec un stock (audit des héros 2026-12-05 : le stock n'est plus perdu).
func _throw_guard(direction: Vector3) -> void:
	guard_left = 0.0
	_guard_close()
	var reach := float(skill_data.get("range", 6.4))
	var origin := player.global_position
	var tag := "remparts_charges" if stored_impact > 0.0 else "remparts"
	var impact := {
		"damage": float(skill_data.get("damage", 42.0)) + stored_impact,
		"tag": tag, "knockback": 5.0, "skill": true,
	}
	# Riposte de faille (audit des héros 2026-12-05, §3.2 n° 1) : relance juste après un coup encaissé, remparts
	# traversants (chacun touche une fois) qui étourdissent
	if _clock <= _riposte_until:
		impact["pierce"] = true
		impact["stun"] = float(_combo("riposte").get("stun_s", 0.5))
		player.combo_cue.emit("riposte")
	_riposte_until = -100.0
	_launch_remparts(direction, reach, [0, 1], impact)
	stored_impact = 0.0
	Audio.play(player._attack_sfx("skill_throw", "breche_lance"), origin)
	Audio.play("breche_skill_layer", origin)


func set_guard_armor(value: float) -> void:
	guard_armor = maxf(value, 0.0)
	player.stat_block.remove_source(GUARD_ARMOR_SOURCE)
	if guard_armor > 0.0:
		player.stat_block.add_modifier(&"armor", "flat", guard_armor, GUARD_ARMOR_SOURCE)


func use_skill(direction: Vector3) -> void:
	match id:
		"breche":
			if guard_left > 0.0:
				_throw_guard(direction)
			else:
				stored_impact = 0.0
				_unique_guard_burst_used = false
				guard_left = float(skill_data.get("guard_time", 1.35))
				_guard_posed_at = _clock
				if _breche_new_fx():
					_guard_open()
				else:
					Fx.ground_hit(player.get_parent(), player.global_position, 1.55, Color(accent, 0.8))
				Audio.play(player._attack_sfx("guard", "breche_garde"), player.global_position)
		"severe":
			# Le Sceau se pose sous le viseur, sans dépasser sa portée (viseur fixe, morceau 2)
			_zone = _ground_ahead(direction * float(player.call("aim_ground_distance", float(skill_data.get("range", 4.7)))))
			# Augment « Soufflet ardent » : pulsations en plus
			_zone_left = int(skill_data.get("pulses", 4)) + roundi(player.stat("braise_pulses_add"))
			_zone_total = _zone_left
			_pulse_in = 0.0
			_show_seal()
			Audio.play("severe_braise", player.global_position)
			Audio.play("severe_fireball", _zone)
		"demain_9":
			if return_left > 0.0:
				_return_to_anchor()
			else:
				_anchor = player.global_position
				return_left = _anchor_duration()
				_show_anchor()
				var outbound_from := player.global_position
				_step(direction * float(skill_data.get("range", 4.8)))
				_mark_outbound(outbound_from, player.global_position)
				Audio.play(player._attack_sfx("skill", "demain_dash"), player.global_position)


func tick(delta: float) -> void:
	_clock += delta
	if crescents:
		crescents.tick(delta)
		_tick_crown_pyres()
		_tick_severe_combos()
	bolts.tick(delta, player, _clip_path, _bolt_hit, _bolt_end)
	if _crown_echo_in >= 0.0:
		_crown_echo_in -= delta
		if _crown_echo_in < 0.0:
			_release_crown_echo()
	if id == "demain_9":
		_heal_reserve = minf(_heal_capacity(), _heal_reserve + delta * float(_runner_passive["heal_regen"]))
	_mark_sweep_in -= delta
	if _mark_sweep_in <= 0.0:
		_mark_sweep_in = 1.0
		for key in _marks.keys():
			if float(_marks[key]) < _clock:
				_marks.erase(key)
	if id == "breche":
		_tick_volley(delta)
		_tick_waves(delta)
		_tick_bastion(delta)
		if not _citadel_pending.is_empty() and _clock >= float(_citadel_pending["release"]):
			_release_citadel(_citadel_pending["center"], _citadel_pending["radius"], _citadel_pending["damage"], true)
			_citadel_pending.clear()
	if guard_left > 0.0:
		guard_left = maxf(guard_left - delta, 0.0)
		if _guard_wall != null:
			var body := player.get("body") as Node3D
			if body != null:
				BrecheFx.face_guard(_guard_wall, -body.global_basis.z)
		if guard_left <= 0.0:
			if stored_impact > 0.0 and bool(skill_data.get("auto_throw", false)):
				_throw_guard(player.aim_forward())
			else:
				stored_impact = 0.0
				_guard_close()
	if return_left > 0.0 and not anchor_held:
		return_left = maxf(return_left - delta, 0.0)
		if return_left <= 0.0:
			_clear_anchor()
	if _zone_left > 0:
		_pulse_in -= delta
		if _pulse_in <= 0.0:
			_pulse_in = float(skill_data.get("pulse_interval", 0.35)) * player.stat("braise_interval_mult")
			_zone_left -= 1
			_area(_zone, _braise_radius(), float(skill_data.get("damage", 12.0)), "braise")
			if _severe_new_fx():
				SevereFx.seal_pulse(player.get_parent(), _seal_scorch, _zone, _braise_radius())
			_launch_embers()
			if _zone_left == 0:
				if player.special_count("unique_seal_burst") > 0:
					_detonate_braise_at(_zone, false, true)
				else:
					_clear_seal()
	if ultimate_travelling():
		_tick_ultimate_travel(delta)
	elif not _echoes.is_empty():
		_echo_left -= delta
		if _echo_left <= 0.0:
			_echo_left = float(ultimate_data.get("echo_interval", 0.16))
			var echo: Vector3 = _echoes.pop_front()
			var echo_marks: bool = player.special_count("echo_marks") > 0
			var echo_damage: float = _echo_damage * player.stat("echo_damage_mult")
			if echo_marks:
				echo_damage *= 1.0 + ItemDB.special_param("echo_marks", "damage_bonus", 0.5)
			var touched := _area(echo, float(ultimate_data.get("radius", 1.65)), echo_damage, "echo")
			if _zero_point_echoes > 0:
				_zero_point_pool += echo_damage * touched.size()
			if _echoes.is_empty() and _zero_point_echoes > 0:
				_release_zero_point(echo)
			# Légendaire « Trois temps » : chaque écho marque ses cibles (marque longue, `echo_marks.mark_time`) ;
			# le dernier recharge l'Aller-retour
			if echo_marks:
				for enemy: Node3D in touched:
					_mark(enemy, ItemDB.special_param("echo_marks", "mark_time", 0.0))
				if _echoes.is_empty():
					player.reset_skill_cooldown()
					if _demain_new_fx():
						DemainFx.time_shards(player.get_parent(), player.global_position + Vector3.UP * 0.9, 10, 4.0, 0.3)
					else:
						Fx.ground_hit(player.get_parent(), player.global_position, 1.2, Color(accent, 0.9), 0.25)


## Force de frappe d'un coup du kit (revue AAA du 2026-11-25) : arrêt sur image local (corps du héros, caméra et cible)
## et secousse, lus dans `feedback.json` (`hitstop_ms`, `shake`) ; présentation seulement (ADR-0005), le budget
## d'arrêt sur image par seconde absorbe les touches multiples. `kind` : "projectile", "hit", "heavy", "ultimate" ;
## `is_crit` : un critique « projectile » ou « hit » passe au palier « crit » (2026-12-03). Kick de caméra vers la
## cible (`feedback.json > shake > kick`), sauf pour un simple projectile.
func impact_feel(target: Node3D, kind: String, is_crit := false) -> void:
	if is_crit and kind in ["projectile", "hit"]:
		kind = "crit"
	var bodies: Array = []
	var eb := target.get_node_or_null("Body") if target != null else null
	if eb != null:
		bodies.append(eb)
	player._hit_stop(Feedback.ms(kind), bodies)
	var shake_kind := {"projectile": "projectile", "hit": "hit", "crit": "crit", "heavy": "finisher",
		"ultimate": "ultimate"}.get(kind, "") as String
	if shake_kind != "":
		player.add_shake(Feedback.trauma(shake_kind))
	var kick_kind := {"hit": "light", "crit": "crit", "heavy": "finisher", "ultimate": "finisher"}.get(kind, "") as String
	if kick_kind != "" and target != null:
		player.add_kick(kick_kind, target.global_position - player.global_position)


func on_melee_hit(target: Node3D, finisher: bool) -> void:
	if not finisher:
		return
	if id == "severe":
		_detonate_braise_at(target.global_position)
	elif id == "demain_9":
		_marks[target.get_instance_id()] = _clock + float(skill_data.get("mark_time", 3.0))
		if _demain_new_fx():
			DemainFx.clock_mark(player.get_parent(), target.global_position)
		else:
			Fx.ground_hit(player.get_parent(), target.global_position, 0.8, Color(accent, 0.78), 0.3)


## Point d'impact de la Frappe céleste (attaque aérienne de Sévère), fixé au début de l'attaque.
var _air_target := Vector3.INF


## Début de l'attaque aérienne de Sévère : les croissants plongent vers le sol légèrement devant elle
## (`air_cast.forward_offset` m dans l'axe de la caméra, 2026-11-14) en `impact_time` s.
func severe_air_cast_begin(impact_time: float) -> void:
	var cast: Dictionary = Roster.data(id).get("levitation", {}).get("air_cast", {})
	var forward: Vector3 = player.call("aim_forward")   # vers le viseur (morceau 2 du viseur fixe)
	var ground := _ground_ahead(forward * float(cast.get("forward_offset", 0.0)))
	_air_target = ground
	var radius := float(cast.get("radius", 3.4))
	crescents.slam(ground, impact_time)
	# Zone d'impact annoncée au sol pendant qu'elle arme (anneau long = télégraphe sobre, sans fissures)
	if _severe_new_fx():
		# Rendu « Peint » : le sol chauffe et se roussit sous la future frappe, braises qui montent
		SevereFx.scorch(player.get_parent(), ground, radius * 0.9, impact_time + 0.6)
		SevereFx.embers(player.get_parent(), ground + Vector3.UP * 0.1, 18, radius * 0.5, impact_time + 0.3, 1.5)
	else:
		Fx.ring(player.get_parent(), ground, radius, Color(1.0, 0.42, 0.14, 0.38), impact_time + 0.12)
	Audio.play("severe_outils", player.global_position)


## Lévitation de Sévère : souffle de braise au sol quand elle s'élève ou se pose (direction « Cour des Astres Morts » :
## lueur sobre, pas de fissures — réservées aux impacts).
func severe_lift_fx(landing: bool) -> void:
	var ground := _floor_point(player.global_position)
	if _severe_new_fx():
		SevereFx.lift(player.get_parent(), ground, landing)
		return
	Fx.ring(player.get_parent(), ground, 0.75 if landing else 1.0, Color(1.0, 0.5, 0.22, 0.42 if landing else 0.5), 0.5)


## Onde de choc de l'attaque aérienne de Sévère, centrée sur le point visé au début de l'attaque (devant elle).
## Renvoie le nombre d'ennemis touchés.
func severe_plunge() -> int:
	var cfg: Dictionary = Roster.data(id).get("levitation", {}).get("air_cast", {})
	var center := _air_target if _air_target != Vector3.INF else _floor_point(player.global_position)
	_air_target = Vector3.INF
	var radius := float(cfg.get("radius", 3.4))
	# Onde de choc : sol fendu de braise, éclairs rasants, colonne qui relie Sévère à l'impact, bord de zone lisible
	var ember := Color(1.0, 0.40, 0.12)
	if _severe_new_fx():
		SevereFx.eruption(player.get_parent(), center, radius)
	else:
		Fx.ground_hit(player.get_parent(), center, radius * 0.8, ember, 0.42)
		Fx.nova(player.get_parent(), center, radius * 0.95, Color(1.0, 0.62, 0.25), 9, 0.24)
		# Éclair qui relie ses mains à l'impact, devant elle (2026-11-14 : la frappe n'est plus sous ses pieds)
		Fx.beam(player.get_parent(), player.global_position + Vector3.UP * 1.3, center + Vector3.UP * 0.2, Color(ember, 0.85), 0.3, 0.6)
		Fx.ground_hit(player.get_parent(), center, radius, Color(ember, 0.95), 0.4)
	Audio.play(player._attack_sfx("plunge", "severe_onde"), center)
	var hits := 0
	for enemy in HitQuery.disc(player.get_world_3d(), center, radius, HitQuery.LAYER_ENEMY, [player]):
		if Combat.hit(enemy, float(cfg.get("damage", 28.0)) * player.stat("eruption_damage_mult"), center, float(cfg.get("knockback", 14.0)),
				player._hero_opts({"tag": "plunge", "type": "feu", "area": true})) > 0:
			hits += 1
	# Augment « Chute ardente » : l'onde aérienne fait détoner le sceau à toute distance et rend de la recharge
	var air_detonate: bool = player.stat("air_detonate") > 0.0
	if air_detonate and _zone_left > 0:
		player.cut_skill_cooldown(float(cfg.get("seal_refund", 1.0)))
		Fx.beam(player.get_parent(), center + Vector3.UP * 0.3, _zone + Vector3.UP * 0.3, Color(1.0, 0.5, 0.15), 0.3, 0.25)
	_detonate_braise_at(center, air_detonate)
	return hits


func _detonate_braise_at(point: Vector3, any_range := false, completed := false, mult := 1.0,
		tag := "detonation_braise") -> void:
	if (_zone_left <= 0 and not completed) or (not any_range and point.distance_to(_zone) > _braise_radius()):
		return
	var pulses_left := _zone_left
	_zone_left = 0
	_clear_seal()
	# Augment « Braise contenue » : les pulsations restantes ne sont plus perdues, elles s'ajoutent à la détonation
	var contained: float = player.stat("seal_contained_mult")
	# Audit des héros 2026-12-05 (pile du Sceau) : seules les pulsations de base comptent, pas celles du Soufflet ardent
	var base_left := HeroKit.contained_base_pulses(pulses_left, roundi(player.stat("braise_pulses_add")))
	var bonus := HeroKit.contained_seal_bonus(base_left, float(skill_data.get("damage", 12.0)), contained)
	# Audit des héros 2026-12-05 : la détonation grandit avec les pulsations déjà tombées (`detonation_per_pulse`),
	# pour que la placer au bon moment soit la vraie décision du Sceau
	var fallen := maxi(_zone_total - pulses_left, 0)
	var detonation := float(skill_data.get("detonation_damage", 26.0)) + float(skill_data.get("detonation_per_pulse", 0.0)) * fallen
	var touched := _area(_zone, _braise_radius() + float(skill_data.get("detonation_radius_bonus", 0.5)),
		(detonation * player.stat("braise_detonation_mult") + bonus) * mult, tag)
	_consume_braises(touched)
	if _severe_new_fx():
		SevereFx.eruption(player.get_parent(), _zone, _braise_radius() + float(skill_data.get("detonation_radius_bonus", 0.5)), 0.9)
	if contained > 0.0:
		for i in pulses_left:
			_launch_embers()
	Audio.play("severe_couronne", _zone)


func on_dash_hit(target: Node3D) -> void:
	match id:
		"severe":
			_area(target.global_position, 1.4, 7.0, "braise_dash")
		"demain_9":
			# Talon suspendu (audit des héros 2026-12-05, §3.2 n° 5) : percée sur une cible marquée, remise de dash
			var heel := _combo("heel_refund")
			if not heel.is_empty() and is_marked(target) and _clock >= _heel_ready_at:
				_heel_ready_at = _clock + float(heel.get("cooldown_s", 2.0))
				player.refund_dash_cooldown(float(heel.get("dash_refund", 0.5)))
				player.combo_cue.emit("heel_refund")
			_marks[target.get_instance_id()] = _clock + float(skill_data.get("mark_time", 3.0))
			Fx.ground_hit(player.get_parent(), target.global_position, 0.55, Color(accent, 0.85), 0.2)


func ultimate(direction: Vector3) -> void:
	var damage := float(ultimate_data.get("damage", 24.0))
	var reach := float(ultimate_data.get("distance", 6.0))
	match id:
		"breche":
			# Légendaire « Citadelle chargée » : le stock de garde s'ajoute à la vague (× `citadel_stock_mult`),
			# puis Brèche reste en garde un instant pour encaisser la riposte (stock du prochain lancer)
			var charged: float = player.stat("citadel_stock_mult")
			# Bastion relevé (audit des héros 2026-12-05, §3.2 n° 5) : ultime en garde avec assez de stock
			var bastion := _combo("bastion")
			var raise_bastion := not bastion.is_empty() and guard_left > 0.0 \
				and stored_impact >= float(bastion.get("min_stock", 20.0))
			# Audit des héros 2026-12-05 : sans le légendaire, le stock de garde s'ajoute aussi (× `stock_ratio`) au lieu d'être jeté
			damage += stored_impact * (charged + float(ultimate_data.get("stock_ratio", 0.0)))
			guard_left = 0.0
			stored_impact = 0.0
			var center := _floor_point(player.global_position)
			var radius: float = reach * player.stat("seisme_radius_mult")
			if player.special_count("citadel_gravity") > 0:
				_prepare_citadel_pull(center, radius, damage)
			else:
				_release_citadel(center, radius, damage)
			if raise_bastion:
				_raise_bastion(center, direction, bastion)
			if charged > 0.0:
				guard_left = float(ultimate_data.get("charged_guard_time", 3.0))
				_guard_posed_at = _clock
				if _breche_new_fx():
					_guard_open()
				else:
					Fx.ground_hit(player.get_parent(), player.global_position, 1.55, Color(accent, 0.8))
			if player._attack_sfx("ult_release") != "":
				Audio.play(player._attack_sfx("ult_release"), player.global_position)
			else:
				Audio.play("boss_slam", player.global_position)
				Audio.play("breche_lance", player.global_position)
			player.add_shake(1.0)
		"severe":
			_crown_scale = 1.0
			_crown_echo_wave = false
			_crown_pyres.clear()
			_pyres_remaining = int(ItemDB.special_param("crown_pyres", "max_pyres", 3.0)) if player.special_count("crown_pyres") > 0 else 0
			crescents.release_ultimate(direction, ultimate_data, _floor_point(player.global_position))
			Audio.play(player._attack_sfx("ult_release", "severe_couronne"), player.global_position)
			if player.stat("couronne_echo_mult") > 0.0:
				_crown_echo_in = float(ultimate_data.get("echo_wave_delay", 0.5))
				_crown_echo_dir = direction
		"demain_9":
			_ultimate_origin = player.global_position
			_ultimate_targets.clear()
			# Audit des héros 2026-12-05 : `strikes` appuis répartis à tour de rôle sur les cibles (GDD « trois
			# appuis ») ; seule, une cible les reçoit tous, au lieu d'un appui unique qui rendait l'ultime inutile en duel.
			var picked := _demain_targets(reach)
			var strikes := maxi(int(ultimate_data.get("strikes", picked.size())), picked.size())
			for i in strikes if not picked.is_empty() else 0:
				_ultimate_targets.append(weakref(picked[i % picked.size()]))
			_ultimate_return = not _ultimate_targets.is_empty()
			_echoes.clear()
			_zero_point_echoes = 0
			_zero_point_pool = 0.0
			_echo_damage = damage
			_echo_left = float(ultimate_data.get("echo_delay", 0.35))
			_step_in = 0.0
			Audio.play(player._attack_sfx("ult_release", "demain_echo"), _ultimate_origin)


## Bastion relevé : `walls` murs debout autour de `center` (le premier dans l'axe `direction`) pendant `duration_s` s.
func _raise_bastion(center: Vector3, direction: Vector3, c: Dictionary) -> void:
	_clear_bastion()
	var count := maxi(int(c.get("walls", 3)), 1)
	var flat := Vector3(direction.x, 0.0, direction.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	var model := player.get_node_or_null("Body/Model")
	var source: Node3D = model.find_child("RempartL", true, false) as Node3D if model else null
	for i in count:
		var dir := flat.rotated(Vector3.UP, TAU * float(i) / float(count))
		var at := _floor_point(center + dir * float(c.get("distance", 2.8)))
		var visual: Node3D = null
		if source != null:
			visual = source.duplicate() as Node3D
			player.get_parent().add_child(visual)
			visual.visible = true
			visual.global_position = at
			visual.global_basis = Basis.looking_at(dir, Vector3.UP).scaled(source.global_basis.get_scale())
		_bastion_walls.append({"center": at, "dir": dir, "visual": visual})
		if _breche_new_fx():
			BrecheFx.wave(player.get_parent(), at, 1.0, 0.25, 0.5, player.global_position)
		else:
			Fx.ground_hit(player.get_parent(), at, 1.0, Color(accent, 0.85), 0.25)
	_bastion_left = float(c.get("duration_s", 3.0))
	player.combo_cue.emit("bastion")


## Les murs du Bastion détruisent les projectiles ennemis qui les touchent ; ils tombent à la fin du temps.
func _tick_bastion(delta: float) -> void:
	if _bastion_walls.is_empty():
		return
	_bastion_left -= delta
	if _bastion_left <= 0.0:
		_clear_bastion()
		return
	var c := _combo("bastion")
	var width := float(c.get("width", 2.6))
	var thickness := float(c.get("thickness", 0.8))
	for wall: Dictionary in _bastion_walls:
		var dir: Vector3 = wall["dir"]
		var side := dir.rotated(Vector3.UP, PI * 0.5)
		var origin: Vector3 = (wall["center"] as Vector3) - side * width * 0.5
		for area in HitQuery.box(player.get_world_3d(), origin, side, width, thickness * 0.5, HitQuery.LAYER_PROJECTILE, [player]):
			var shot := area.get_parent() as Node3D
			if shot != null and shot.is_in_group("enemy_projectile") and shot.has_method("block"):
				shot.call("block")


## Nombre de murs du Bastion encore debout.
func bastion_walls() -> int:
	return _bastion_walls.size()


func _clear_bastion() -> void:
	for wall: Dictionary in _bastion_walls:
		var visual: Node3D = wall.get("visual")
		if is_instance_valid(visual):
			visual.queue_free()
	_bastion_walls.clear()
	_bastion_left = 0.0


func ultimate_travelling() -> bool:
	return _ultimate_return


## Cibles distinctes les plus proches du point d'incantation. Les répliques sans collision
## restent utilisables pour la présentation côté invité. Combat garde l'autorité sur les dégâts.
func _demain_targets(reach: float) -> Array[Node3D]:
	var targets: Array[Node3D] = []
	var candidates := player.get_tree().get_nodes_in_group("enemy")
	if bool(player.get("hub_mode")):
		candidates.append_array(player.get_tree().get_nodes_in_group("training_dummy"))
	for enemy: Node in candidates:
		if not targets.has(enemy) and enemy is Node3D and _demain_target_alive(enemy) and _ultimate_origin.distance_squared_to(enemy.global_position) <= reach * reach:
			targets.append(enemy)
	targets.sort_custom(func(a: Node3D, b: Node3D) -> bool:
		var a_dist := _ultimate_origin.distance_squared_to(a.global_position)
		var b_dist := _ultimate_origin.distance_squared_to(b.global_position)
		return str(a.name) < str(b.name) if a_dist == b_dist else a_dist < b_dist)
	targets.resize(mini(targets.size(), int(ultimate_data["max_targets"])))
	return targets


func _demain_target_alive(enemy: Node3D) -> bool:
	return is_instance_valid(enemy) and not enemy.is_queued_for_deletion() and enemy.get("is_dead") != true


func _tick_ultimate_travel(delta: float) -> void:
	_step_in -= delta
	if _step_in > 0.0:
		return
	_step_in = float(ultimate_data["step_interval"])
	while not _ultimate_targets.is_empty():
		var reference: WeakRef = _ultimate_targets.pop_front()
		var enemy := reference.get_ref() as Node3D
		if not _demain_target_alive(enemy):
			continue
		var at := enemy.global_position
		var advance := at - player.global_position
		advance.y = 0.0
		var spacing := minf(float(ultimate_data["strike_spacing"]), advance.length())
		player.face_direction(advance)
		_step(advance - advance.normalized() * spacing)
		var radius := float(ultimate_data["radius"])
		if player.global_position.distance_squared_to(at) <= radius * radius:
			player.special_attack.emit("echo_step")
			_hit(enemy, _echo_damage, player.global_position, "appui")
			_echoes.append(at)
			if player.special_count("zero_point") > 0:
				_zero_point_echoes += 1
				_zero_point_pool += _echo_damage
		return
	var offset := _ultimate_origin - player.global_position
	offset.y = 0.0
	_step(offset)
	# Le trajet direct peut rencontrer un obstacle que les sauts d'aller avaient contourné.
	# Le point d'incantation était occupé par le héros lui-même avant le premier saut.
	player.global_position = _ultimate_origin
	_ultimate_return = false
	player.special_attack.emit("demain_ultimate_land")


## Refonte (audit des héros 2026-12-05) : le temps se referme sur le dernier écho et rejoue `pool_ratio` des dégâts
## nominaux de l'ultime (appuis + échos) en zone. Avant : 0,45 + 0,2 par écho d'un appui, au point d'incantation.
func _release_zero_point(at: Vector3) -> void:
	var center := _floor_point(at)
	var radius := ItemDB.special_param("zero_point", "radius", 3.6)
	var damage := _zero_point_pool * ItemDB.special_param("zero_point", "pool_ratio", 0.5)
	_zero_point_pool = 0.0
	for enemy in HitQuery.disc(player.get_world_3d(), center, radius, HitQuery.LAYER_ENEMY, [player]):
		if _clear_to_enemy(center + Vector3.UP * 0.65, enemy):
			_hit(enemy, damage, center, "point_zero")
	DemainFx.echo(player.get_parent(), center, radius)
	Fx.pillar(player.get_parent(), center, accent, radius * 0.4, 3.2, 0.35)
	Audio.play(player._attack_sfx("ult_release", "demain_echo"), center)
	_zero_point_echoes = 0


func _prepare_citadel_pull(center: Vector3, radius: float, damage: float) -> void:
	var delay := ItemDB.special_param("citadel_gravity", "delay", 0.4)
	var force := ItemDB.special_param("citadel_gravity", "force", 16.0)
	# Refonte du légendaire (audit des héros 2026-12-05) : attire depuis `pull_radius_mult` × le rayon de la Citadelle,
	# sinon il n'attirait que les ennemis déjà touchés
	var reach := radius * ItemDB.special_param("citadel_gravity", "pull_radius_mult", 1.0)
	for enemy in HitQuery.disc(player.get_world_3d(), center, reach, HitQuery.LAYER_ENEMY, [player]):
		if enemy.has_method("pull_toward") and _clear_to_enemy(center + Vector3.UP * 0.65, enemy):
			enemy.pull_toward(center, force)
	Fx.ground_hit(player.get_parent(), center, radius, Color(accent, 0.72), delay)
	_citadel_pending = {"center": center, "radius": radius, "damage": damage, "release": _clock + delay}


## `gravity` (légendaire « Citadelle inversée ») : la vague ne repousse pas les ennemis qu'elle vient d'attirer,
## elle les étourdit (`citadel_gravity.stun`) pour que le groupe reste serré.
func _release_citadel(center: Vector3, radius: float, damage: float, gravity := false) -> void:
	var impact := {"damage": damage, "knockback": float(ultimate_data["knockback"]), "tag": "citadelle", "skill": true}
	if gravity:
		impact["knockback"] = ItemDB.special_param("citadel_gravity", "release_knockback", float(ultimate_data["knockback"]))
		impact["stun"] = ItemDB.special_param("citadel_gravity", "stun", 0.0)
	_start_wave(center, radius, float(ultimate_data["wave_time"]), impact, 1.0)


func _plant_crown_pyre(position: Vector3) -> void:
	var center := _floor_point(position)
	var radius := ItemDB.special_param("crown_pyres", "radius", 2.2)
	for pyre in _crown_pyres:
		if center.distance_squared_to(pyre["center"]) < radius * radius:
			return
	var delay := ItemDB.special_param("crown_pyres", "delay", 0.55)
	# Refonte (audit des héros 2026-12-05) : chaque bûcher a son propre registre (avant : une touche pour tous)
	_crown_pyres.append({"center": center, "release": _clock + delay, "hits": {}})
	_pyres_remaining -= 1
	SevereFx.scorch(player.get_parent(), center, radius, delay + 0.25)


func _tick_crown_pyres() -> void:
	while not _crown_pyres.is_empty() and _clock >= float(_crown_pyres[0]["release"]):
		var pyre: Dictionary = _crown_pyres.pop_front()
		var center: Vector3 = pyre["center"]
		var radius := ItemDB.special_param("crown_pyres", "radius", 2.2)
		var damage := float(ultimate_data["damage"]) * ItemDB.special_param("crown_pyres", "damage_ratio", 0.75)
		SevereFx.eruption(player.get_parent(), center, radius)
		Audio.play(player._attack_sfx("plunge", "severe_onde"), center)
		for enemy in HitQuery.disc(player.get_world_3d(), center, radius, HitQuery.LAYER_ENEMY, [player]):
			var key := enemy.get_instance_id()
			if not pyre["hits"].has(key) and _clear_to_enemy(center + Vector3.UP * 0.65, enemy):
				pyre["hits"][key] = true
				_hit(enemy, damage, center, "bûcher")


## Réserve de soin de Temps volé : capacité de base, +`reserve_bonus_per_level` par niveau de « Temps rendu » au-delà
## du premier (épique : réserve ×1,5).
func _heal_capacity() -> float:
	var level: float = player.stat("return_reserve")
	var bonus := maxf(level - 1.0, 0.0) * float(_runner_passive.get("reserve_bonus_per_level", 0.5))
	return float(_runner_passive.get("heal_capacity", 0.0)) * (1.0 + bonus)


## Pose la marque de Demain-9 (bonus du retour) sur `enemy`, pour `skill.mark_time` s.
func _mark(enemy: Node3D, duration := 0.0) -> void:
	var until := _clock + (duration if duration > 0.0 else float(skill_data.get("mark_time", 3.0)))
	_marks[enemy.get_instance_id()] = maxf(float(_marks.get(enemy.get_instance_id(), 0.0)), until)
	if _demain_new_fx():
		DemainFx.clock_mark(player.get_parent(), enemy.global_position)
	else:
		Fx.ground_hit(player.get_parent(), enemy.global_position, 0.55, Color(accent, 0.85), 0.2)


## Augment « Premier pas » : l'aller marque les ennemis traversés ; niveau 2 (épique) leur inflige aussi
## `skill.outbound_damage_ratio` des dégâts du retour.
func _mark_outbound(start: Vector3, finish: Vector3) -> void:
	var level: int = roundi(player.stat("outbound_mark"))
	if level <= 0 or start.distance_squared_to(finish) <= 0.01:
		return
	for enemy in HitQuery.sweep(player.get_world_3d(), start + Vector3.UP * 0.9,
			finish + Vector3.UP * 0.9, 0.85, HitQuery.LAYER_ENEMY, [player]):
		_mark(enemy)
		if level >= 2:
			_hit(enemy, float(skill_data.get("damage", 38.0)) * float(skill_data.get("outbound_damage_ratio", 0.5)), start, "aller")


func runner_heal(packet: RefCounted, target: Node3D) -> void:
	var reach := float(_runner_passive["omnivamp_range"])
	var contact_on_return: bool = packet.tag in ["retour", "retour_marque"]
	if not target.is_in_group("enemy") or (not contact_on_return
			and target.global_position.distance_squared_to(player.global_position) > reach * reach):
		return
	var rate: float = float(_runner_passive["area_omnivamp" if packet.area else "omnivamp"]) * player.stat("runner_heal_mult")
	var missing: float = player.max_health - player.health
	var amount := minf(minf(float(packet.final_damage) * rate * float(player.pvp_heal_mult()), _heal_reserve), missing)
	if amount <= 0.0:
		return
	_heal_reserve -= amount
	player.health += amount
	player.health_changed.emit(player.health, player.max_health)


## Augment « Flammèches » : chaque pulsation du sceau projette `ember_count_add` flammèches à tête chercheuse,
## d'abord vers les ennemis hors du sceau (les plus proches), sinon vers ceux qui s'y trouvent.
func _launch_embers() -> void:
	var count := int(player.stat("ember_count_add"))
	if count <= 0:
		return
	var reach := float(skill_data.get("ember_range", 10.0))
	var origin := _zone + Vector3.UP * 0.7
	var targets := KitBolts.ember_targets(HitQuery.disc(player.get_world_3d(), _zone, reach, HitQuery.LAYER_ENEMY, [player]),
		_zone, _braise_radius(), count)
	for target: Node3D in targets:
		var away := Vector3(target.global_position.x - _zone.x, 0.0, target.global_position.z - _zone.z)
		bolts.spawn(player.get_parent(), origin, away.normalized() if away.length() > 0.1 else Vector3.UP, {
			"target": target, "range": float(skill_data.get("ember_flight", 15.0)),
			"speed": float(skill_data.get("ember_speed", 18.0)), "radius": float(skill_data.get("ember_hit_radius", 0.45)),
			"damage": float(skill_data.get("ember_damage", 18.0)), "knockback": float(skill_data.get("ember_knockback", 0.0)),
			"tag": "flammeche", "skill": true})


## Augment « Gerbe de tessons » : le finisher des croissants projette `shard_count_add` tessons en éventail,
## droit devant, depuis le point où les croissants se séparent.
func _launch_shards(center: Vector3) -> void:
	var count := int(player.stat("shard_count_add"))
	if count <= 0:
		return
	var forward: Vector3 = player.get("_attack_dir")
	if forward.length_squared() < 0.01:
		forward = -player.global_basis.z
	var spread := KitBolts.fan_spread(count, float(_severe_attack.get("shard_step_deg", 12.0)),
		float(_severe_attack.get("shard_spread_deg", 50.0)))
	for direction: Vector3 in KitBolts.fan(forward, count, spread):
		bolts.spawn(player.get_parent(), center, direction, {
			"range": float(_severe_attack.get("shard_range", 7.0)), "speed": float(_severe_attack.get("shard_speed", 22.0)),
			"radius": float(_severe_attack.get("shard_hit_radius", 0.45)),
			"damage": float(_severe_attack.get("shard_damage", 8.0)),
			"knockback": float(_severe_attack.get("shard_knockback", 2.0)), "tag": "tesson", "skill": false})


## Touche d'un projectile d'augment : dégâts de compétence (flammèche) ou d'attaque (tesson), recul lu dans les données.
func _bolt_hit(enemy: Node3D, bolt: Dictionary, origin: Vector3) -> void:
	# Éventail (audit des héros 2026-12-05) : l'éclat explose au premier ennemi touché, puis continue sans explosion
	if str(bolt.get("tag", "")) == "eventail" and bool(bolt.get("blast_on_contact", false)) and not bool(bolt.get("blasted", false)):
		_fan_blast(bolt, enemy.global_position)
	var damage := float(bolt["damage"])
	var chain_extra := 1.0
	if bool(bolt.get("skill", false)):
		chain_extra = player.stat("skill_damage_mult")
		damage *= chain_extra
	if Combat.hit(enemy, damage, origin, float(bolt.get("knockback", 0.0)),
			player._hero_opts({"tag": str(bolt["tag"]), "type": "feu", "chain_extra": chain_extra})) > 0:
		if str(bolt["tag"]) in (passive_braise().get("from_tags", []) as Array):
			_add_braise(enemy)
		# Revue AAA (2026-11-25) : l'éclat qui touche s'entend et marque un court arrêt (il était muet)
		impact_feel(enemy, "projectile")
		if player._attack_sfx("impact") != "":
			Audio.play(player._attack_sfx("impact"), enemy.global_position)
	if _severe_new_fx():
		SevereFx.bolt_hit(player.get_parent(), enemy.global_position + Vector3.UP * 0.7)
	else:
		Fx.flame(player.get_parent(), enemy.global_position + Vector3.UP * 0.7, Color(1.0, 0.5, 0.14, 0.9), 0.7, 0.3)


## Réglages du passif « Braise royale » de Sévère (vide pour les autres héros).
func passive_braise() -> Dictionary:
	return Roster.data(id).get("passive", {}).get("braise", {}) as Dictionary


## Braises encore vives sur `enemy` (0 si aucune ou expirées).
func braise_count(enemy: Node3D) -> int:
	var entry: Array = _braises.get(enemy.get_instance_id(), [0, 0.0])
	return int(entry[0]) if float(entry[1]) > _clock else 0


## Croissant ou tesson qui touche : +1 braise (au plus `max_stacks`), durée relancée.
func _add_braise(enemy: Node3D) -> void:
	var cfg := passive_braise()
	if cfg.is_empty() or not is_instance_valid(enemy):
		return
	var count := mini(braise_count(enemy) + 1, int(cfg.get("max_stacks", 3)))
	_braises[enemy.get_instance_id()] = [count, _clock + float(cfg.get("duration", 4.0))]


## Détonation du Sceau : chaque ennemi touché perd ses braises et prend `damage_per_stack` par braise
## (× `skill_damage_mult`, tag `braise_royale`). Le passif lie l'attaque et la compétence (GDD règle 5).
func _consume_braises(touched: Array[Node3D]) -> void:
	var cfg := passive_braise()
	if cfg.is_empty():
		return
	for enemy in touched:
		if not is_instance_valid(enemy):
			continue
		var count := braise_count(enemy)
		_braises.erase(enemy.get_instance_id())
		if count > 0:
			_hit(enemy, float(cfg.get("damage_per_stack", 10.0)) * count, _zone, "braise_royale")
			impact_feel(enemy, "heavy")


func _bolt_end(bolt: Dictionary, position: Vector3, _struck: Node3D) -> void:
	if str(bolt.get("tag", "")) != "eventail" or bool(bolt.get("blasted", false)):
		return
	_fan_blast(bolt, position)


## Explosion d'un éclat de l'Éventail en `position` (une seule par éclat : `blasted`).
func _fan_blast(bolt: Dictionary, position: Vector3) -> void:
	bolt["blasted"] = true
	var radius := float(bolt.get("blast_radius", 1.5))
	var blast_tag := "eclat_enflamme" if bool(bolt.get("ignited", false)) else "eventail_explosion"
	for enemy in HitQuery.disc(player.get_world_3d(), position, radius, HitQuery.LAYER_ENEMY, [player]):
		Combat.hit(enemy, float(bolt.get("blast_damage", 12.0)), position, 0.0,
			player._hero_opts({"tag": blast_tag, "type": "feu", "area": true}))
	if _severe_new_fx():
		SevereFx.eruption(player.get_parent(), _floor_point(position), radius, 0.6)
	else:
		Fx.ground_hit(player.get_parent(), _floor_point(position), radius, Color(accent, 0.85))


## Sceau porté (audit des héros 2026-12-05, §3.2 n° 1) : la Comète qui passe de `from` à `to` à travers le Sceau
## l'entraîne de `seal_carry.distance` m dans `dir`. Renvoie vrai si le Sceau a bougé.
func carry_seal(from: Vector3, to: Vector3, dir: Vector3) -> bool:
	var c := _combo("seal_carry")
	if c.is_empty() or _zone_left <= 0:
		return false
	var a := Vector2(from.x, from.z)
	var b := Vector2(to.x, to.z)
	var z := Vector2(_zone.x, _zone.z)
	if Geometry2D.get_closest_point_to_segment(z, a, b).distance_to(z) > _braise_radius():
		return false
	var flat := Vector3(dir.x, 0.0, dir.z).normalized()
	_zone = _floor_point(_zone + flat * float(c.get("distance", 3.0)))
	_show_seal()
	player.combo_cue.emit("seal_carry")
	return true


## Combos de Sévère liés aux croissants et au Sceau (audit des héros 2026-12-05, §3.2 n° 2, 3, 4), après leur tick.
func _tick_severe_combos() -> void:
	var burn := _combo("burning_return")
	var ignite := _combo("ignited_shards")
	var parked: Array[Vector3] = []
	for fragment in crescents.fragments():
		var pos := fragment.mesh.global_position
		if SevereCrescents.is_parked(fragment):
			parked.append(pos)
		if not SevereCrescents.is_returning(fragment):
			fragment.burning = false
		elif not burn.is_empty():
			# Retour brûlant : traverser le Sceau lui prend une pulsation, puis le croissant brûle ce qu'il croise
			# (il doit y entrer : un croissant posé dans le Sceau ne lui prend rien en revenant)
			var radius := _braise_radius()
			if not fragment.burning and _zone_left > 0 and Vector2(pos.x - _zone.x, pos.z - _zone.z).length() <= radius \
					and Vector2(fragment.last_pos.x - _zone.x, fragment.last_pos.z - _zone.z).length() > radius:
				fragment.burning = true
				fragment.burn_hits.reset()
				_zone_left -= 1
				if _zone_left <= 0:
					_clear_seal()
				player.combo_cue.emit("burning_return")
			if fragment.burning:
				for enemy in HitQuery.sweep(player.get_world_3d(), fragment.last_pos, pos, float(burn.get("hit_radius", 0.72)),
						HitQuery.LAYER_ENEMY, [player]):
					if fragment.burn_hits.try_register(enemy):
						_hit(enemy, float(burn.get("damage", 20.0)), fragment.last_pos, "retour_brulant")
		fragment.last_pos = pos
	# Éclats enflammés : un éclat de l'Éventail qui frôle un croissant posé s'enflamme
	if not ignite.is_empty() and not parked.is_empty():
		var reach := float(ignite.get("radius", 0.9))
		for bolt: Dictionary in bolts.active():
			if str(bolt.get("tag", "")) != "eventail" or bool(bolt.get("ignited", false)):
				continue
			for point in parked:
				if (bolt["pos"] as Vector3).distance_to(point) <= reach:
					var mult := float(ignite.get("damage_mult", 1.5))
					bolt["ignited"] = true
					bolt["blasted"] = false   # déjà explosé au premier contact : l'éclat enflammé explose encore une fois
					bolt["piercing"] = false
					bolt["damage"] = float(bolt.get("damage", 0.0)) * mult
					bolt["blast_damage"] = float(bolt.get("blast_damage", 0.0)) * mult
					if _severe_new_fx():
						SevereFx.embers(player.get_parent(), point, 6, 0.4, 0.4, 0.8)
					player.combo_cue.emit("ignited_shards")
					break
	# Couronne scellée : la vague de l'ultime qui atteint le centre du Sceau le fait détoner, plus fort
	var crown := _combo("sealed_crown")
	if not crown.is_empty() and _zone_left > 0:
		var cone := crescents.cone_state()
		if not cone.is_empty():
			var to_zone := Vector3(_zone.x - (cone["origin"] as Vector3).x, 0.0, _zone.z - (cone["origin"] as Vector3).z)
			var flat := Vector3((cone["direction"] as Vector3).x, 0.0, (cone["direction"] as Vector3).z)
			if to_zone.length() <= float(cone["reach"]) and (to_zone.length() < 0.01 \
					or rad_to_deg(flat.angle_to(to_zone)) <= float(cone["half_angle_deg"])):
				_detonate_braise_at(_zone, true, false, float(crown.get("detonation_mult", 1.5)), "couronne_scellee")
				player.combo_cue.emit("sealed_crown")


## Augment « Double couronne » : seconde vague de la Couronne ardente, à `couronne_echo_mult` des dégâts.
func _release_crown_echo() -> void:
	_crown_echo_in = -1.0
	_pyres_remaining = 0
	_crown_scale = player.stat("couronne_echo_mult")
	if _crown_scale <= 0.0 or bool(player.get("_dead")):
		_crown_scale = 1.0
		return
	_crown_echo_wave = true
	# La première vague repousse ses cibles : la seconde porte plus loin (`echo_wave_reach`) pour les rattraper
	var config := ultimate_data.duplicate()
	config["distance"] = float(ultimate_data.get("distance", 6.0)) * float(ultimate_data.get("echo_wave_reach", 1.0))
	crescents.release_cone(_crown_echo_dir, config, _floor_point(player.global_position))
	Audio.play(player._attack_sfx("ult_release", "severe_couronne"), player.global_position)
	player.add_shake(0.35)


func reset() -> void:
	_guard_close()
	_clear_bastion()
	if crescents:
		crescents.reset()
	bolts.clear()
	_crown_echo_in = -1.0
	_crown_scale = 1.0
	_crown_pyres.clear()
	_pyres_remaining = 0
	_braises.clear()
	_citadel_pending.clear()
	_zero_point_echoes = 0
	_zero_point_pool = 0.0
	_heal_reserve = _heal_capacity()
	_reserve_ready_at = 0.0
	guard_left = 0.0
	stored_impact = 0.0
	return_left = 0.0
	_zone_left = 0
	_echoes.clear()
	_ultimate_targets.clear()
	_ultimate_return = false
	for volley in _volleys:
		for path: Dictionary in volley.paths:
			path.wall.queue_free()
	_volleys.clear()
	for wave in _waves:
		if is_instance_valid(wave.visual):
			wave.visual.queue_free()
	_waves.clear()
	_dash_hits.clear()
	_marks.clear()
	_clear_anchor()
	_clear_seal()


## Vrai si `enemy` porte la marque de l'Aller-retour (Demain-9).
func is_marked(enemy: Node3D) -> bool:
	return float(_marks.get(enemy.get_instance_id(), -1.0)) >= _clock


## Pose la marque de l'Aller-retour (Paradoxe : cibles d'un écho déclenché par le retour).
func mark(enemy: Node3D) -> void:
	_mark(enemy)


## Point de l'ancre posée, `Vector3.INF` sans ancre (Élan inversé).
func anchor_point() -> Vector3:
	return _anchor if return_left > 0.0 else Vector3.INF


func _return_to_anchor() -> void:
	var start := player.global_position
	anchor_held = false
	var offset := _anchor - start
	offset.y = 0.0
	player.face_direction(offset)
	_step(offset)
	var finish := player.global_position
	return_left = 0.0
	_clear_anchor()
	Audio.play(player._attack_sfx("skill_return", "demain_echo"), finish)
	if player.special_count("unique_anchor_burst") > 0:
		var radius := ItemDB.special_param("unique_anchor_burst", "radius", 2.8)
		_area(start, radius, ItemDB.special_param("unique_anchor_burst", "damage", 30.0), "unique_anchor_burst")
		Fx.ground_hit(player.get_parent(), start, radius, Color(accent, 0.9))
	if start.distance_squared_to(finish) <= 0.01:
		return
	var marked_hit := false
	for enemy in HitQuery.sweep(player.get_world_3d(), start + Vector3.UP * 0.9,
			finish + Vector3.UP * 0.9, 0.85, HitQuery.LAYER_ENEMY, [player]):
		var key := enemy.get_instance_id()
		var bonus := float(skill_data.get("mark_bonus", 34.0)) if float(_marks.get(key, -1.0)) >= _clock else 0.0
		# Contre-temps (audit des héros 2026-12-05, §3.2 n° 4) : le retour interrompt une préparation, quel que soit le recul
		var in_windup: bool = not _combo("counter_time").is_empty() and enemy.has_method("interrupt_windup") \
			and bool(enemy.call("is_winding_up"))
		var landed := _hit(enemy, float(skill_data.get("damage", 38.0)) + bonus, start,
			"retour_marque" if bonus > 0.0 else "retour")
		if landed > 0 and in_windup and bool(enemy.call("interrupt_windup", player)):
			player.combo_cue.emit("counter_time")
		if landed > 0 and bonus > 0.0:
			_marks.erase(key)
			marked_hit = true
	# Paradoxe (audit des héros 2026-12-05, §3.2 n° 1) : le retour qui traverse un écho en attente le déclenche
	var moves: RefCounted = player.get("_moves")
	if moves != null and not _combo("paradox").is_empty():
		moves.call("trigger_paradox", start, finish, float(_combo("paradox").get("damage_ratio", 1.0)))
	if marked_hit:
		player.refund_dash_cooldown(player.stat("runner_dash_refund"))
		# Augment « Boucle temporelle » : le retour marqué rend une part de la recharge de l'Aller-retour
		var loop: float = player.stat("return_skill_refund")
		if loop > 0.0:
			player.refund_skill_cooldown(loop)
		# Augment « Temps rendu » : le retour marqué remplit la réserve de Temps volé
		# (au plus une fois toutes les `passive.return_reserve_icd` s : pas de soin sans fin avec Boucle temporelle)
		if player.stat("return_reserve") > 0.0 and _clock >= _reserve_ready_at:
			_heal_reserve = _heal_capacity()
			_reserve_ready_at = _clock + float(_runner_passive.get("return_reserve_icd", 3.6))
			if _demain_new_fx():
				DemainFx.time_shards(player.get_parent(), finish + Vector3.UP * 0.9, 10, 4.0, 0.3)
			else:
				Fx.ground_hit(player.get_parent(), finish, 1.0, Color(accent, 0.85), 0.25)


func _step(offset: Vector3) -> void:
	var start := player.global_position
	player.move_and_collide(offset)
	player.velocity.x = 0.0
	player.velocity.z = 0.0
	if _demain_new_fx():
		DemainFx.step(player.get_parent(), player, start, player.global_position)
	else:
		Fx.beam(player.get_parent(), start + Vector3.UP * 0.3, player.global_position + Vector3.UP * 0.3, accent, 0.22, 0.2)


func rempart_in_flight(original: Node3D) -> bool:
	for volley in _volleys:
		for path: Dictionary in volley.paths:
			if path.original == original:
				return true
	return false


func rempart_combo(direction: Vector3, step: int, reach: float, attack: Dictionary, impact: Dictionary) -> void:
	var sides := [1] if step == 0 else [0]
	if step == 2:
		sides = [0, 1]
		impact["convergence"] = float(attack["convergence"]) * player.stat("rempart_range_mult")
		impact["radius"] = float(attack["shock_radius"])
	_launch_remparts(direction, reach * player.stat("rempart_range_mult"), sides, impact)
	# Sons propres à Brèche (`heroes/breche.json > sfx`, 2026-11-24) ; sans clé, l'ancien son
	Audio.play(player._attack_sfx("finisher", "breche_lance") if step == 2 else player._attack_sfx("swing", "breche_coup"),
		player.global_position)


func begin_ram() -> void:
	_dash_hits.clear()


## Bélier blindé (audit des héros 2026-12-05, §3.2 n° 2) : un dash en garde consomme la garde et emporte le stock
## (× `armored_ram.stock_mult`). Renvoie le stock emporté (0 hors garde ou sans le combo).
func take_guard_for_ram() -> float:
	var c := _combo("armored_ram")
	if c.is_empty() or guard_left <= 0.0:
		return 0.0
	var stock := stored_impact * float(c.get("stock_mult", 1.0))
	guard_left = 0.0
	stored_impact = 0.0
	_riposte_until = -100.0
	_guard_close()
	return stock


## Ancre de rempart : point de convergence de la Rupture si elle a eu lieu dans les `window_s` dernières secondes,
## sinon `Vector3.INF`.
func rupture_anchor() -> Vector3:
	var c := _combo("rupture_anchor")
	if c.is_empty() or _clock - last_convergence_at > float(c.get("window_s", 0.4)):
		return Vector3.INF
	return last_convergence_point


func ram_segment(start: Vector3, end: Vector3, config: Dictionary) -> void:
	for enemy in HitQuery.sweep(player.get_world_3d(), start + Vector3.UP * 0.85,
			end + Vector3.UP * 0.85, float(config["hit_radius"]), HitQuery.LAYER_ENEMY, [player]):
		if _dash_hits.has(enemy.get_instance_id()):
			continue
		_dash_hits[enemy.get_instance_id()] = true
		if _breche_hit(enemy, {"damage": float(config["damage"]) * player.stat("ram_damage_mult"), "knockback": config["knockback"],
				"tag": "breche_belier"}, start - (end - start).normalized() * 0.25) > 0:
			if _breche_new_fx():
				BrecheFx.ram_hit(player.get_parent(), _floor_point(enemy.global_position), end - start)
			else:
				Fx.ground_hit(player.get_parent(), _floor_point(enemy.global_position), 1.0, Color(accent, 0.85), 0.18)
			Audio.play(player._attack_sfx("impact", "breche_coup"), enemy.global_position)
			player.add_shake(0.28)


## Onde d'arrivée du Bélier ; `stock` = stock de garde emporté par un Bélier blindé, ajouté aux dégâts.
func ram_burst(config: Dictionary, stock := 0.0) -> void:
	_start_wave(_floor_point(player.global_position), float(config["radius"]) * player.stat("ram_wave_mult"), 0.20, {
		"damage": float(config["damage"]) * player.stat("ram_damage_mult") + stock,
		"knockback": config["knockback"], "tag": "belier_blinde" if stock > 0.0 else "dash_attack",
	}, 0.35)
	Audio.play(player._attack_sfx("quake", "breche_coup"), player.global_position)
	Audio.play("breche_shockwave", player.global_position)
	player.add_shake(0.62)


func show_plunge(radius: float) -> void:
	if _breche_new_fx():
		BrecheFx.wave(player.get_parent(), _floor_point(player.global_position), radius, 0.28, 0.68, player.global_position)
		return
	_fault_visual(_floor_point(player.global_position), radius, 0.28, 0.68)


func _launch_remparts(direction: Vector3, reach: float, sides: Array, impact: Dictionary) -> void:
	var model := player.get_node("Body/Model")
	var paths: Array[Dictionary] = []
	var converges := impact.has("convergence")
	var center := _clip_path(player.global_position + Vector3.UP * 0.9,
		player.global_position + Vector3.UP * 0.9 + direction * float(impact.get("convergence", reach)))
	for side: int in sides:
		var original := model.find_child("RempartL" if side == 0 else "RempartR", true, false) as Node3D
		if original == null:
			continue
		var wall := original.duplicate() as Node3D
		player.add_child(wall)
		wall.top_level = true
		wall.global_transform = original.global_transform
		wall.visible = true
		var start := wall.global_position
		var edge := direction.rotated(Vector3.UP, -0.21 if side == 0 else 0.21) if impact.get("skill", false) else direction
		var end := _clip_path(start, center if converges else start + edge * reach)
		if _breche_new_fx():
			BrecheFx.rempart_launch(wall, end - start, impact.get("skill", false), converges)
		var path := {"start": start, "end": end, "previous": start, "wall": wall, "original": original}
		if bool(impact.get("pierce", false)):
			path["hits"] = {}   # Riposte de faille : chaque rempart a son propre registre
		paths.append(path)
	_volleys.append({"paths": paths, "elapsed": 0.0, "hits": {}, "impact": impact, "center": center})


func _clip_path(start: Vector3, end: Vector3) -> Vector3:
	var ray := PhysicsRayQueryParameters3D.create(start, end, 1, [player.get_rid()])
	var obstacle := player.get_world_3d().direct_space_state.intersect_ray(ray)
	return end if obstacle.is_empty() else obstacle["position"] - (end - start).normalized() * 0.08


func _tick_volley(delta: float) -> void:
	for index in range(_volleys.size() - 1, -1, -1):
		var volley := _volleys[index]
		var previous: float = volley.elapsed
		volley.elapsed = previous + delta
		var progress := clampf(float(volley.elapsed) / OUTBOUND, 0.0, 1.0)
		for path: Dictionary in volley.paths:
			var start: Vector3 = path.start
			var end: Vector3 = path.end
			var wall: Node3D = path.wall
			if previous < OUTBOUND:
				var next := start.lerp(end, progress)
				var width := 1.15 if volley.impact.get("skill", false) else 0.76
				for enemy in HitQuery.sweep(player.get_world_3d(), path.previous, next, width,
						HitQuery.LAYER_ENEMY, [player]):
					if _clear_to_enemy(start, enemy):
						_hit_once(enemy, path.get("hits", volley.hits), volley.impact, start, true)
				path.previous = next
			var original: Node3D = path.original
			var back := clampf((float(volley.elapsed) - OUTBOUND) / (VOLLEY_TIME - OUTBOUND), 0.0, 1.0)
			var was := wall.global_position
			wall.global_position = start.lerp(end, progress).lerp(original.global_position, back)
			if _breche_new_fx() and previous < OUTBOUND:
				BrecheFx.rempart_trail(player.get_parent(), was, wall.global_position)
			wall.global_basis = original.global_basis.rotated(Vector3.UP, sin(progress * PI) * (0.28 if original.name == "RempartL" else -0.28))
		if previous < OUTBOUND and progress >= 1.0 and volley.impact.has("convergence"):
			var center := _floor_point(volley.center)
			last_convergence_at = _clock
			last_convergence_point = center
			# Les deux remparts raclent la dalle avant de s'entrechoquer (traces de combat, 2026-12-30)
			var run := center - _floor_point(player.global_position)
			var scar: Dictionary = GroundScars.cfg().get("breche_finisher", {})
			var apart := float(scar.get("apart", 1.2))
			for hand: float in [-1.0, 1.0]:
				GroundScars.cut(player.get_parent(), center - run.normalized() * 1.9 + run.normalized().cross(Vector3.UP) * apart * hand,
					run.rotated(Vector3.UP, hand * deg_to_rad(float(scar.get("converge_deg", 16.0)))), "breche_finisher")
			_start_wave(center, float(volley.impact.radius), 0.19, volley.impact, 0.30, volley.hits)
			# Le son de la convergence est dans `sfx > finisher` (joué au lancer, l'entrechoc arrive 0,16 s après)
			player.add_shake(0.48)
		if volley.elapsed >= VOLLEY_TIME:
			for path: Dictionary in volley.paths:
				path.wall.queue_free()
			_volleys.remove_at(index)


func _start_wave(center: Vector3, radius: float, duration: float, impact: Dictionary,
		fractures: float, hits: Dictionary = {}) -> void:
	var visual: MeshInstance3D = null
	if _breche_new_fx():
		BrecheFx.wave(player.get_parent(), center, radius, duration, fractures, player.global_position)
	else:
		visual = _fault_visual(center, radius, duration, fractures)
	_waves.append({"center": center, "radius": radius, "duration": duration, "elapsed": 0.0,
		"impact": impact, "hits": hits, "visual": visual})


func _tick_waves(delta: float) -> void:
	for index in range(_waves.size() - 1, -1, -1):
		var wave := _waves[index]
		wave.elapsed = minf(float(wave.elapsed) + delta, float(wave.duration))
		var progress := float(wave.elapsed) / float(wave.duration)
		var radius := float(wave.radius) * progress
		var center: Vector3 = wave.center
		for enemy in HitQuery.disc(player.get_world_3d(), center, radius, HitQuery.LAYER_ENEMY, [player]):
			if wave.hits.has(enemy.get_instance_id()):
				continue
			if _clear_to_enemy(center + Vector3.UP * 0.65, enemy):
				_hit_once(enemy, wave.hits, wave.impact, center)
		if progress >= 1.0:
			_waves.remove_at(index)


## `struck` : touche d'un rempart en vol (pas d'une onde) — éclat d'impact AAA et son d'impact du héros.
func _hit_once(enemy: Node3D, hits: Dictionary, impact: Dictionary, origin: Vector3, struck := false) -> void:
	var key := enemy.get_instance_id()
	if hits.has(key):
		return
	hits[key] = true
	if _breche_hit(enemy, impact, origin) <= 0:
		return
	if float(impact.get("stun", 0.0)) > 0.0 and enemy.has_method("stun"):
		enemy.stun(float(impact["stun"]))
	# Force de frappe (revue AAA du 2026-11-25) : chaque rempart qui percute, et la première cible de chaque onde
	if struck or hits.size() == 1:
		var tag := str(impact.get("tag", ""))
		impact_feel(enemy, "ultimate" if tag == "citadelle" else ("heavy" if impact.has("convergence")
			or bool(impact.get("skill", false)) or tag in ["dash_attack", "plunge", "faille_ligne"] else "hit"))
	if struck:
		if _breche_new_fx() and BrecheFx.aaa():
			BrecheFx.rempart_hit(player.get_parent(), _floor_point(enemy.global_position), enemy.global_position - origin,
				impact.get("skill", false) or impact.has("convergence"))
		var sfx: String = player._attack_sfx("impact")
		if sfx != "":
			Audio.play(sfx, enemy.global_position)


func _clear_to_enemy(origin: Vector3, enemy: Node3D) -> bool:
	var target := enemy.global_position + Vector3.UP * 0.65
	return _clip_path(origin, target).is_equal_approx(target)


func _breche_hit(enemy: Node3D, impact: Dictionary, origin: Vector3) -> int:
	var skill: bool = impact.get("skill", false)
	var chain_extra := float(player.stat("skill_damage_mult")) if skill else 1.0
	var damage := float(impact.damage) * chain_extra
	var opts: Dictionary = player._hero_opts({"chain_extra": chain_extra,
		"tag": impact.tag, "type": "faille", "area": skill or impact.has("convergence") or impact.tag == "dash_attack",
		"combo_link": impact.get("combo_link", ""), "is_crit": Combat.roll_crit(player.stat("crit_chance")),
	})
	var landed := Combat.hit(enemy, damage, origin, float(impact.knockback), opts)
	if landed > 0 and not skill:
		player.ranged_attack_connected(enemy)
	return landed


func _fault_visual(center: Vector3, radius: float, duration: float, fractures: float) -> MeshInstance3D:
	var visual := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2.ONE * radius * 2.13
	var material := ShaderMaterial.new()
	material.shader = FAULT_SHADER
	material.set_shader_parameter("violet", accent)
	material.set_shader_parameter("fractures", fractures)
	visual.mesh = plane
	visual.material_override = material
	visual.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var light: OmniLight3D
	if fractures >= 1.0:
		light = OmniLight3D.new()
		light.light_color = accent
		light.light_energy = 2.0
		light.omni_range = radius * 0.85
		visual.add_child(light)
		light.position.y = 0.65
	player.get_parent().add_child(visual)
	visual.global_position = center + Vector3.UP * 0.065
	var tween := visual.create_tween()
	tween.tween_method(func(progress: float) -> void:
		material.set_shader_parameter("progress", progress)
		if light != null:
			light.light_energy = lerpf(2.0, 0.0, progress)
	, 0.0, 1.0, duration)
	tween.tween_callback(visual.queue_free)
	return visual


func _ground_ahead(offset: Vector3) -> Vector3:
	var start := player.global_position + Vector3.UP
	var ray := PhysicsRayQueryParameters3D.create(start, start + offset, 1, [player.get_rid()])
	var collision := player.get_world_3d().direct_space_state.intersect_ray(ray)
	var center: Vector3 = collision.get("position", start + offset)
	return _floor_point(center)


func _floor_point(point: Vector3) -> Vector3:
	var ray := PhysicsRayQueryParameters3D.create(point + Vector3.UP * 0.5, point + Vector3.DOWN * 6.0,
			1, [player.get_rid()])
	return player.get_world_3d().direct_space_state.intersect_ray(ray).get("position", point)


## Zone de compétence : renvoie les ennemis effectivement touchés.
func _area(center: Vector3, radius: float, damage: float, tag: String) -> Array[Node3D]:
	# Sévère (effets refaits le 2026-11-22) : plus d'anneau, chaque appelant joue son effet de braise
	if not _severe_new_fx() and not _breche_new_fx() and not _demain_new_fx():
		Fx.ground_hit(player.get_parent(), center, radius, Color(accent, 0.85), 0.42)
	elif _demain_new_fx():
		DemainFx.echo(player.get_parent(), center, radius)
	var touched: Array[Node3D] = []
	for enemy in HitQuery.disc(player.get_world_3d(), center, radius, HitQuery.LAYER_ENEMY, [player]):
		if _hit(enemy, damage, center, tag) > 0:
			touched.append(enemy)
	return touched


func _hit(enemy: Node3D, damage: float, origin: Vector3, tag: String) -> int:
	# Audit 2026-12-04 point 24 : options du héros (critique, `crit_damage`, esquive lue) comme ses autres coups
	var chain_extra := float(player.call("stat", "skill_damage_mult"))
	return Combat.hit(enemy, damage * chain_extra, origin, 5.0, player._hero_opts({
		"tag": tag, "chain_extra": chain_extra, "type": "feu" if id == "severe" else "faille", "area": tag not in ["retour", "retour_marque"],
		"is_crit": Combat.roll_crit(float(player.call("stat", "crit_chance"))),
	}))


func _show_anchor() -> void:
	_clear_anchor()
	if _demain_new_fx():
		_anchor_shards = DemainFx.anchor(player.get_parent(), _floor_point(_anchor))
		return
	_anchor_fx = MeshInstance3D.new()
	var shape := CapsuleMesh.new()
	shape.radius = 0.105
	shape.height = 0.38
	shape.radial_segments = 12
	_anchor_fx.mesh = shape
	_anchor_fx.material_override = Fx.glow_material(Color(accent, 0.84))
	player.add_child(_anchor_fx)
	_anchor_fx.top_level = true
	_anchor_fx.global_position = _floor_point(_anchor) + Vector3.UP * 0.045
	_anchor_fx.global_rotation = Vector3(PI * 0.5, player.rotation.y, 0)
	_anchor_fx.scale.z = 0.17


func _clear_anchor() -> void:
	if _anchor_shards != null:
		DemainFx.clear_anchor(_anchor_shards)
		_anchor_shards = null
	if is_instance_valid(_anchor_fx):
		_anchor_fx.queue_free()
	_anchor_fx = null


## Vrai pour Sévère quand le rendu « Peint » est actif (effets refaits le 2026-11-22).
func _severe_new_fx() -> bool:
	return id == "severe" and SevereFx.enabled(player)


## Vrai pour Demain-9 quand le rendu « Peint » est actif (effets refaits le 2026-11-22).
func _demain_new_fx() -> bool:
	return id == "demain_9" and DemainFx.enabled(player)


## Vrai pour Brèche quand le rendu « Peint » est actif (effets refaits le 2026-11-22).
func _breche_new_fx() -> bool:
	return id == "breche" and BrecheFx.enabled(player)


func _guard_open() -> void:
	_guard_close()
	var facing: Vector3 = -(player.get("body") as Node3D).global_basis.z if player.get("body") != null else Vector3.FORWARD
	_guard_wall = BrecheFx.guard(player, facing)


func _guard_close() -> void:
	if _guard_wall != null:
		BrecheFx.close_guard(_guard_wall)
		_guard_wall = null


func _show_seal() -> void:
	_clear_seal()
	# Rendu « Peint » ou non, le sceau est un sol brûlé qui fume (SevereFx) : plus d'anneau plat (2026-12-10)
	_seal_scorch = SevereFx.seal_zone(player.get_parent(), _zone, _braise_radius())


func _clear_seal() -> void:
	if _seal_scorch != null:
		SevereFx.free_zone(_seal_scorch)
		_seal_scorch = null
	if is_instance_valid(_zone_fx):
		_zone_fx.queue_free()
	_zone_fx = null
