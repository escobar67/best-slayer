extends GdUnitTestSuite
## Nouveaux combos de Sévère (audit des héros 2026-12-05, §3.2 de `severe.md`) : Sceau porté, Retour brûlant, Éclats
## enflammés, Couronne scellée, Contre-sort. Réglages : `severe.json > combos` (seal_carry, burning_return,
## ignited_shards, sealed_crown, counter_spell). Joués au hub contre le mannequin, entrées tick par tick.

const Hub := preload("res://src/levels/hub/hub.tscn")
const Menu := preload("res://src/ui/main_menu.tscn")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const ProjectileScript := preload("res://src/gameplay/enemies/projectile.gd")
const SevereCrescents := preload("res://src/gameplay/player/severe_crescents.gd")
const A := InputFrame.ATTACK

var _root: Node3D
var _previous_hero: String
var _packets: Array[RefCounted] = []


func before_test() -> void:
	_previous_hero = MatchSettings.hero
	_root = Node3D.new()
	add_child(_root)
	_packets.clear()


func after_test() -> void:
	MatchSettings.hero = _previous_hero
	_root.queue_free()
	await get_tree().process_frame


func _practice(offset: Vector3) -> Array:
	var menu := Menu.instantiate()
	_root.add_child(menu)
	menu._select_hero("severe")
	var hub := Hub.instantiate()
	_root.add_child(hub)
	var hero: CharacterBody3D = hub.player
	hero.set_physics_process(false)
	var dummy := get_tree().get_first_node_in_group("training_dummy") as Node3D
	dummy.global_position = hero.global_position + offset
	dummy.struck.connect(func(packet: RefCounted) -> void: _packets.append(packet))
	await get_tree().physics_frame
	await get_tree().physics_frame
	assert_str(hero.get("hero_id")).is_equal("severe")
	_tick(hero, 0, 24)
	return [hero, dummy]


func _tick(hero: Node, buttons := 0, count := 1, held := 0) -> void:
	for i in count:
		hero.submit_frame(InputFrame.make(0, Vector2.ZERO, 0.0, buttons if i == 0 else 0, held))
		hero._physics_process(1.0 / 60.0)


func _tagged(tag: String) -> Array:
	return _packets.filter(func(p: RefCounted) -> bool: return p.tag == tag)


func _combo(hero: Node, name: String) -> Dictionary:
	return hero.hero["combos"][name]


## Sceau posé à `distance` m devant Sévère, sans pulsation pendant le test (`_pulse_in` repoussé).
func _seal(hero: Node, offset: Vector3, pulses := 4) -> RefCounted:
	var kit: RefCounted = hero._roster_kit
	kit._zone = kit._floor_point(hero.global_position + offset)
	kit._zone_left = pulses
	kit._zone_total = pulses
	kit._pulse_in = 100.0
	return kit


# --- 1. Sceau porté -------------------------------------------------------------------------------------------------

func test_comet_through_the_seal_drags_it_forward() -> void:
	var scene := await _practice(Vector3.FORWARD * 12.0)
	var hero: Node = scene[0]
	var kit := _seal(hero, Vector3.FORWARD * 1.5)
	var before: Vector3 = kit._zone
	hero._start_dash_attack()
	_tick(hero, 0, 12)
	var moved: Vector3 = kit._zone - before
	assert_float(Vector2(moved.x, moved.z).length()).is_equal_approx(float(_combo(hero, "seal_carry")["distance"]), 0.05)
	assert_float(moved.dot(hero.aim_forward())).is_greater(0.0)


func test_comet_away_from_the_seal_leaves_it_in_place() -> void:
	var scene := await _practice(Vector3.FORWARD * 12.0)
	var hero: Node = scene[0]
	var kit := _seal(hero, Vector3.BACK * 8.0)
	var before: Vector3 = kit._zone
	hero._start_dash_attack()
	_tick(hero, 0, 12)
	assert_vector(kit._zone).is_equal(before)


