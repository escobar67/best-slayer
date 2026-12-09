extends GdUnitTestSuite
## Augments revus le 2026-11-13 branchés sur le combat (design/audits/augments-2026-11-13/revue.md) :
## Cape du Dernier Souffle (Second souffle), Parade parfaite, Citadelle chargée, Braise contenue, Soufflet ardent,
## Premier pas, Boucle temporelle, Trois temps, Tempête d’Emprise, Tranche dévorante, plancher du Sablier.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const GameData := preload("res://src/core/game_data.gd")
const Hub := preload("res://src/levels/hub/hub.tscn")
const Menu := preload("res://src/ui/main_menu.tscn")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Faucheur := preload("res://src/gameplay/enemies/enemy.tscn")
const SevereCrescents := preload("res://src/gameplay/player/severe_crescents.gd")

var _root: Node3D
var _previous_hero: String


func before_test() -> void:
	_previous_hero = MatchSettings.hero
	_root = Node3D.new()
	add_child(_root)


func after_test() -> void:
	MatchSettings.hero = _previous_hero
	_root.queue_free()
	await get_tree().process_frame


func _practice(id: String, distance: float) -> Array:
	var menu := Menu.instantiate()
	_root.add_child(menu)
	menu._select_hero(id)
	var hub := Hub.instantiate()
	_root.add_child(hub)
	var hero: CharacterBody3D = hub.player
	hero.set_physics_process(false)
	var dummy := get_tree().get_first_node_in_group("training_dummy") as Node3D
	dummy.global_position = hero.global_position + Vector3.FORWARD * distance
	await get_tree().physics_frame
	await get_tree().physics_frame
	return [hero, dummy]


func _special(hero: Node, id: String, special: String) -> void:
	hero.add_item({"id": id, "special": special})


func _catalog_card(id: String) -> Dictionary:
	for item: Dictionary in ItemDB.data()["items"]:
		if item["id"] == id:
			return item
	return {}


func test_fantassin_undertow_spawns_inward_blades_from_the_edge() -> void:
	var hero: Node3D = (await _practice("fantassin", 2.0))[0]
	hero.add_item(_catalog_card("storm_undertow"))
	hero._release_ultimate()
	var blades := []
	for node: Node in hero.get_parent().get_children():
		if node.get("convergence_hits") != null:
			blades.append(node)
	assert_int(blades.size()).is_equal(4)
	for blade: Node3D in blades:
		assert_bool(blade.get("convergence_hits") == blades[0].get("convergence_hits")).is_true()
		assert_bool(bool(blade.get("_returning"))).is_true()
		assert_float(blade.global_position.distance_to(hero.global_position)).is_greater(2.0)


## Refonte du légendaire (audit des héros 2026-12-05) : lames à pleine puissance, et le ressac aspire la meute.
func test_fantassin_undertow_blades_hit_at_full_power_and_pull_the_pack_inward() -> void:
	# Arrange : un Faucheur à 4 m, dans le cercle du ressac
	var hero: Node3D = (await _practice("fantassin", 30.0))[0]
	var enemy := Faucheur.instantiate() as CharacterBody3D
	_root.add_child(enemy)
	enemy.set_physics_process(false)
	enemy.global_position = hero.global_position + Vector3(4.0, 0.0, 0.0)
	await get_tree().physics_frame
	await get_tree().physics_frame
	hero.add_item(_catalog_card("storm_undertow"))
	# Act
	hero._release_ultimate()
	# Assert : aspiré vers le héros, et chaque lame du ressac vaut une lame de Tempête
	var inward: Vector3 = hero.global_position - enemy.global_position
	assert_float(inward.dot(enemy.get("_knockback"))).is_greater(0.0)
	var full := float(hero.hero["ultimate"]["damage"]) * float(hero.stat("skill_damage_mult"))
	for node: Node in hero.get_parent().get_children():
		if node.get("convergence_hits") != null:
			assert_float(float(node.get("damage"))).is_equal_approx(full, 0.001)


