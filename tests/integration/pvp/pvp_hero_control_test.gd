extends GdUnitTestSuite
## Lot 9 : règles de combat entre héros du Débordement sur de vrais héros, dans la vraie arène (GDD multijoueur-pvp.md
## D3 ; audit d'équilibrage du 2026-12-13, T-13, T-14, T-19, T-23). Ténacité, recul plafonné, invulnérabilité de
## réapparition rompue par une attaque, dash et ultime bornés face aux héros, et rien de changé face aux monstres.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rules := preload("res://src/gameplay/pvp/pvp_combat_rules.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")

## Base d'un coup de monstre de test.
const HIT_BASE := 60.0
## Parts des PV max retirées par un coup de héros de test : lourd (au-dessus du seuil de 4 %) et léger (en dessous).
const HEAVY_SHARE := 0.08
const LIGHT_SHARE := 0.02
## Base de la sonde qui mesure ce qu'un coup de héros retire vraiment à la victime.
const PROBE_BASE := 20.0
## Recul de test au-dessus de tout plafond.
const BIG_KNOCKBACK := 40.0
const RESPAWN_INVULN_S := 2.0

var fixture: RefCounted
var arena: Node
var server: Node
var a: Node3D
var b: Node3D
var cfg: Dictionary
var _tag := 0
var _per_base := 0.0


func before_test() -> void:
	fixture = Fixture.new()
	fixture.call("begin", Fixture.party(1, 1, false), "pvp")
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 2)
	var heroes: Array = server.call("heroes")
	a = heroes[0]
	b = heroes[1]
	cfg = GameData.get_domain("pvp").get("combat", {})
	_calm(b)
	# Sonde : PV retirés par une base connue (échelle PvP, coefficients des héros, armure), pour viser une part de PV
	var before := float(b.get("health"))
	Combat.hit(b, PROBE_BASE, a.global_position, 0.0, {"source": a, "team": "hero", "tag": "lot9_sonde"})
	_per_base = (before - float(b.get("health"))) / PROBE_BASE
	_calm(b)


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")
	HitQuery.pvp_active = false
	PvpHeroCombat.duels_open = true


## Victime neuve : PV pleins, aucun compteur en cours, aucun contrôle récent.
func _calm(hero: Node3D) -> void:
	hero.set("health", float(hero.get("max_health")))
	for key: String in ["_hurt_ticks", "_duel_invuln_ticks", "_spawn_guard_ticks", "_stagger_ticks", "_pvp_wound_ticks"]:
		hero.set(key, 0)
	hero.set("velocity", Vector3.ZERO)
	for meta: String in ["pvp_controls", "pvp_burst", "pvp_salvos", "pvp_ralenti", "pvp_capped_tick"]:
		hero.remove_meta(meta)


## Coup de `a` sur `b` qui retire environ `share` × PV max ; `tag` vide = une action (salve) par coup.
func _hero_hit(knockback := 0.0, share := HEAVY_SHARE, tag := "") -> int:
	_tag += 1
	var base := share * float(b.get("max_health")) / _per_base
	return Combat.hit(b, base, a.global_position, knockback, {"source": a, "team": "hero", "tag": tag if tag != "" else "lot9_%d" % _tag})


func _wait(frames: int) -> void:
	for i in frames:
		await get_tree().physics_frame


func _monster_hit(knockback := 0.0) -> int:
	return Combat.hit(b, HIT_BASE, a.global_position, knockback, {"team": "enemy", "tag": "lot9_monstre"})


func _flat_speed(hero: Node3D) -> float:
	var v: Vector3 = hero.get("velocity")
	return Vector2(v.x, v.z).length()


func _resist() -> float:
	return clampf(float(b.call("stat", "knockback_resist")), 0.0, 0.8)