# --- 2. Retour brûlant ----------------------------------------------------------------------------------------------

func test_crescent_returning_through_the_seal_takes_a_pulse_and_burns() -> void:
	var scene := await _practice(Vector3.FORWARD * 1.5)
	var hero: Node = scene[0]
	var kit := _seal(hero, Vector3.FORWARD * 1.5, 20)
	_tick(hero, A, 1)
	_tick(hero, 0, 120)
	var burns := _tagged("retour_brulant")
	assert_int(burns.size()).is_equal(1)
	assert_float(burns[0].base).is_equal_approx(float(_combo(hero, "burning_return")["damage"]), 0.01)
	assert_int(kit._zone_left).is_equal(19)


func test_crescent_returning_without_a_seal_does_not_burn() -> void:
	var scene := await _practice(Vector3.FORWARD * 1.5)
	var hero: Node = scene[0]
	_tick(hero, A, 1)
	_tick(hero, 0, 120)
	assert_int(_tagged("retour_brulant").size()).is_equal(0)


# --- 3. Éclats enflammés --------------------------------------------------------------------------------------------

func _fan_shard(hero: Node, extra := {}) -> void:
	var c: Dictionary = hero.hero["combos"]["charge"]
	var forward: Vector3 = hero.aim_forward()
	var config := {
		"range": float(c["range"]), "speed": float(c["speed"]), "radius": float(c["hit_radius"]),
		"damage": 14.0, "blast_radius": float(c["blast_radius"]), "blast_damage": 16.0, "piercing": true,
		"knockback": 3.0, "tag": "eventail", "skill": false}
	config.merge(extra, true)
	hero._roster_kit.bolts.spawn(hero.get_parent(), hero.global_position + Vector3.UP * 1.2 + forward * 0.6, forward, config)


## Relecture du 2026-12-07 : un éclat qui a déjà explosé au premier contact, puis s'enflamme sur un croissant posé,
## explose encore (éclat enflammé) sur l'ennemi suivant.
func test_shard_already_blasted_still_explodes_once_ignited() -> void:
	var scene := await _practice(Vector3.FORWARD * 6.0)
	var hero: Node = scene[0]
	var fragment = hero._roster_kit.crescents.fragments()[0]
	fragment.phase = SevereCrescents.Phase.PARKED
	fragment.hold = 10.0
	fragment.mesh.global_position = hero.global_position + Vector3.UP * 1.2 + hero.aim_forward() * 3.0
	_fan_shard(hero, {"blast_on_contact": true, "blasted": true})
	_tick(hero, 0, 30)
	assert_int(_tagged("eclat_enflamme").size()).is_equal(1)


func test_shard_through_a_parked_crescent_ignites_and_explodes_on_contact() -> void:
	var scene := await _practice(Vector3.FORWARD * 6.0)
	var hero: Node = scene[0]
	var fragment = hero._roster_kit.crescents.fragments()[0]
	fragment.phase = SevereCrescents.Phase.PARKED
	fragment.hold = 10.0
	fragment.mesh.global_position = hero.global_position + Vector3.UP * 1.2 + hero.aim_forward() * 3.0
	_fan_shard(hero)
	_tick(hero, 0, 30)
	var mult := float(_combo(hero, "ignited_shards")["damage_mult"])
	var shard := _tagged("eventail")
	assert_int(shard.size()).is_equal(1)
	assert_float(shard[0].base).is_equal_approx(14.0 * mult, 0.01)
	var blast := _tagged("eclat_enflamme")
	assert_int(blast.size()).is_equal(1)
	assert_float(blast[0].base).is_equal_approx(16.0 * mult, 0.01)


