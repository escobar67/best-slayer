extends RefCounted
## Dégâts reçus par le héros (`on_damage` ajouté en partie 4 : PV, Second souffle, Bastion, légendaires
## `_item_fx.on_damage_taken`, garde, recul, étourdissement) : profil lu par Combat, multiplicateur
## (garde, mutateurs, Mur d'acier), esquive au dernier moment (`hero_controller.json > read_dodge`), Second
## souffle et soin de riposte (Cape du Dernier Souffle), mort du héros.
## Sorti de `player.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24, partie 2) : l'état
## (`health`, `_dead`, `_read_ticks`, `_riposte_left`…) reste sur le héros, lu et écrit ici par `_h` ; les
## dégâts restent décidés par l'autorité (`Combat.apply`). Le héros garde des relais (`combat_profile`,
## `incoming_multiplier`, `on_hit_evaded`, `_front_block`, `_second_wind`, `_riposte_heal`, `_die`…).
##
## Exemple (fait par Combat par le héros) :
##   var hurt := HeroHurt.new(hero)
##   var profile := hurt.combat_profile()   # armure, résistances, invulnérabilité

const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const GameData := preload("res://src/core/game_data.gd")
const Fx := preload("res://src/core/fx.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")
const HeroMoves := preload("res://src/gameplay/player/hero_moves.gd")
const ImpactSparks := preload("res://src/vfx/impact_sparks.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")
const PvpRules := preload("res://src/gameplay/pvp/pvp_combat_rules.gd")

## Le héros (`player.gd`) : son état est lu et écrit ici.
var _h: CharacterBody3D


func _init(host: CharacterBody3D = null) -> void:
	_h = host


## Appelé par `Combat.apply` (serveur seulement) quand un coup est ignoré parce que le héros est invulnérable.
## Un vrai coup ennemi évité pendant le dash (ou la ruée invulnérable qui le prolonge) est « lu », une fois par dash :
## le dash redevient prêt peu après la fin du dash en cours et le prochain coup est renforcé (GDD Contrôleur du héros,
## Player Fantasy). Aucun ralenti : le multijoueur partage le temps.
func on_hit_evaded(packet: RefCounted) -> void:
	var cfg: Dictionary = _h._read_cfg()
	if _h._dead or not bool(cfg.get("enabled", false)):
		return
	var dodging: bool = _h.is_dashing or (_h._strike_ticks_left > 0 and _h._special_kind == "dash")
	if not HeroKit.is_read_dodge(dodging, _h._read_this_dash, packet.soft):
		return
	_h._read_this_dash = true
	var dash_left: float = float(_h._dash_ticks_left) / _h.TICKS_PER_SECOND if _h.is_dashing else 0.0
	var floor_extra := float(GameData.get_domain("hero_controller").get("dash", {}).get("cooldown_min_extra_seconds", 0.25))
	_h._dash_cooldown_left = HeroKit.read_dodge_cooldown(_h._dash_cooldown_left, dash_left,
		float(cfg.get("refill_after_dash_seconds", 0.25)), floor_extra)
	_h._read_ticks = _h._cooldown_ticks(float(cfg.get("empowered_seconds", 1.5)))
	_h._read_spent = false
	_h.read_dodge.emit()
	_h.combo_cue.emit("esquive_lue")
	var color := Color(str(cfg.get("flash_color", "#ffd25a")))
	_h._flash(color, float(cfg.get("flash_strength", 1.0)))
	Audio.play(str(cfg.get("sound", "esquive_lue")), _h.global_position)
	# Éclat or de part et d'autre du buste, en travers du dash (jamais un cercle au sol : leçon du 2026-11-22)
	var sp: Dictionary = cfg.get("sparks", {})
	var side: Vector3 = _h._dash_direction.cross(Vector3.UP)
	if side.length() < 0.1:
		side = Vector3.RIGHT
	for s in [-1.0, 1.0]:
		ImpactSparks.spawn(_h.get_parent(), _h.global_position + Vector3(0.0, 1.1, 0.0), side * s + Vector3(0.0, 0.6, 0.0),
			color, int(float(sp.get("count", 14)) * 0.5), float(sp.get("speed", 7.5)), float(sp.get("life", 0.32)),
			float(sp.get("size", 1.0)))