func test_heavy_hits_spread_over_time_stun_15_8_then_0() -> void:
	assert_int(int(b.get("hurt_stagger_ticks"))).is_equal(15)
	var seen: Array = []
	for i in 3:
		b.set("_stagger_ticks", 0)
		b.set("velocity", Vector3.ZERO)
		assert_int(_hero_hit(BIG_KNOCKBACK)).is_greater(0)
		seen.append(int(b.get("_stagger_ticks")))
		if i < 2:
			await _wait(20)   # coups espacés d'un tiers de seconde, pas dans la même image
	assert_array(seen).is_equal([15, 8, 0])
	# immunisée, la victime est quand même repoussée : recul plafonné (F-P5), sans étourdissement
	assert_float(_flat_speed(b)).is_equal_approx(17.0 * (1.0 - _resist()), 0.01)
	# aucun coup de héros ne donne d'invulnérabilité de coup (i_frames_global à 0)
	assert_int(int(b.get("_hurt_ticks"))).is_equal(0)
	assert_int(int(b.get("_duel_invuln_ticks"))).is_equal(0)


func test_light_hit_only_hurts_and_attack_goes_on() -> void:
	b.call("_start_attack")
	assert_bool(bool(b.get("is_attacking"))).is_true()
	var before := float(b.get("health"))
	assert_int(_hero_hit(BIG_KNOCKBACK, LIGHT_SHARE)).is_greater(0)
	assert_float(float(b.get("health"))).is_less(before)
	assert_bool(bool(b.get("is_attacking"))).is_true()
	assert_int(int(b.get("_stagger_ticks"))).is_equal(0)
	assert_float(_flat_speed(b)).is_equal_approx(0.0, 0.001)
	assert_bool(b.has_meta("pvp_controls")).is_false()   # aucun cran de Ténacité consommé


func test_heavy_hit_stops_the_attack() -> void:
	b.call("_start_attack")
	assert_bool(bool(b.get("is_attacking"))).is_true()
	assert_int(_hero_hit(0.0, HEAVY_SHARE)).is_greater(0)
	assert_bool(bool(b.get("is_attacking"))).is_false()
	assert_int(int(b.get("_stagger_ticks"))).is_equal(15)


func test_immune_victim_keeps_attacking_under_heavy_hits() -> void:
	_hero_hit()
	_hero_hit()
	b.set("_stagger_ticks", 0)
	b.call("_start_attack")
	assert_bool(bool(b.get("is_attacking"))).is_true()
	assert_int(_hero_hit()).is_greater(0)
	assert_bool(bool(b.get("is_attacking"))).is_true()
	assert_int(int(b.get("_stagger_ticks"))).is_equal(0)


func test_a_volley_counts_as_one_control() -> void:
	# trois paquets lourds du même tir (même étiquette) : un seul cran ; l'action suivante est le 2e contrôle (8 ticks)
	for i in 3:
		assert_int(_hero_hit(0.0, HEAVY_SHARE, "lot9_volee")).is_greater(0)
	assert_int(int(b.get("_stagger_ticks"))).is_equal(15)
	assert_int((b.get_meta("pvp_controls") as Array).size()).is_equal(1)
	b.set("_stagger_ticks", 0)
	_hero_hit()
	assert_int(int(b.get("_stagger_ticks"))).is_equal(8)


func test_hero_knockback_is_scaled_and_capped() -> void:
	assert_int(_hero_hit(BIG_KNOCKBACK)).is_greater(0)
	assert_float(_flat_speed(b)).is_equal_approx(17.0 * (1.0 - _resist()), 0.01)
	_calm(b)
	assert_int(_hero_hit(10.0)).is_greater(0)
	assert_float(_flat_speed(b)).is_equal_approx(6.0 * (1.0 - _resist()), 0.01)


func test_spawn_invulnerability_breaks_when_hero_attacks() -> void:
	b.call("respawn", b.global_position, RESPAWN_INVULN_S)
	assert_int(int(b.get("_duel_invuln_ticks"))).is_equal(roundi(float(cfg["spawn_invuln_s"]) * 60.0))
	assert_bool(bool(b.call("is_invulnerable_to_heroes"))).is_true()
	assert_int(_hero_hit()).is_equal(0)
	# Act : le héros réapparu attaque
	b.call("_start_attack")
	# Assert : plus aucune invulnérabilité, ni face aux héros ni face aux monstres
	assert_bool(bool(b.call("is_invulnerable_to_heroes"))).is_false()
	assert_int(int(b.get("_hurt_ticks"))).is_equal(0)
	assert_int(_hero_hit()).is_greater(0)