func test_breche_inverse_citadel_delays_the_outgoing_wave() -> void:
	var scene := await _practice("breche", 2.5)
	var hero: Node = scene[0]
	var dummy: Node = scene[1]
	var tags: Array[String] = []
	dummy.struck.connect(func(packet: RefCounted) -> void: tags.append(str(packet.tag)))
	var enemy := Faucheur.instantiate() as CharacterBody3D
	_root.add_child(enemy)
	enemy.set_physics_process(false)
	enemy.global_position = hero.global_position + Vector3(2.0, 0.0, -1.5)
	await get_tree().physics_frame
	await get_tree().physics_frame
	hero.add_item(_catalog_card("citadel_gravity"))
	hero._release_ultimate()
	var inward: Vector3 = hero.global_position - enemy.global_position
	assert_float(inward.dot(enemy.get("_knockback"))).is_greater(0.0)
	enemy.set("_knockback", Vector3.ZERO)
	enemy.add_to_group("boss")
	enemy.call("pull_toward", hero.global_position, 16.0)
	assert_vector(enemy.get("_knockback")).is_equal(Vector3.ZERO)
	var kit: RefCounted = hero._roster_kit
	kit.tick(0.2)
	assert_int(dummy._last).is_equal(0)
	kit.tick(0.3)
	kit.tick(0.8)
	assert_array(tags).contains(["citadelle"])


## Refonte du légendaire (audit des héros 2026-12-05) : il attire hors du rayon de la Citadelle, puis la vague
## étourdit au lieu de disperser le groupe.
func test_breche_inverse_citadel_pulls_from_beyond_its_radius_and_stuns_without_knockback() -> void:
	# Arrange : un Faucheur à 1,3 × le rayon de la Citadelle, hors de la vague
	var scene := await _practice("breche", 30.0)
	var hero: Node = scene[0]
	var radius := float(GameData.load_json("res://assets/data/heroes/breche.json")["ultimate"]["distance"])
	var enemy := Faucheur.instantiate() as CharacterBody3D
	_root.add_child(enemy)
	enemy.set_physics_process(false)
	enemy.global_position = hero.global_position + Vector3(radius * 1.3, 0.0, 0.0)
	enemy.set("ai_phase", enemy.Phase.MOVE)
	enemy.set("max_health", 1000.0)
	enemy.set("health", 1000.0)
	await get_tree().physics_frame
	await get_tree().physics_frame
	hero.add_item(_catalog_card("citadel_gravity"))
	# Act : libération, puis on rapproche l'ennemi comme l'aurait fait l'attraction
	hero._release_ultimate()
	var inward: Vector3 = hero.global_position - enemy.global_position
	assert_float(inward.dot(enemy.get("_knockback"))).is_greater(0.0)
	enemy.set("_knockback", Vector3.ZERO)
	enemy.global_position = hero.global_position + Vector3(1.5, 0.0, 0.0)
	await get_tree().physics_frame
	var kit: RefCounted = hero._roster_kit
	for i in 12:
		kit.tick(0.1)
	# Assert : touché, étourdi, pas repoussé
	assert_float(float(enemy.get("health"))).is_less(float(enemy.get("max_health")))
	assert_int(int(enemy.get("ai_phase"))).is_equal(int(enemy.Phase.STUNNED))
	assert_float((enemy.get("_knockback") as Vector3).length()).is_less(0.01)


func test_severe_crown_ignites_and_bursts_beneath_a_target() -> void:
	var scene := await _practice("severe", 4.0)
	var hero: Node = scene[0]
	var dummy: Node = scene[1]
	var tags: Array[String] = []
	dummy.struck.connect(func(packet: RefCounted) -> void: tags.append(str(packet.tag)))
	hero.add_item(_catalog_card("crown_pyres"))
	hero._release_ultimate()
	var kit: RefCounted = hero._roster_kit
	for i in 30:
		kit.tick(0.02)
	assert_array(tags).contains(["couronne"])
	assert_array(tags).not_contains(["bûcher"])
	for i in 35:
		kit.tick(0.02)
	assert_int(tags.count("bûcher")).is_equal(1)