func test_shard_without_a_parked_crescent_stays_a_plain_shard() -> void:
	var scene := await _practice(Vector3.FORWARD * 6.0)
	var hero: Node = scene[0]
	_fan_shard(hero)
	_tick(hero, 0, 30)
	assert_int(_tagged("eclat_enflamme").size()).is_equal(0)
	assert_float(_tagged("eventail")[0].base).is_equal_approx(14.0, 0.01)


# --- 4. Couronne scellée --------------------------------------------------------------------------------------------

func test_crown_wave_reaching_the_seal_detonates_it_stronger() -> void:
	var scene := await _practice(Vector3.FORWARD * 4.0)
	var hero: Node = scene[0]
	var kit := _seal(hero, Vector3.FORWARD * 4.0, 3)
	hero._ult_windup_ticks = -1
	hero._release_ultimate()
	_tick(hero, 0, 40)
	var sealed := _tagged("couronne_scellee")
	assert_int(sealed.size()).is_equal(1)
	var detonation := float(hero.hero["skill"]["detonation_damage"])
	assert_float(sealed[0].base).is_equal_approx(detonation * float(_combo(hero, "sealed_crown")["detonation_mult"]), 0.01)
	assert_int(kit._zone_left).is_equal(0)


func test_crown_wave_aimed_away_from_the_seal_leaves_it() -> void:
	var scene := await _practice(Vector3.FORWARD * 4.0)
	var hero: Node = scene[0]
	var kit := _seal(hero, Vector3.BACK * 9.0, 3)
	hero._ult_windup_ticks = -1
	hero._release_ultimate()
	_tick(hero, 0, 40)
	assert_int(_tagged("couronne_scellee").size()).is_equal(0)
	assert_int(kit._zone_left).is_equal(3)


# --- 5. Contre-sort -------------------------------------------------------------------------------------------------

func test_shot_reflected_by_a_crescent_shortens_the_seal_cooldown() -> void:
	var scene := await _practice(Vector3.FORWARD * 20.0)
	var hero: Node = scene[0]
	hero._skill_cooldown_left = 3.0
	_tick(hero, A, 1)
	_tick(hero, 0, 8)   # préparation du coup : le croissant part au premier tick actif
	var outbound: Array = hero._roster_kit.crescents.fragments().filter(func(f) -> bool: return f.phase == SevereCrescents.Phase.OUTBOUND)
	assert_int(outbound.size()).is_equal(1)
	var shot := ProjectileScript.new() as Node3D
	shot.set("speed", 0.0)
	_root.add_child(shot)
	shot.global_position = outbound[0].end
	var before: float = hero._skill_cooldown_left
	_tick(hero, 0, 20)
	assert_bool(shot.get("reflected")).is_true()
	var spent := before - float(hero._skill_cooldown_left)
	assert_float(spent).is_greater(20.0 / 60.0 + float(_combo(hero, "counter_spell")["refund_s"]) - 0.05)


# --- Audit des héros 2026-12-05 : Éventail qui explose au premier contact ------------------------------------------

## Un éclat de l'Éventail tiré par Sévère (réglages de `combos.charge`, pleine charge) explose sur le premier ennemi
## touché, et une seule fois : avant, il traversait et explosait à 9 m, derrière la cible.
func test_fan_shard_explodes_on_first_contact_only_once() -> void:
	# Arrange : mannequin à 4 m devant
	var scene := await _practice(Vector3.FORWARD * 4.0)
	var hero: Node = scene[0]
	# Act : un éclat comme celui du relâché, puis le temps d'atteindre le mannequin (pas encore les 9 m)
	hero._moves._release_fan(hero.aim_forward(), 1.0)
	_tick(hero, 0, 14)
	var early := _tagged("eventail_explosion").size()
	_tick(hero, 0, 40)
	# Assert : explosion déjà partie au contact, aucune autre ensuite
	var shots := int(_combo(hero, "charge")["base_projectiles"])
	assert_int(early).is_greater_equal(1)
	assert_int(_tagged("eventail_explosion").size()).is_equal(early)
	assert_int(early).is_less_equal(shots)