func test_spawn_invulnerability_holds_without_attack() -> void:
	b.call("respawn", b.global_position, RESPAWN_INVULN_S)
	await get_tree().physics_frame
	await get_tree().physics_frame
	assert_int(_hero_hit()).is_equal(0)
	assert_int(_monster_hit()).is_equal(0)
	assert_int(int(b.get("_spawn_guard_ticks"))).is_greater(0)


func test_dash_protects_from_heroes_only_its_first_ticks() -> void:
	var limit := int(cfg["dash_invuln_ticks"])
	b.set("is_dashing", true)
	b.set("_dash_age_ticks", limit - 1)
	assert_int(_hero_hit()).is_equal(0)
	b.set("_dash_age_ticks", limit)
	# face aux monstres, tout le dash protège toujours
	assert_int(_monster_hit()).is_equal(0)
	assert_int(_hero_hit()).is_greater(0)
	b.set("is_dashing", false)


func test_dash_strike_is_hit_by_heroes_not_by_monsters() -> void:
	b.set("_special_kind", "dash")
	b.set("_strike_ticks_left", 5)
	assert_int(_monster_hit()).is_equal(0)      # PvE : la percée reste invulnérable
	assert_int(_hero_hit()).is_greater(0)       # PvP : l'attaque en dash est une attaque
	b.set("_strike_ticks_left", 0)


## Données d'ultime de test posées sur une copie (les données partagées du héros ne sont pas modifiées).
func _set_ultimate(windup: float, invulnerability: float) -> void:
	var hero_data: Dictionary = (b.get("hero") as Dictionary).duplicate(true)
	var ult: Dictionary = hero_data.get("ultimate", {})
	ult["windup"] = windup
	ult["invulnerability"] = invulnerability
	hero_data["ultimate"] = ult
	b.set("hero", hero_data)


func test_ultimate_windup_protects_from_heroes_only_at_its_start() -> void:
	_set_ultimate(1.0, 3.0)
	b.set("_ult_windup_ticks", 60)        # tout début de la préparation
	assert_int(_hero_hit()).is_equal(0)
	b.set("_ult_windup_ticks", 60 - 17)   # 18e tick : dernier tick protégé (0,3 s)
	assert_int(_hero_hit()).is_equal(0)
	b.set("_ult_windup_ticks", 60 - 18)   # borne passée : vulnérable aux héros, pas aux monstres
	assert_int(_monster_hit()).is_equal(0)
	assert_int(_hero_hit()).is_greater(0)
	b.set("_ult_windup_ticks", -1)


func test_real_ultimate_release_bounds_the_tail_against_heroes() -> void:
	# préparation dans la borne (0,3 s) : 0,1 s de plus face aux héros, 0,2 s face aux monstres
	_set_ultimate(0.3, 0.5)
	b.call("_release_ultimate")
	assert_int(int(b.get("_duel_invuln_ticks"))).is_equal(6)
	assert_int(int(b.get("_hurt_ticks"))).is_equal(12)
	_calm(b)
	# préparation plus longue que la borne (0,6 s) : aucune seconde fenêtre face aux héros au départ du coup
	_set_ultimate(0.6, 1.4)
	b.call("_release_ultimate")
	assert_int(int(b.get("_duel_invuln_ticks"))).is_equal(0)
	assert_int(int(b.get("_hurt_ticks"))).is_equal(48)
	assert_int(_hero_hit()).is_greater(0)


func test_passive_effects_do_not_break_spawn_invulnerability() -> void:
	b.call("respawn", b.global_position, RESPAWN_INVULN_S)
	# paquet d'un effet passif (écho de dash, onde d'objet) : le joueur n'a pas attaqué
	b.call("_damage_area", b.global_position, 1.0, 5.0, 0.0, "dash_echo")
	b.call("_hero_opts")
	assert_int(int(b.get("_spawn_guard_ticks"))).is_greater(0)
	assert_int(_hero_hit()).is_equal(0)


func test_skill_breaks_spawn_invulnerability_only_when_it_fires() -> void:
	b.call("respawn", b.global_position, RESPAWN_INVULN_S)
	b.set("_skill_cooldown_left", 5.0)
	b.call("_use_skill")   # refusée (en recharge) : rien ne change
	assert_int(int(b.get("_spawn_guard_ticks"))).is_greater(0)
	b.set("_skill_cooldown_left", 0.0)
	b.call("_use_skill")
	assert_int(int(b.get("_spawn_guard_ticks"))).is_equal(0)
	assert_bool(bool(b.call("is_invulnerable_to_heroes"))).is_false()