## Refonte du légendaire (audit des héros 2026-12-05) : un ennemi pris dans deux bûchers est touché par les deux.
func test_severe_crown_pyres_each_hit_an_enemy_standing_in_both() -> void:
	# Arrange : deux bûchers à 2,4 m l'un de l'autre, la cible entre les deux
	var scene := await _practice("severe", 30.0)
	var hero: Node = scene[0]
	var dummy: Node3D = scene[1]
	var tags: Array[String] = []
	dummy.struck.connect(func(packet: RefCounted) -> void: tags.append(str(packet.tag)))
	hero.add_item(_catalog_card("crown_pyres"))
	var kit: RefCounted = hero._roster_kit
	var spot: Vector3 = hero.global_position + Vector3(0.0, 0.0, -6.0)
	dummy.global_position = spot
	await get_tree().physics_frame
	kit._pyres_remaining = 2
	# Act
	kit._plant_crown_pyre(spot + Vector3(1.2, 0.0, 0.0))
	kit._plant_crown_pyre(spot - Vector3(1.2, 0.0, 0.0))
	for i in 40:
		kit.tick(0.02)
	# Assert
	assert_int(tags.count("bûcher")).is_equal(2)


## Refonte du légendaire (audit des héros 2026-12-05) : la seconde vague de Double couronne pose 3 braises.
func test_severe_double_crown_echo_wave_lays_three_embers() -> void:
	# Arrange
	var scene := await _practice("severe", 3.0)
	var hero: Node = scene[0]
	var dummy: Node3D = scene[1]
	hero.add_item(_catalog_card("couronne_echo_mult_legendaire"))
	var kit: RefCounted = hero._roster_kit
	kit._crown_echo_wave = true
	# Act : une touche de la vague d'écho
	kit._crescent_hit(dummy, SevereCrescents.ULTIMATE_HIT, hero.global_position)
	# Assert
	assert_int(kit.braise_count(dummy)).is_equal(int(hero.hero["ultimate"]["echo_braises"]))


## Refonte du légendaire (audit des héros 2026-12-05) : le Point zéro se referme sur le dernier écho (ici loin du
## point d'incantation) et rejoue la moitié des dégâts nominaux de l'ultime.
func test_demain_zero_point_closes_on_the_last_echo_and_replays_half_the_ultimate() -> void:
	# Arrange : le mannequin à 6 m, hors du rayon du Point zéro autour du point d'incantation
	var scene := await _practice("demain_9", 6.0)
	var hero: Node = scene[0]
	var dummy: Node = scene[1]
	var zero: Array[float] = []
	dummy.struck.connect(func(packet: RefCounted) -> void:
		if str(packet.tag) == "point_zero":
			zero.append(float(packet.base)))
	var origin: Vector3 = hero.global_position
	hero.add_item(_catalog_card("zero_point"))
	# Act
	hero._release_ultimate()
	var kit: RefCounted = hero._roster_kit
	for i in 60:
		kit.tick(0.04)
	# Assert : retour au point d'incantation, une explosion sur la cible, la moitié des 4 appuis + 4 échos
	var u: Dictionary = hero.hero["ultimate"]
	var pool := float(u["damage"]) * 2.0 * float(u["strikes"])
	assert_vector(hero.global_position).is_equal_approx(origin, Vector3.ONE * 0.03)
	assert_int(zero.size()).is_equal(1)
	assert_float(zero[0]).is_equal_approx(pool * 0.5 * float(hero.stat("skill_damage_mult")), 0.5)