## Le coup renforcé a touché `target` : étincelles or sur la première cible, bonus retiré au tick suivant.
func spend_read_dodge(target: Object) -> void:
	if _h._read_spent:
		return
	_h._read_spent = true
	var cfg: Dictionary = _h._read_cfg()
	var hs: Dictionary = cfg.get("hit_sparks", {})
	if target is Node3D and is_instance_valid(target):
		# Gerbes sur les côtés et vers le haut : vers l'avant, la cible elle-même les cacherait à la caméra
		var at: Vector3 = (target as Node3D).global_position + Vector3(0.0, 1.0, 0.0)
		var side := (at - _h.global_position).cross(Vector3.UP).normalized()
		if side.length() < 0.1:
			side = Vector3.RIGHT
		for s in [-1.0, 1.0]:
			ImpactSparks.spawn(_h.get_parent(), at, side * s + Vector3(0.0, 0.8, 0.0), Color(str(cfg.get("flash_color", "#ffd25a"))),
				int(float(hs.get("count", 10)) * 0.5), float(hs.get("speed", 8.0)), float(hs.get("life", 0.28)),
				float(hs.get("size", 1.0)))


## Profil lu par Combat.apply (armure en points, résistances par type, invulnérabilités).
func combat_profile() -> Dictionary:
	var profile := {"armor": _h.stat("armor"), "resist": StatCatalog.resistances(_h.stat_block),
			"invulnerable": _h.is_invulnerable(), "dead": _h._dead, "team": "hero"}
	if _h.pvp_team != "":
		profile["invulnerable_duel"] = invulnerable_to_heroes()   # lu par Combat.apply pour un coup de héros adverse
	return profile


## Débordement (lot 9, GDD D3 ; `pvp.json > combat`) : vrai si un héros adverse ne peut pas toucher ce héros. Les
## invulnérabilités face aux monstres (`is_invulnerable`) ne changent pas ; face aux héros : dash limité à
## `dash_invuln_ticks`, attaque en dash selon `dash_strike_invulnerable`, préparation d'ultime limitée à
## `ult_invuln_windup_max_s`, et le compteur `_duel_invuln_ticks` (réapparition, Second souffle, fin d'ultime).
func invulnerable_to_heroes() -> bool:
	if _h.hub_mode or _h.net_absent or _h._dead or (_h.replica and _h._net_invulnerable) or _h._duel_invuln_ticks > 0:
		return true
	var cfg: Dictionary = GameData.get_domain("pvp").get("combat", {})
	if _h._strike_ticks_left > 0 and _h._special_kind == "dash":
		return bool(cfg.get("dash_strike_invulnerable", false))
	if _h.is_dashing and PvpRules.dash_invulnerable(_h._dash_age_ticks, cfg):
		return true
	# Estoc chargé : ses premiers ticks invulnérables restent ceux du PvE (aucune clé PvP ne les borne)
	if _h._strike_ticks_left > 0 and _h._strike_ticks_left > _h._lunge_invuln_above and _h._lunge_invuln_above >= 0:
		return true
	if _h._ult_windup_ticks >= 0:
		var u: Dictionary = _h.hero.get("ultimate", {})
		var windup := float(u.get("windup", 0.3))
		var elapsed: int = _h._sec_to_ticks(windup) - _h._ult_windup_ticks
		return elapsed < int(PvpRules.ult_invuln_ticks(windup, float(u.get("invulnerability", 0.5)), cfg, int(_h.TICKS_PER_SECOND))[0])
	return false


## Multiplicateur des dégâts reçus : garde, `damage_taken_mult`, Mur d'acier.
func incoming_multiplier(packet: RefCounted) -> float:
	# « damage_taken_mult » : dégâts subis (mutateur Sang Chaud, GDD Mutateurs F3)
	var guard: float = _h._roster_kit.guard_multiplier() if _h._roster_kit else 1.0
	if guard < 1.0 and PvpHeroCombat.is_duel(packet, _h):
		# Débordement : la garde de Brèche réduit moins face à un héros (`guard_damage_mult` de `pvp.json`)
		guard = float(GameData.get_domain("pvp").get("combat", {}).get("guard_damage_mult", guard))
	return guard * _h.stat("damage_taken_mult") * front_block(packet) \
		* _h._pvp_fx.incoming_multiplier(packet)   # Pacte de sang (objet PvP)


