extends RefCounted
## Ultime du héros (Tempête dévorante du Fantassin, et départ commun des ultimes du roster) : charge de la jauge
## par les coups portés, refus et départ (préparation, visuels, arrêt ou bond), libération (lames de la Tempête,
## Ressac d'acier, Tempête d'Emprise) ; le kit du roster (`roster_kit.gd`) joue l'ultime des autres héros.
## Sorti de `player.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24, partie 2) : l'état
## (`_ult`, `_ult_windup_ticks`, `_hurt_ticks`…) reste sur le héros, lu et écrit ici par `_h`. Le héros garde des
## relais (`_use_ultimate`, `_begin_ultimate`, `_release_ultimate`, `_on_hit_landed_for_ult`) pour le pas, la
## prédiction, les signaux de Combat et les tests.
##
## Exemple (fait par `player.gd`) :
##   var ult := HeroUltimate.new(hero)   # dès la création du héros
##   ult.use()                            # appui sur la touche d'ultime (refusé si la jauge n'est pas pleine)

const BoomerangScript := preload("res://src/gameplay/player/boomerang.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Fx := preload("res://src/core/fx.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const HitRegistry := preload("res://src/gameplay/combat/hit_registry.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")
const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")
const SevereFx := preload("res://src/vfx/severe_fx.gd")
const BrecheFx := preload("res://src/vfx/breche_fx.gd")
const DemainFx := preload("res://src/vfx/demain_fx.gd")
const GameData := preload("res://src/core/game_data.gd")
const PvpRules := preload("res://src/gameplay/pvp/pvp_combat_rules.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")

## Le héros (`player.gd`) : son état est lu et écrit ici.
var _h: CharacterBody3D


func _init(host: CharacterBody3D = null) -> void:
	_h = host


## F2 : +gain_hit par ennemi touché par ce héros (combo, compétence, zones), sauf les coups de l'ultime.
## Combat n'émet `hit_landed` que sur le serveur : la jauge est tenue par l'autorité (TR-heros-002).
func on_hit_landed(packet: RefCounted, target: Object) -> void:
	if packet.source == _h and not _h._dead and target != _h:
		if _h.pvp_team == "":
			_h._ult.gain_hit(packet.tag)
		elif not (packet.tag in _h._ult.ultimate_tags):
			# Débordement (audit du 2026-12-13 §4.4) : face à un héros, 1 point par tranche de PV max retirée ; sur les
			# monstres, le gain du PvE × `ult_monster_gain_mult`
			var combat: Dictionary = GameData.get_domain("pvp").get("combat", {})
			if PvpHeroCombat.is_duel(packet, target):
				_h._ult.add(PvpRules.ult_points(PvpHeroCombat.exact_damage(packet), float(target.get("max_health")),
					float(combat.get("ult_gain_per_hp_share_dealt", 0.04))))
			else:
				_h._ult.gain_scaled("hit", float(combat.get("ult_monster_gain_mult", 1.0)))
		# Seul un coup qui a vraiment reçu le bonus dépense l'esquive lue (audit 2026-12-04 point 24)
		if _h._read_ticks > 0 and packet.empowered:
			_h._spend_read_dodge(target)
		if _h._riposte_left > 0.0:
			_h._riposte_heal(float(packet.final_damage))


## Appui sur l'ultime : refusé par `HeroKit.ultimate_refusal` (jauge, préparation, verrous), sinon lancé.
func use() -> void:
	if HeroKit.ultimate_refusal(_h._kit_state({"gauge_full": _h._ult.is_full(), "casting": _h._ult_windup_left >= 0.0,
			"locked": _h._breche_locked() or _h._demain_casting() or (_h.hero_id in ["breche", "severe", "demain_9"] and (_h.is_dashing or _h._plunging or _h._strike_ticks_left > 0))})) != HeroKit.OK:
		return
	begin(-1, true)


## Départ de l'ultime (préparation, visuels, arrêt ou bond). `windup_ticks` < 0 : la préparation des données du héros ;
## sinon celle qui reste (héros prédit qui apprend par l'accusé que l'hôte a lancé l'ultime, E19). `hop` : le bond du
## Fantassin (sans lui pour un départ tardif : le rejeu de l'accusé a déjà donné la vitesse de l'hôte).
func begin(windup_ticks: int, hop: bool) -> void:
	var u: Dictionary = _h.hero.get("ultimate", {})
	_h._moves.cancel()   # l'ultime part : charge et piqué s'arrêtent
	_h._ult.consume()
	_h._ult_local_at = _h._sim_tick
	_h.break_spawn_guard()   # lancer l'ultime est une attaque (P-Réapparition, PvP)
	_h._ult_windup_left = float(u.get("windup", 0.3))
	if windup_ticks >= 0:
		_h._ult_windup_ticks = windup_ticks
	_h.ultimate_windup.emit(_h._ult_windup_left)
	_h._cam_rig.start_cast(_h._ult_windup_left)
	_h._cancel_attack()
	Audio.play(_h._attack_sfx("ult_windup", "ultimate"), _h.global_position)
	Audio.play_voice("hero_ult", _h.global_position, _h.hero_id)   # réplique d'ultime (R10, vide tant qu'aucune voix n'est livrée)
	if _h.hero_id == "severe":
		_h.velocity.x = 0.0
		_h.velocity.z = 0.0
		_h._roster_kit.crescents.charge_ultimate()
	elif _h.hero_id == "breche":
		_h.velocity.x = 0.0
		_h.velocity.z = 0.0
		_h._squash(Vector3(1.12, 0.84, 1.12))
	elif _h.hero_id == "demain_9":
		_h.velocity.x = 0.0
		_h.velocity.z = 0.0
		_h.special_attack.emit("demain_ultimate_windup")
	else:
		if hop:
			_h.velocity.y = 5.0
		_h._squash(Vector3(0.8, 1.3, 0.8))
	# Brèche en rendu AAA : éclat ivoire-améthyste sombre (ni violet Faille, ni blanc : l'ivoire pur blanchissait tout son corps).
	# 2026-12-08 : coupé par défaut (`hero_light > body_flash_on_ultimate`) : c'est l'effet de l'ultime qui éclaire, pas le corps
	if bool(_h._hero_light().get("body_flash_on_ultimate", true)):
		_h._flash(BrecheFx.GEM.lerp(BrecheFx.LIGHT, 0.4).darkened(0.55) if _h.hero_id == "breche" and BrecheFx.enabled(_h) and BrecheFx.aaa() else Roster.COLORS[_h.hero_id])
	# L'énergie autour du héros est aspirée dans son arme juste avant le coup (2026-12-30, energy_draw.gd)
	_h._hit_fx.draw_ultimate_energy(_h._ult_windup_left)
	# Montée en charge : les fissures turquoise s'embrasent, colonne d'énergie autour du héros
	if _h.hero_id == "severe" and SevereFx.enabled(_h):
		SevereFx.crown_windup(_h.get_parent(), _h.global_position, float(u.get("windup", 0.3)),
			_h.aim_forward())
	elif _h.hero_id == "breche" and BrecheFx.enabled(_h):
		BrecheFx.citadel_windup(_h.get_parent(), _h.global_position, float(u.get("windup", 0.3)),
			_h.aim_forward())
	elif _h.hero_id == "demain_9" and DemainFx.enabled(_h):
		DemainFx.ultimate_windup(_h, float(u.get("windup", 0.3)))
	elif _h.hero_id == "fantassin" and FantassinFx.enabled(_h):
		FantassinFx.ult_windup(_h.get_parent(), _h.global_position, int(u.get("blades", 8)),
			float(FantassinFx.cfg().get("ultimate", {}).get("windup_radius", 1.3)), float(u.get("windup", 0.3)) + 0.1,
			BoomerangScript._blade_mesh(), BoomerangScript._energy_material(0.8))
	else:
		if _h.hero_id != "severe":
			Fx.ring(_h.get_parent(), _h.global_position, 1.6, Color(Roster.COLORS[_h.hero_id], 0.9), float(u.get("windup", 0.3)))
		Fx.pillar(_h.get_parent(), _h.global_position, Color(Roster.COLORS[_h.hero_id], 0.7), 0.6, 4.5, float(u.get("windup", 0.3)) + 0.15)


## Fin de la préparation : l'ultime frappe (kit du roster, ou Tempête dévorante du Fantassin).
func release() -> void:
	var u: Dictionary = _h.hero.get("ultimate", {})
	_h._cam_rig.release_cast()
	_h._hurt_ticks = maxi(_h._hurt_ticks, _h._sec_to_ticks(float(u.get("invulnerability", 0.5)) - float(u.get("windup", 0.3))))
	if _h.pvp_team != "":
		# Débordement (P-Ult, lot 9) : face aux héros, invulnérabilité totale bornée (`ult_invuln_total_max_s`)
		var after: int = PvpRules.ult_invuln_ticks(float(u.get("windup", 0.3)), float(u.get("invulnerability", 0.5)),
			GameData.get_domain("pvp").get("combat", {}), int(_h.TICKS_PER_SECOND))[1]
		_h._duel_invuln_ticks = maxi(_h._duel_invuln_ticks, after)
	if _h._roster_kit:
		_h._roster_kit.ultimate(_h.aim_forward())
		if _h.hero_id == "severe" and SevereFx.enabled(_h):
			SevereFx.crown_release(_h.get_parent(), _h.global_position, _h.aim_forward(),
				float(u.get("half_angle_deg", 33.0)))
		elif _h.hero_id == "breche" and BrecheFx.enabled(_h):
			pass   # l'onde de la Citadelle porte déjà tout l'effet (pics, déchirures, éclats)
		elif _h.hero_id == "demain_9" and DemainFx.enabled(_h):
			DemainFx.ultimate_release(_h)
		else:
			Fx.pillar(_h.get_parent(), _h.global_position, Roster.COLORS[_h.hero_id], 0.9, 8.0, 0.6)
			Fx.nova(_h.get_parent(), _h.global_position, 4.5, Roster.COLORS[_h.hero_id], 8)
		_h.add_shake(0.6)
		_h.ultimate_used.emit()
		if _h.hero_id == "demain_9" and not _h._roster_kit.ultimate_travelling():
			_h.special_attack.emit("demain_ultimate_land")
		if _h.hub_mode:
			_h.add_ult_charge(_h.ult_max())
		return
	# Objet « Tempête élargie » (pièce `ultimate` du Fantassin, GDD R8) : lames supplémentaires
	var storm_bonus := 1.0 + (ItemDB.special_param("storm_rust", "damage_bonus", 0.5) if _h.special_count("storm_rust") > 0 else 0.0)
	var count: int = int(u.get("blades", 8)) + _h.special_count("storm_blades") * int(ItemDB.special_param("storm_blades", "blades_add", 4.0))
	for i in count:
		var dir := Vector3.FORWARD.rotated(Vector3.UP, TAU * float(i) / float(count))
		var start := _h.global_position + Vector3(0.0, 1.1, 0.0) + dir * 0.8
		spawn_storm_blade(u, start, dir, storm_bonus)
	if _h.special_count("storm_undertow") > 0:
		spawn_storm_undertow(u, storm_bonus)
	# Légendaire « Tempête d’Emprise » : la lame est prête aussitôt, et les éclats ne rechargent pas la jauge un moment
	if _h.special_count("storm_rust") > 0:
		_h._skill_cooldown_left = 0.0
		_h._burst_gain_lock_ticks = _h._sec_to_ticks(ItemDB.special_param("storm_rust", "burst_gain_lock", 5.0))
	if _h._attack_sfx("ult_release") != "":
		Audio.play(_h._attack_sfx("ult_release"), _h.global_position)
	if FantassinFx.enabled(_h):
		FantassinFx.ult_release(_h.get_parent(), _h.global_position, count)
	else:
		Fx.ground_hit(_h.get_parent(), _h.global_position, 4.0, Color(_h.HERO_ENERGY, 0.95))
		Fx.ground_hit(_h.get_parent(), _h.global_position, 7.0, Color(0.75, 0.96, 1.0, 0.5), 0.45)   # onde de choc pâle
		Fx.pillar(_h.get_parent(), _h.global_position, _h.HERO_ENERGY, 0.9, 8.0, 0.6)
		Fx.nova(_h.get_parent(), _h.global_position, 5.0, _h.HERO_ENERGY, 8)
	_h.add_shake(0.6)
	_h._hit_stop(Feedback.ms("ultimate"))
	_h.ultimate_used.emit()
	if _h.hub_mode:
		_h.add_ult_charge(_h.ult_max())


## Lame de la Tempête partie de `start` vers `direction` (`power` × dégâts) ; avec `convergence_hits`, rappelée aussitôt.
func spawn_storm_blade(config: Dictionary, start: Vector3, direction: Vector3, power: float,
		convergence_hits: RefCounted = null) -> void:
	var blade := BoomerangScript.new()
	blade.thrower = _h
	blade.direction = direction
	blade.damage = float(config.get("damage", 18.0)) * _h.stat("skill_damage_mult") * power
	blade.chain_extra = _h.stat("skill_damage_mult")
	blade.max_distance = float(config.get("distance", 9.0))
	blade.knockback = float(config.get("knockback", 5.0))
	blade.from_ult = true
	blade.convergence_hits = convergence_hits
	_h.get_parent().add_child(blade)
	blade.global_position = start
	if convergence_hits != null:
		blade.recall()


## Légendaire « Ressac d’acier », refait après l'audit des héros (2026-12-05) : lames à pleine puissance, bonus de la
## Tempête d’Emprise compris (`storm_bonus`), elles arrachent l'Emprise, et le ressac aspire les ennemis du cercle
## vers le héros (`pull_force`, boss exclus) pour regrouper la meute.
func spawn_storm_undertow(config: Dictionary, storm_bonus := 1.0) -> void:
	var count := int(ItemDB.special_param("storm_undertow", "blades", 4.0))
	var radius := ItemDB.special_param("storm_undertow", "radius", 6.0)
	var power := ItemDB.special_param("storm_undertow", "damage_ratio", 0.65) * storm_bonus
	var pull := ItemDB.special_param("storm_undertow", "pull_force", 0.0)
	var hits := HitRegistry.new()
	var center := _h.global_position + Vector3.UP * 1.1
	if pull > 0.0:
		for enemy in HitQuery.disc(_h.get_world_3d(), _h.global_position, radius, HitQuery.LAYER_ENEMY, [_h]):
			if enemy.has_method("pull_toward"):
				enemy.pull_toward(_h.global_position, pull)
	for i in count:
		var outward := Vector3.FORWARD.rotated(Vector3.UP, TAU * (float(i) + 0.5) / float(count))
		var query := PhysicsRayQueryParameters3D.create(center, center + outward * radius, 1)
		var wall := _h.get_world_3d().direct_space_state.intersect_ray(query)
		var start: Vector3 = wall["position"] - outward * 0.2 if not wall.is_empty() else query.to
		if start.distance_squared_to(center) > 1.0:
			spawn_storm_blade(config, start, -outward, power, hits)