func test_ultimate_start_breaks_spawn_invulnerability() -> void:
	b.call("respawn", b.global_position, RESPAWN_INVULN_S)
	b.call("_begin_ultimate", -1, false)
	assert_int(int(b.get("_spawn_guard_ticks"))).is_equal(0)
	assert_int(int(b.get("_duel_invuln_ticks"))).is_equal(0)


func test_item_slow_is_halved_after_a_control_and_takes_no_tenacity() -> void:
	var fx: RefCounted = a.get("_pvp_fx")
	# victime fraîche : épisode entier, borné par la sortie de P-Ralenti (1,2 s = 72 ticks)
	fx.call("_slow", b, 0.0, 0, 0.2, 120)
	var fresh: Dictionary = b.get_meta("pvp_ralenti")
	assert_int(int(fresh["end"]) - int(fresh["start"])).is_equal(72)
	assert_bool(b.has_meta("pvp_controls")).is_false()
	# le ralentissement n'a pris aucun cran : le premier coup lourd étourdit en entier
	_hero_hit()
	assert_int(int(b.get("_stagger_ticks"))).is_equal(15)
	_hero_hit()
	# victime immunisée aux étourdissements : le ralentissement passe encore, à moitié durée
	b.remove_meta("pvp_ralenti")
	fx.call("_slow", b, 0.0, 0, 0.2, 120)
	var later: Dictionary = b.get_meta("pvp_ralenti")
	assert_int(int(later["end"]) - int(later["start"])).is_equal(36)
	assert_int((b.get_meta("pvp_controls") as Array).size()).is_equal(2)


func test_guard_break_pushes_even_an_immune_hero() -> void:
	# `a` immunisé (deux contrôles récents) à portée de `b`, dont la Garde brisée se déclenche au 3e coup reçu
	a.set_meta("pvp_controls", [PvpHeroCombat.match_tick(a), PvpHeroCombat.match_tick(a)])
	a.global_position = b.global_position + Vector3(1.5, 0.0, 0.0)
	a.set("velocity", Vector3.ZERO)
	await _wait(2)
	var fx: RefCounted = b.get("_pvp_fx")
	for i in 3:
		fx.call("_guard_blow", 100 + i)
	var v: Vector3 = a.get("velocity")
	var resist := clampf(float(a.call("stat", "knockback_resist")), 0.0, 0.8)
	assert_float(Vector2(v.x, v.z).length()).is_equal_approx(8.4 * (1.0 - resist), 0.01)   # K 14 × 0,6
	a.remove_meta("pvp_controls")


func test_closed_breach_means_no_duel() -> void:
	PvpHeroCombat.duels_open = false
	var before := float(b.get("health"))
	assert_int(_hero_hit(BIG_KNOCKBACK)).is_equal(0)
	assert_float(float(b.get("health"))).is_equal(before)
	assert_bool(b.has_meta("pvp_controls")).is_false()
	assert_float(_flat_speed(b)).is_equal_approx(0.0, 0.001)
	PvpHeroCombat.duels_open = true


func test_second_wind_protects_from_heroes_for_its_pvp_duration() -> void:
	b.call("_second_wind")
	assert_int(int(b.get("_duel_invuln_ticks"))).is_equal(roundi(float(cfg["last_breath_invuln_s"]) * 60.0))
	assert_int(int(b.get("_hurt_ticks"))).is_greater(int(b.get("_duel_invuln_ticks")))


func test_monster_hits_keep_pve_rules_in_a_pvp_match() -> void:
	var base := int(b.get("hurt_stagger_ticks"))
	for i in 3:
		_calm(b)
		b.set("_spawn_guard_ticks", 0)
		assert_int(_monster_hit(BIG_KNOCKBACK)).is_greater(0)
		# ni Ténacité ni plafond de recul : étourdissement entier, recul entier, invulnérabilité de coup du PvE
		assert_int(int(b.get("_stagger_ticks"))).is_equal(base)
		assert_float(_flat_speed(b)).is_equal_approx(BIG_KNOCKBACK * (1.0 - _resist()), 0.01)
		assert_int(int(b.get("_hurt_ticks"))).is_equal(int(b.get("hurt_iframes_ticks")))
	assert_bool(b.has_meta("pvp_controls")).is_false()
	# T-19 : l'invulnérabilité de coup d'un monstre ne protège pas d'un héros (compteurs séparés)
	assert_bool(bool(b.call("is_invulnerable"))).is_true()
	assert_int(_hero_hit()).is_greater(0)