## Mur d'acier (Brèche, clic maintenu) : multiplicateur des dégâts d'un coup venu de face pendant la charge.
func front_block(packet: RefCounted) -> float:
	if not _h.is_charging() or not (_h.hero.get("combos", {}) as Dictionary).get("charge", {}).has("front_block"):
		return 1.0
	# Seuls les coups d'un ennemi sont parés : pas les dégâts sur la durée ni les pièges du décor. Les orbes des tireurs
	# (`projectile`, sans source : le tireur peut être mort) sont des coups d'ennemi venus de face (audit 2026-12-04, point 22)
	if packet.soft:
		return 1.0
	var enemy_shot: bool = packet.tag == "projectile" and packet.team == "enemy"
	if not enemy_shot and (packet.source == null or not is_instance_valid(packet.source)):
		return 1.0
	var c: Dictionary = _h.hero["combos"]["charge"]
	return HeroMoves.front_block_multiplier(_h.global_position, _h.aim_forward(),
		packet.origin, float(c.get("front_half_angle_deg", 70.0)), float(c.get("front_block", 0.6)))


## Mort du héros : tout coup, ruée, plongée, lame et préparation d'ultime s'arrête, puis signal `died`.
func die() -> void:
	_h._entrance_lock_ticks = 0
	_h._cam_rig.cancel_cast()
	_h._dead = true
	Audio.play_voice("hero_death", _h.global_position, _h.hero_id)   # réplique de mort (R10, vide tant qu'aucune voix n'est livrée)
	_h._moves.cancel(true)
	_h._clear_combo_flags()
	_h._air_cast_left = 0
	# Tous les héros (audit 2026-11-13) : tué en pleine plongée, le héros réapparaissait en frappant le sol
	_h._plunging = false
	_h._plunge_recover = 0
	if _h.hero_id == "breche":
		_h.is_dashing = false
		_h._ram_armed = false
	# Tous les héros (audit 2026-12-04, point 21) : tué pendant un coup ou une ruée (Estoc chargé, attaque en dash), le
	# héros reprenait ce coup à sa réapparition
	_h._cancel_attack()
	_h._strike_ticks_left = 0
	if _h._roster_kit:
		_h._roster_kit.reset()
	_h._ult_windup_left = -1.0
	if _h.pvp_team != "":
		# Débordement : la mort ne garde qu'une part de la jauge d'ultime (`ult_keep_on_death`)
		_h._ult.set_charge(float(_h._ult.charge) * float(GameData.get_domain("pvp").get("combat", {}).get("ult_keep_on_death", 1.0)))
	for b in _h._boomerangs:
		if is_instance_valid(b):
			b.queue_free()
	_h._boomerangs.clear()
	_h.body.visible = true
	_h.died.emit()
	# Mort propre à chaque héros : vrai clip de squelette (HeroEntrance, 2026-11-25). Sans données, le clip de mort du
	# modèle joué par l'animateur (signal `died`). Le corps n'est plus jamais aplati.
	if _h._entrance != null:
		_h._entrance.call("play", "death")