func test_cape_second_wind_saves_once_heals_on_hits_then_needs_kills() -> void:
	var scene := await _practice("fantassin", 2.0)
	var hero = scene[0]
	var dummy = scene[1]
	hero.hub_mode = false
	_special(hero, "cape_dernier_souffle", "last_breath")
	Combat.hit(hero, 9999.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	# 1 PV, plus le soin de riposte de l'onde du Second souffle si elle touche le mannequin
	assert_float(hero.health).is_less(20.0)
	assert_bool(hero._dead).is_false()
	assert_int(hero.second_wind_kills_left()).is_equal(30)
	assert_float(hero._riposte_left).is_greater(0.0)
	# Riposte : frapper soigne
	var before: float = hero.health
	Combat.hit(dummy, 40.0, hero.global_position, 0.0, hero._hero_opts({"tag": "combo"}))
	assert_float(hero.health).is_greater(before)
	# Pas rechargée : le coup mortel suivant tue
	hero._hurt_ticks = 0
	Combat.hit(hero, 9999.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	assert_bool(hero._dead).is_true()


func test_cape_recharges_after_enough_kills() -> void:
	var scene := await _practice("fantassin", 2.0)
	var hero = scene[0]
	hero.hub_mode = false
	_special(hero, "cape_dernier_souffle", "last_breath")
	Combat.hit(hero, 9999.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	for i in 30:
		hero.on_enemy_killed(null)
	assert_int(hero.second_wind_kills_left()).is_equal(0)
	hero._hurt_ticks = 0
	Combat.hit(hero, 9999.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	assert_bool(hero._dead).is_false()
	assert_float(hero.health).is_less(20.0)


func test_cape_old_suspension_flag_restores_as_recharging() -> void:
	var scene := await _practice("fantassin", 2.0)
	var hero = scene[0]
	hero.load_state({"items": [{"id": "cape_dernier_souffle", "special": "last_breath"}], "last_breath_used": true})
	assert_int(hero.second_wind_kills_left()).is_equal(30)


## Attaquant minimal : un ennemi qui retient l'étourdissement reçu.
class StunProbe extends Node3D:
	var stunned := 0.0

	func _ready() -> void:
		add_to_group("enemy")

	func stun(duration: float) -> void:
		stunned = duration


## Audit des héros 2026-12-05 : parade de base. Un vrai coup encaissé dans `parry_window_s` après la pose de la garde
## remplit le stock et étourdit l'attaquant `parry_stun_s` ; plus tard, le coup ne fait que s'ajouter au stock.
func test_breche_base_parry_fills_the_stock_and_stuns_the_attacker() -> void:
	# Arrange
	var scene := await _practice("breche", 2.5)
	var hero = scene[0]
	hero.hub_mode = false
	var kit = hero._roster_kit
	var sk: Dictionary = hero.hero["skill"]
	var attacker: StunProbe = auto_free(StunProbe.new())
	_root.add_child(attacker)
	# Act : coup aussitôt la garde posée
	hero._use_skill()
	Combat.hit(hero, 10.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy", "source": attacker})
	# Assert
	assert_float(kit.stored_impact).is_equal_approx(float(sk["impact_cap"]), 0.001)
	assert_float(attacker.stunned).is_equal(float(sk["parry_stun_s"]))
	# Act : nouvelle garde, coup après la fenêtre
	hero._use_skill()
	hero._skill_cooldown_left = 0.0
	kit.stored_impact = 0.0
	attacker.stunned = 0.0
	hero._use_skill()
	kit.tick(float(sk["parry_window_s"]) + 0.02)
	Combat.hit(hero, 10.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy", "source": attacker})
	# Assert : simple stock, pas d'étourdissement
	assert_float(kit.stored_impact).is_less(float(sk["impact_cap"]))
	assert_float(attacker.stunned).is_equal(0.0)


## L'augment « Parade parfaite » élargit la fenêtre : un coup à 0,16 s compte avec lui (0,17 s), pas sans.
func test_breche_perfect_guard_augment_widens_the_parry_window() -> void:
	var scene := await _practice("breche", 2.5)
	var hero = scene[0]
	hero.hub_mode = false
	var kit = hero._roster_kit
	hero.add_item({"id": "perfect_guard_rare", "stats": {"perfect_guard_time": 0.17}})
	hero._use_skill()
	kit.tick(0.16)
	Combat.hit(hero, 10.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	assert_float(kit.stored_impact).is_equal_approx(float(hero.hero["skill"]["impact_cap"]), 0.001)


func test_breche_charged_citadel_keeps_her_on_guard_after_the_wave() -> void:
	var scene := await _practice("breche", 2.5)
	var hero = scene[0]
	var kit = hero._roster_kit
	hero._release_ultimate()
	assert_float(kit.guard_left).is_equal(0.0)
	hero.add_item({"id": "citadel_charged_legendaire", "stats": {"citadel_stock_mult": 3}})
	hero._release_ultimate()
	assert_float(kit.guard_left).is_equal_approx(float(hero.hero["ultimate"]["charged_guard_time"]), 0.001)


func test_severe_contained_seal_keeps_the_remaining_pulses_on_detonation() -> void:
	var scene := await _practice("severe", 4.7)
	var hero = scene[0]
	var dummy = scene[1]
	hero.add_item({"id": "seal_contained_rare", "stats": {"seal_contained_mult": 1.0}})
	hero._use_skill()
	var kit = hero._roster_kit
	kit.tick(0.02)
	var sk: Dictionary = _kit("severe")["skill"]
	var left := int(sk["pulses"]) - 1
	assert_int(kit._zone_left).is_equal(left)
	kit.on_melee_hit(dummy, true)
	assert_int(dummy._last).is_equal(int(sk["detonation_damage"]) + int(sk["detonation_per_pulse"]) + left * int(sk["damage"]))


func test_severe_bellows_adds_pulses_to_the_seal() -> void:
	var scene := await _practice("severe", 4.7)
	var hero = scene[0]
	hero.add_item({"id": "braise_pulses_add_epique", "stats": {"braise_pulses_add": 2}})
	hero._use_skill()
	assert_int(hero._roster_kit._zone_left).is_equal(int(_kit("severe")["skill"]["pulses"]) + 2)


func test_demain_first_step_marks_on_the_way_out() -> void:
	var scene := await _practice("demain_9", 2.5)
	var hero = scene[0]
	var dummy = scene[1]
	var kit = hero._roster_kit
	hero._use_skill()
	assert_bool(kit._marks.has(dummy.get_instance_id())).is_false()
	hero._use_skill()
	hero._skill_cooldown_left = 0.0
	hero.global_position = dummy.global_position - Vector3.FORWARD * 2.5
	hero.add_item({"id": "outbound_mark_rare", "stats": {"outbound_mark": 1}})
	hero._use_skill()
	assert_bool(kit._marks.has(dummy.get_instance_id())).is_true()


func test_demain_time_loop_refunds_the_skill_on_a_marked_return() -> void:
	var scene := await _practice("demain_9", 2.5)
	var hero = scene[0]
	var dummy = scene[1]
	var kit = hero._roster_kit
	hero.add_item({"id": "return_skill_refund_super_rare", "stats": {"return_skill_refund": 0.35}})
	hero._use_skill()
	var full: float = hero._skill_cooldown_left
	kit.on_melee_hit(dummy, true)
	hero._use_skill()
	assert_float(hero._skill_cooldown_left).is_equal_approx(full - full * 0.35, 0.02)


func test_demain_three_beats_echoes_reset_the_skill() -> void:
	var scene := await _practice("demain_9", 2.5)
	var hero = scene[0]
	var kit = hero._roster_kit
	_special(hero, "echo_marks_legendaire", "echo_marks")
	hero._release_ultimate()
	hero._skill_cooldown_left = 3.0
	# Audit des héros 2026-12-05 : `strikes` appuis (un saut par pas) puis le retour, puis un écho par appui
	var strikes := int(hero.hero["ultimate"]["strikes"])
	for i in strikes + 1:
		kit.tick(0.15)
	for i in strikes + 1:
		kit.tick(0.4)
	assert_bool(kit._echoes.is_empty()).is_true()
	assert_float(hero._skill_cooldown_left).is_equal(0.0)


## Refonte du légendaire (audit des héros 2026-12-05) : les marques des échos tiennent 6 s, pas 3.
func test_demain_three_beats_echo_marks_last_six_seconds() -> void:
	# Arrange
	var scene := await _practice("demain_9", 2.5)
	var hero = scene[0]
	var dummy = scene[1]
	var kit = hero._roster_kit
	_special(hero, "echo_marks_legendaire", "echo_marks")
	# Act : l'ultime, ses appuis et ses échos
	hero._release_ultimate()
	for i in 60:
		kit.tick(0.04)
	# Assert : la marque tient encore 5 s plus tard
	for i in 50:
		kit.tick(0.1)
	assert_bool(float(kit._marks.get(dummy.get_instance_id(), -1.0)) >= kit._clock).is_true()


func test_hourglass_respects_demain_cooldown_floor() -> void:
	var scene := await _practice("demain_9", 2.5)
	var hero = scene[0]
	_special(hero, "sablier_fele", "hourglass")
	var floor_s := float(hero.hero["skill"]["cooldown_cut_floor"])
	hero._skill_cooldown_left = floor_s + 0.2
	hero.on_enemy_killed(null)
	assert_float(hero._skill_cooldown_left).is_equal_approx(floor_s, 0.0001)


## Audit point 58 : un kill juste après un dash ne rend pas le dash prêt avant le plancher de F4
## (durée du dash + `hero_controller.json > dash > cooldown_min_extra_seconds`, compté depuis le début du dash).
func test_hourglass_respects_dash_cooldown_floor() -> void:
	var scene := await _practice("fantassin", 2.5)
	var hero = scene[0]
	_special(hero, "sablier_fele", "hourglass")
	hero.call("_start_dash", Vector3.FORWARD)
	var floor_left: float = hero.dash_cooldown_min()
	hero.on_enemy_killed(null)
	assert_float(hero._dash_cooldown_left).is_greater_equal(floor_left - 0.0001)
	# Hors du plancher, le Sablier coupe toujours : recharge longue, kill bien après le dash
	hero._dash_age_ticks = 999
	hero._dash_cooldown_left = 3.0
	hero.on_enemy_killed(null)
	assert_float(hero._dash_cooldown_left).is_equal_approx(
		3.0 - ItemDB.special_param("hourglass", "cooldown_cut", 0.5), 0.02)


func test_fantassin_rust_storm_readies_the_blade_and_locks_burst_gain() -> void:
	var scene := await _practice("fantassin", 2.0)
	var hero = scene[0]
	hero._skill_cooldown_left = 3.0
	hero._release_ultimate()
	assert_float(hero._skill_cooldown_left).is_equal(3.0)
	_special(hero, "storm_rust_legendaire", "storm_rust")
	hero._release_ultimate()
	assert_float(hero._skill_cooldown_left).is_equal(0.0)
	assert_int(hero._burst_gain_lock_ticks).is_greater(0)


func test_fantassin_rusted_cut_adds_marks_only_on_a_recall_armed_hit() -> void:
	var scene := await _practice("fantassin", 2.0)
	var hero = scene[0]
	hero.add_item({"id": "recall_rust_marks_rare", "stats": {"recall_rust_marks": 2}})
	hero._return_cut = false
	assert_int(hero._recall_rust_extra()).is_equal(0)
	hero._return_cut = true
	assert_int(hero._recall_rust_extra()).is_equal(2)


## Données du kit de `id` (heroes/<id>.json) : les valeurs attendues suivent les réglages au lieu d'être recopiées.
func _kit(id: String) -> Dictionary:
	return GameData.get_domain("hero_%s" % id)


## Audit point 73 : la lame primaire ne relie pas `tree_exited` à une fonction anonyme qui capture le héros
## (appel sur un héros libéré), mais à une méthode liée ; la croix du dos réapparaît quand la lame quitte l'arbre.
func test_boomerang_tree_exited_uses_bound_method_not_lambda() -> void:
	var scene := await _practice("fantassin", 2.5)
	var hero = scene[0]
	hero.call("_spawn_boomerang", Vector3.FORWARD, true)
	var blade: Node3D = hero._boomerangs[0]
	for c: Dictionary in blade.tree_exited.get_connections():
		assert_bool((c["callable"] as Callable).is_custom() and not (c["callable"] as Callable).get_bound_arguments_count() > 0) \
			.override_failure_message("tree_exited relié à une fonction anonyme").is_false()
	var blades := hero.get_node("Body/Model").find_child("Lames", true, false) as Node3D
	blade.free()
	if blades:
		assert_bool(blades.visible).is_true()