func test_blink_shows_protection_against_heroes_not_monsters() -> void:
	# frappé par un monstre : protégé des monstres, pas des héros → ne clignote pas
	assert_int(_monster_hit()).is_greater(0)
	assert_int(int(b.get("_hurt_ticks"))).is_greater(0)
	assert_int(int(b.call("blink_ticks"))).is_equal(0)
	# réapparition : protégé des héros → clignote, jusqu'à ce qu'il attaque
	b.call("respawn", b.global_position, RESPAWN_INVULN_S)
	assert_int(int(b.call("blink_ticks"))).is_equal(120)
	b.call("_start_attack")
	assert_int(int(b.call("blink_ticks"))).is_equal(0)


func test_frozen_guest_hero_still_runs_down_its_protection() -> void:
	b.call("respawn", b.global_position, RESPAWN_INVULN_S)
	b.set("net_hold", true)
	await _wait(10)
	b.set("net_hold", false)
	assert_int(int(b.get("_duel_invuln_ticks"))).is_between(105, 112)   # 120 moins une dizaine de ticks, malgré le gel


func test_hit_swallowed_by_the_cap_gives_feedback_once() -> void:
	# vide le plafond par seconde (40 % des PV max), puis un coup de plus : 0 dégât mais une gerbe « plafond »
	for i in 2:
		assert_int(_hero_hit(0.0, 0.3)).is_greater(0)   # 25 % retenus puis 15 % : plafond de 40 % atteint
	assert_bool(b.has_meta("pvp_capped_tick")).is_false()
	assert_int(_hero_hit(0.0, 0.2)).is_equal(0)
	assert_bool(b.has_meta("pvp_capped_tick")).is_true()
	var first := int(b.get_meta("pvp_capped_tick"))
	assert_int(_hero_hit(0.0, 0.2)).is_equal(0)
	assert_int(int(b.get_meta("pvp_capped_tick"))).is_equal(first)   # pas de gerbe à chaque paquet


# --- Lot 9 v2, groupe 5 : Puissance, PV flottants, jauge d'ultime, soins, Second souffle, dash ---

func _lost_by(share: float) -> float:
	_calm(b)
	_hero_hit(0.0, share)
	return float(b.get("max_health")) - float(b.get("health"))


func test_power_adds_bonuses_instead_of_multiplying_them() -> void:
	# T-01 : +1,0 (add) et ×2 (mult) sur les dégâts de `a` → ×2,2 face à un héros (×3,5 en PvE)
	var plain := _lost_by(0.02)
	var block: RefCounted = a.get("stat_block")
	block.call("add_modifier", &"damage_mult", "add", 1.0, "lot9_test")
	block.call("add_modifier", &"damage_mult", "mult", 2.0, "lot9_test")
	var boosted := _lost_by(0.02)
	block.call("remove_source", "lot9_test")
	assert_float(boosted / plain).override_failure_message("rapport %f (attendu 2,2)" % (boosted / plain)).is_equal_approx(2.2, 0.02)


func test_tiny_packets_remove_their_exact_share_of_health() -> void:
	# T-21 : dix paquets de 0,4 % des PV max retirent 4 %, pas dix fois 1 PV
	var max_health := float(b.get("max_health"))
	for i in 10:
		assert_int(_hero_hit(0.0, 0.004)).is_equal(1)   # l'entier affiché reste au moins 1
	assert_float((max_health - float(b.get("health"))) / max_health).is_equal_approx(0.04, 0.002)


func test_ultimate_gauge_follows_health_share_on_both_sides() -> void:
	# T-15 : la victime perd 40 % de ses PV face à un héros → +10 points, l'attaquant +10
	(b.get("_ult") as RefCounted).call("set_charge", 0.0)
	(a.get("_ult") as RefCounted).call("set_charge", 0.0)
	for i in 2:
		_hero_hit(0.0, 0.2)
	assert_float(float(b.get("_ult").get("charge"))).is_equal_approx(10.0, 0.3)
	assert_float(float(a.get("_ult").get("charge"))).is_equal_approx(10.0, 0.3)