## Second souffle (Cape du Dernier Souffle) : 1 PV, invulnérabilité courte, onde qui repousse, puis riposte
## pendant laquelle chaque coup porté soigne. La cape se réarme après `recharge_kills` kills (special_params).
func second_wind() -> void:
	_h.health = 1.0
	_h.health_changed.emit(_h.health, _h.max_health)
	_h._hurt_ticks = _h._sec_to_ticks(ItemDB.special_param("last_breath", "invuln", 1.5))
	if _h.pvp_team != "":
		# Débordement (F-P8, lot 9) : face aux héros, le Second souffle protège `last_breath_invuln_s` seulement
		_h._duel_invuln_ticks = _h._sec_to_ticks(float(GameData.get_domain("pvp").get("combat", {}).get("last_breath_invuln_s", 0.75)))
	_h._riposte_left = ItemDB.special_param("last_breath", "riposte_time", 4.0)
	_h._riposte_healed = 0.0
	_h._breath_kills_left = int(ItemDB.special_param("last_breath", "recharge_kills", 30.0))
	if _h.pvp_team != "":
		# Débordement (F-P8) : rechargé par une élimination de héros ou après `last_breath_recharge_s`, pas par les monstres
		_h._breath_kills_left = 1
		_h._breath_pvp_ready_tick = PvpHeroCombat.match_tick(_h) + _h._sec_to_ticks(
			float(GameData.get_domain("pvp").get("combat", {}).get("last_breath_recharge_s", 120.0)))
	var radius := ItemDB.special_param("last_breath", "burst_radius", 4.0)
	for enemy in HitQuery.disc(_h.get_world_3d(), _h.global_position, radius, HitQuery.LAYER_ENEMY, [_h]):
		Combat.hit(enemy, ItemDB.special_param("last_breath", "burst_damage", 15.0), _h.global_position,
			ItemDB.special_param("last_breath", "burst_knockback", 16.0), _h._hero_opts({"area": true, "tag": "second_souffle"}))
	_h._flash(Color(1.0, 0.85, 0.3))
	Fx.ground_hit(_h.get_parent(), _h.global_position, radius, Color(1.0, 0.85, 0.3, 0.9))
	Fx.pillar(_h.get_parent(), _h.global_position, Color(1.0, 0.85, 0.3), 1.6, 9.0, 0.8)
	_h.add_shake(0.8)
	_h.combo_cue.emit("second_wind")


## Débordement : le Second souffle utilisé redevient prêt (élimination d'un héros ou délai écoulé). Éclair doré bref.
func rearm_second_wind() -> void:
	_h._breath_pvp_ready_tick = -1
	if _h._breath_kills_left <= 0:
		return
	_h._breath_kills_left = 0
	_h._flash(Color(1.0, 0.85, 0.3))
	_h.combo_cue.emit("second_wind_ready")


## Débordement : recharge du Second souffle par le temps (tick de partie).
func tick_second_wind() -> void:
	if PvpHeroCombat.match_tick(_h) >= _h._breath_pvp_ready_tick:
		rearm_second_wind()


## Vrai si le Second souffle peut encore sauver ce héros : en PvP, `last_breath_per_life` à 0 le désactive.
func second_wind_ready() -> bool:
	if _h.special_count("last_breath") <= 0 or _h._breath_kills_left > 0:
		return false
	return _h.pvp_team == "" or int(GameData.get_domain("pvp").get("combat", {}).get("last_breath_per_life", 1)) >= 1


## Soin de riposte : une part des dégâts infligés, plafonnée par riposte à `riposte_heal_cap` × PV max.
func riposte_heal(dealt: float) -> void:
	var cap: float = ItemDB.special_param("last_breath", "riposte_heal_cap", 0.5) * _h.max_health
	var amount: float = HeroKit.riposte_heal(dealt, ItemDB.special_param("last_breath", "riposte_heal", 0.6),
		cap - _h._riposte_healed, _h.max_health - _h.health) * _h.pvp_heal_mult()
	if amount <= 0.0:
		return
	_h._riposte_healed += amount
	_h.health += amount
	_h.health_changed.emit(_h.health, _h.max_health)


## Option « Plafond de dégâts » (questionnaire 2026-12-13 : comparer au 0,6 s d'invulnérabilité après coup) : la perte de PV est
## plafonnée par fenêtre glissante (`hero_controller.json > damage_cap`) au lieu d'une longue invulnérabilité.
func cap_enabled() -> bool:
	return bool(_h._setting_gameplay("damage_cap", false)) and bool(GameData.get_domain("hero_controller").get("damage_cap", {}).get("enabled", false))


## Ticks d'invulnérabilité après un coup : 36 par défaut, `damage_cap.iframes_ticks` (court) avec l'option de plafond.
func iframes_ticks() -> int:
	if cap_enabled():
		return int(GameData.get_domain("hero_controller")["damage_cap"].get("iframes_ticks", 12))
	return _h.hurt_iframes_ticks


## Dégâts retenus après le plafond (inchangés sans l'option ou pour une brûlure « douce »).
func capped_damage(dmg: float, soft: bool) -> float:
	if soft or dmg <= 0.0 or not cap_enabled():
		return dmg
	if _cap_window == null:
		_cap_window = (load("res://src/gameplay/pvp/pvp_combat_rules.gd") as GDScript).BurstWindow.new()
	var cfg: Dictionary = GameData.get_domain("hero_controller")["damage_cap"]
	var rules := {"hero_burst_cap_per_s": float(cfg.get("cap_share_per_s", 0.4)), "hero_burst_window_ticks": int(cfg.get("window_ticks", 60))}
	return _cap_window.admit(dmg, Engine.get_physics_frames(), _h.max_health, rules)