func test_heals_are_halved_for_four_seconds_after_a_hero_hit() -> void:
	# T-20
	assert_float(float(b.call("pvp_heal_mult"))).is_equal(1.0)
	_monster_hit()
	assert_float(float(b.call("pvp_heal_mult"))).is_equal(1.0)   # un monstre ne blesse pas les soins
	_calm(b)
	_hero_hit()
	assert_float(float(b.call("pvp_heal_mult"))).is_equal_approx(0.5, 0.0001)
	assert_int(int(b.get("_pvp_wound_ticks"))).is_equal(240)
	b.set("_pvp_wound_ticks", 0)
	assert_float(float(b.call("pvp_heal_mult"))).is_equal(1.0)


func test_second_wind_recharges_by_hero_kill_or_time_not_by_monsters() -> void:
	b.call("_second_wind")
	assert_int(int(b.get("_breath_kills_left"))).is_equal(1)
	assert_int(int(b.get("_breath_pvp_ready_tick")) - PvpHeroCombat.match_tick(b)).is_equal(7200)   # 120 s
	# élimination d'un héros adverse : rechargé
	b.call("on_enemy_killed", a)
	assert_int(int(b.get("_breath_kills_left"))).is_equal(0)
	# délai écoulé : rechargé
	b.call("_second_wind")
	b.set("_breath_pvp_ready_tick", PvpHeroCombat.match_tick(b))
	await _wait(2)
	assert_int(int(b.get("_breath_kills_left"))).is_equal(0)
	# nouvelle vie : prêt
	b.call("_second_wind")
	b.call("respawn", b.global_position, RESPAWN_INVULN_S)
	assert_int(int(b.get("_breath_kills_left"))).is_equal(0)


func test_dash_cooldown_keeps_a_pvp_floor() -> void:
	var block: RefCounted = b.get("stat_block")
	block.call("add_modifier", &"dash_cooldown_mult", "mult", 0.1, "lot9_test")
	var base := float(b.get("dash_cooldown"))
	var in_pvp := float(b.call("_dash_cooldown_total"))
	var team: String = b.get("pvp_team")
	b.set("pvp_team", "")
	var in_pve := float(b.call("_dash_cooldown_total"))
	b.set("pvp_team", team)
	block.call("remove_source", "lot9_test")
	assert_float(in_pvp).is_equal_approx(maxf(in_pve, 0.6 * base), 0.0001)
	assert_float(in_pvp).is_greater_equal(0.6 * base - 0.0001)


func test_death_keeps_three_quarters_of_the_ultimate_gauge() -> void:
	(b.get("_ult") as RefCounted).call("set_charge", 80.0)
	b.call("_die")
	assert_float(float(b.get("_ult").get("charge"))).is_equal_approx(60.0, 0.001)


func test_breche_guard_reduces_less_against_heroes() -> void:
	# Brèche en garde : ×0,4 face à un héros (pvp.json), ×0,25 face à un monstre (fiche du héros)
	var breche: Node3D = b if str(b.get("hero_id")) == "breche" else a
	var other: Node3D = a if breche == b else b
	assert_str(str(breche.get("hero_id"))).is_equal("breche")
	var DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")
	var from_hero := DamagePacket.make(10.0, other.global_position)
	from_hero.source = other
	from_hero.team = "hero"
	var from_monster := DamagePacket.make(10.0, other.global_position)
	from_monster.team = "enemy"
	var open_hero := float(breche.call("incoming_multiplier", from_hero))
	var open_monster := float(breche.call("incoming_multiplier", from_monster))
	breche.get("_roster_kit").set("guard_left", 1.0)
	assert_float(float(breche.call("incoming_multiplier", from_hero)) / open_hero).is_equal_approx(0.4, 0.0001)
	assert_float(float(breche.call("incoming_multiplier", from_monster)) / open_monster).is_equal_approx(0.25, 0.0001)
	breche.get("_roster_kit").set("guard_left", 0.0)