var _cap_window: RefCounted


## Vrai si le coup reçu n'interrompt PAS l'attaque en cours : le héros attaque, la super-armure est active et la source
## n'est ni un boss ni un type d'ennemi de la liste `interrupters` (Tank, Pétard). Source inconnue = coupe (prudence).
static func keeps_attack(attacking: bool, source: Node, cfg: Dictionary) -> bool:
	if not attacking or not bool(cfg.get("enabled", false)):
		return false
	if source == null or not is_instance_valid(source):
		return false
	if bool(cfg.get("bosses_interrupt", true)) and source.is_in_group("boss"):
		return false
	var id = source.get("enemy_id")
	return id != null and not (cfg.get("interrupters", []) as Array).has(str(id))


## Appelé par Combat.apply avec les dégâts finaux (entiers) : PV, recul, réactions.
func on_damage(final: int, packet: RefCounted) -> void:
	# Égide (super rare d'armure, `item_behaviors.gd`) : le bouclier absorbe d'abord ce qu'il peut
	# Débordement : entre héros, les PV vraiment retirés sont flottants (`fractional_health`), pas l'entier affiché
	var duel_hit := PvpHeroCombat.is_duel(packet, _h)
	var dmg: float = _h._item_fx.absorb(PvpHeroCombat.exact_damage(packet) if duel_hit else float(final))
	dmg = _h._pvp_fx.absorb(dmg)   # boucliers d'objets PvP (P-Bouclier)
	dmg = capped_damage(dmg, bool(packet.soft))
	var from: Vector3 = packet.origin
	var knockback: float = packet.knockback
	var soft: bool = packet.soft
	if _h.pvp_team == "":
		_h._ult.take_damage(dmg)
	else:
		# Débordement (audit du 2026-12-13 §4.4) : jauge par part de PV perdue face à un héros, gain PvE réduit sinon ;
		# P-Soins : un coup de héros réduit les soins pendant `heal_wound_time_s`
		var pvp_cfg: Dictionary = GameData.get_domain("pvp").get("combat", {})
		if duel_hit:
			_h._ult.add(PvpRules.ult_points(dmg, _h.max_health, float(pvp_cfg.get("ult_gain_per_hp_share_taken", 0.04))))
			if not soft:
				_h._pvp_wound_ticks = _h._sec_to_ticks(float(pvp_cfg.get("heal_wound_time_s", 4.0)))
		else:
			_h._ult.take_damage(dmg * float(pvp_cfg.get("ult_monster_gain_mult", 1.0)))
	# Légendaire « Cape du Dernier Souffle » (Second souffle) : le coup mortel laisse à 1 PV et ouvre une riposte
	if _h.health - dmg <= 0.0 and second_wind_ready():
		_h._second_wind()
		return
	var health_before: float = _h.health
	_h.health = maxf(_h.health - dmg, 0.0)
	_h.health_changed.emit(_h.health, _h.max_health)
	if not soft and _h.health > 0.0:
		_h._try_bulwark_pulse()
	_h._item_fx.on_damage_taken(dmg, packet, health_before)   # Carapace d'épines, Cœur de titan
	_h._pvp_fx.on_damage_taken(float(final), packet, health_before)   # objets PvP (Bouclier de Rancune, Pari…)
	if _h._roster_kit and _h._roster_kit.guard_left > 0.0:
		# Audit des héros 2026-12-05 : le stock part du coup reçu avant la garde et l'armure (`packet.base`),
		# sinon plus Brèche avait d'armure, moins elle stockait
		# `guard_stock_uses_unscaled` : entre héros, le stock part du dégât avant l'échelle PvP (sinon il s'effondre)
		var unscaled: bool = not duel_hit or bool(GameData.get_domain("pvp").get("combat", {}).get("guard_stock_uses_unscaled", true))
		_h._roster_kit.store_impact(maxf(float(packet.base), dmg) if unscaled else dmg, soft, packet.source)
		Audio.play(_h._attack_sfx("parry", "shield_block"), _h.global_position)
		if _h.health <= 0.0:
			_h._die()
		return
	if _h._front_block(packet) < 1.0:
		# Mur d'acier : le coup de face est encaissé sans recul ni étourdissement, la charge continue
		Audio.play("shield_block", _h.global_position)
		_h._flash(Color(0.62, 0.32, 1.0))
		if _h.health <= 0.0:
			_h._die()
		return
	if soft:
		_h._flash(Color(1.0, 0.5, 0.1))
		if _h.health <= 0.0:
			_h._die()
		return
	# Super-armure du combo (questionnaire 2026-12-13) : en plein enchaînement, seuls les ennemis listés
	# (`hero_controller.json > super_armor > interrupters`) et les boss coupent l'attaque ; les autres blessent sans interrompre
	if keeps_attack(_h.is_attacking, packet.source, GameData.get_domain("hero_controller").get("super_armor", {})):
		_h._hurt_ticks = iframes_ticks()
		_h._flash(Color(1.0, 0.15, 0.1))
		Audio.play("hurt", _h.global_position)
		_h.add_shake(Feedback.trauma("hurt") * 0.5)
		if _h.health <= 0.0:
			_h._die()
		return
	var dir := _h.global_position - from
	dir.y = 0.0
	var stagger: int = _h.hurt_stagger_ticks
	var interrupt := true
	var duel := duel_hit
	if duel:
		# Débordement (lot 9, GDD D3) : Ténacité (F-P4), recul ×`knockback_mult` plafonné (F-P5), pas d'invulnérabilité
		# de coup entre héros (`i_frames_global`) ; le compteur des monstres (`_hurt_ticks`) n'est pas touché
		var combat: Dictionary = GameData.get_domain("pvp").get("combat", {})
		var salvo: Object = packet.get_meta("pvp_salvo", null)
		var control := PvpHeroCombat.hit_control(_h, stagger, knockback, dmg, PvpHeroCombat.match_tick(_h), salvo)
		_h._duel_invuln_ticks = maxi(_h._duel_invuln_ticks, int(combat.get("i_frames_global", 0)))
		if bool(control["light"]):
			# Coup léger : dégâts, éclair blanc (le rouge est réservé au corps à corps des monstres), son et un court
			# gel de la victime (`pvp.json > combat > duel_light_hitstop_ms`) ; ni recul, ni étourdissement, ni attaque coupée
			_h._flash(duel_flash_color())
			Audio.play("hurt", _h.global_position)
			_h.add_shake(Feedback.trauma("hurt") * float(combat.get("duel_light_shake_share", 0.35)))
			_h._hit_stop(int(combat.get("duel_light_hitstop_ms", 45)))
			if _h.health <= 0.0:
				_h._die()
			return
		stagger = int(control["stagger"])
		knockback = float(control["knockback"])
		interrupt = bool(control["interrupt"])
	else:
		_h._hurt_ticks = iframes_ticks()
		if _h.pvp_team != "" and not bool(GameData.get_domain("pvp").get("combat", {}).get("monster_iframes_separate", true)):
			_h._duel_invuln_ticks = maxi(_h._duel_invuln_ticks, _h._hurt_ticks)
	_h.apply_knockback(dir, knockback)   # entre héros : recul plafonné, même sur une victime immunisée (F-P5)
	if not duel or stagger > 0:
		_h.velocity.y = 3.0
		_h.apply_stagger(stagger)
	if interrupt:
		_h._cancel_attack()
		_h._moves.cancel()
	_h._flash(duel_flash_color() if duel else Color(1.0, 0.15, 0.1))
	Audio.play("hurt", _h.global_position)
	_h.add_shake(Feedback.trauma("hurt"))
	_h._hit_stop(Feedback.ms("hurt"))
	_h.hurt.emit(from, knockback)
	if _h.health <= 0.0:
		_h._die()


## Éclair d'un coup reçu d'un héros adverse (PvP) : blanc chaud, jamais le rouge du corps à corps des monstres
## (`pvp.json > combat > duel_flash_color`).
static func duel_flash_color() -> Color:
	return Color(str(GameData.get_domain("pvp").get("combat", {}).get("duel_flash_color", "#FFF1DC")))
