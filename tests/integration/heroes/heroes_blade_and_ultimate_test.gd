extends GdUnitTestSuite
## Couvre : GDD Héros & compétences CA-02 (lame aller ET retour, rattrapage, rappel ; TR-heros-003),
## CA-03 (arrachement F3 et éclat), CA-06 (Tempête dévorante). Story heros-et-competences-003.
## Les ennemis sont figés (physique coupée) : seule la lame bouge.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rng := preload("res://src/core/rng.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const BoomerangScript := preload("res://src/gameplay/player/boomerang.gd")

var arena: Node
var player: Node3D
var _hits: Array = []


func before_test() -> void:
	Rng.authority_override = -1
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	player = get_tree().get_first_node_in_group("player") as Node3D
	# Pas de vague pendant le test : aucun autre ennemi sur la trajectoire
	for e in get_tree().get_nodes_in_group("enemy"):
		e.queue_free()
	var waves := arena.find_child("WaveManager", true, false)
	if waves:
		waves.process_mode = Node.PROCESS_MODE_DISABLED
	player.set("ult_charge", 0.0)
	_hits.clear()
	Combat.events().hit_landed.connect(_on_hit)


func after_test() -> void:
	Combat.events().hit_landed.disconnect(_on_hit)
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _on_hit(packet: RefCounted, target: Object) -> void:
	_hits.append({"target": target, "base": packet.base, "tag": packet.tag})


func _hits_on(target: Object, tag: String) -> Array:
	return _hits.filter(func(h: Dictionary) -> bool: return h["target"] == target and h["tag"] == tag)


## Ennemi figé, robuste, à `offset` du héros (devant = -Z, direction de lancer par défaut).
func _dummy(offset: Vector3) -> Node3D:
	var e := (load("res://src/gameplay/enemies/enemy.tscn") as PackedScene).instantiate() as Node3D
	arena.add_child(e)
	e.global_position = player.global_position + offset
	e.set("health", 1000.0)
	e.set("max_health", 1000.0)
	e.set_physics_process(false)
	await get_tree().physics_frame
	return e


func _wait_blade_back(max_frames := 180) -> int:
	var frames := 0
	while player.call("is_skill_in_flight") and frames < max_frames:
		await get_tree().physics_frame
		frames += 1
	return frames


## CA-02 / TR-heros-003 : deux touches (aller + retour) de 12, registre remis à zéro au demi-tour.
func test_blade_hits_on_the_way_out_and_back() -> void:
	var e := await _dummy(Vector3(0, 0, -5))
	player.call("_use_skill")
	await _wait_blade_back()
	var blade_hits := _hits_on(e, "blade")
	assert_int(blade_hits.size()).is_equal(2)
	for h in blade_hits:
		assert_float(float(h["base"])).is_equal(float(Roster.data("fantassin")["skill"]["damage"]))


## CA-02 : la rattraper divise la recharge restante par 2.
func test_catching_the_blade_halves_remaining_cooldown() -> void:
	var cooldown := float(Roster.data("fantassin")["skill"]["cooldown"])
	player.call("_use_skill")
	var frames := await _wait_blade_back()
	assert_bool(player.call("is_skill_in_flight")).is_false()
	var expected := (cooldown - frames / 60.0) * (1.0 - float(Roster.data("fantassin")["skill"]["catch_refund"]))
	assert_float(player.get("_skill_cooldown_left")).is_equal_approx(expected, 0.05)


## CA-02 : re-clic droit pendant le vol = retour immédiat.
func test_second_press_recalls_the_blade() -> void:
	player.call("_use_skill")
	for i in 4:
		await get_tree().physics_frame
	var blade: Node3D = (player.get("_boomerangs") as Array)[0]
	assert_bool(blade.get("_returning")).is_false()
	player.call("_use_skill")
	assert_bool(blade.get("_returning")).is_true()


## CA-03 / F3 : 3 marques → bonus 3 × rip_damage_per_mark (12 depuis le 2026-11-22, parité B10 du GDD Multijoueur PVE :
## la lame fait 12 + 36 = 48), marques à 0, recharge −0,9 s, éclat (`burst_damage`, 16 depuis l'audit des héros) sur un
## voisin à 1,5 m.
func test_blade_rips_three_marks_into_bonus_and_burst() -> void:
	var e := await _dummy(Vector3(0, 0, -5))
	var neighbour := await _dummy(Vector3(1.5, 0, -5))
	for i in 3:
		player.call("_add_rust", e)
	assert_int(int(e.get_node("RustMarks").get("count"))).is_equal(3)
	player.set("_skill_cooldown_left", 2.0)
	var bonus: float = player.call("rust_rip", e, true)
	assert_float(bonus).is_equal(3.0 * float(Roster.data("fantassin")["passive"]["rip_damage_per_mark"]))
	assert_int(int(e.get_node("RustMarks").get("count"))).is_equal(0)
	assert_float(player.get("_skill_cooldown_left")).is_equal_approx(1.1, 0.0001)
	var burst := _hits_on(neighbour, "rust_burst")
	assert_int(burst.size()).is_equal(1)
	assert_float(float(burst[0]["base"])).is_equal(float(Roster.data("fantassin")["passive"]["burst_damage"]))
	assert_int(_hits_on(e, "rust_burst").size()).is_equal(0)


## Audit des héros 2026-12-05 (« Consumé ») : chaque marque arrachée rend `heal_per_mark` PV, sans dépasser les PV max.
func test_ripped_marks_heal_the_fantassin() -> void:
	# Arrange : blessé de 10, 3 marques
	var e := await _dummy(Vector3(0, 0, -5))
	var per_mark := float(Roster.data("fantassin")["passive"]["heal_per_mark"])
	var full := float(player.get("max_health"))
	player.set("health", full - 10.0)
	for i in 3:
		player.call("_add_rust", e)
	# Act
	player.call("rust_rip", e, true)
	# Assert
	assert_float(per_mark).is_greater(0.0)
	assert_float(float(player.get("health"))).is_equal_approx(full - 10.0 + 3.0 * per_mark, 0.0001)
	# Arrange / Act : presque plein, le soin s'arrête aux PV max
	player.set("health", full - 0.5)
	for i in 3:
		player.call("_add_rust", e)
	player.call("rust_rip", e, true)
	assert_float(float(player.get("health"))).is_equal(full)


## Audit des héros 2026-12-05 : l'éclat porte à `burst_radius` (2,5 m), un voisin à 2,75 m (bord de sa forme dans les 2,5 m) est touché.
func test_burst_reaches_a_neighbour_at_two_point_seven_five_metres() -> void:
	var e := await _dummy(Vector3(0, 0, -5))
	var neighbour := await _dummy(Vector3(2.75, 0, -5))
	for i in 3:
		player.call("_add_rust", e)
	player.call("rust_rip", e, true)
	assert_int(_hits_on(neighbour, "rust_burst").size()).is_equal(1)


## Audit des héros 2026-12-05 : un éclat qui ne touche personne ne charge plus l'ultime ; un éclat sur un voisin, si.
func test_burst_with_no_neighbour_gives_no_ultimate_charge() -> void:
	var e := await _dummy(Vector3(0, 0, -5))
	var ult: RefCounted = player.get("_ult")
	for i in 3:
		player.call("_add_rust", e)
	var before: float = ult.charge
	player.call("rust_rip", e, true)
	assert_float(ult.charge - before).is_less(float(Roster.data("fantassin")["ultimate"]["gain_burst"]))
	var neighbour := await _dummy(Vector3(1.5, 0, -5))
	for i in 3:
		player.call("_add_rust", e)
	before = ult.charge
	player.call("rust_rip", e, true)
	assert_float(ult.charge - before).is_greater_equal(float(Roster.data("fantassin")["ultimate"]["gain_burst"]))
	assert_int(_hits_on(neighbour, "rust_burst").size()).is_equal(1)


## Aller sur 3 marques : 12 + 3 × rip_damage_per_mark (12 + 36 = 48 depuis le 2026-11-22) ; retour : 12.
func test_thrown_blade_on_marked_enemy_adds_three_rips() -> void:
	var e := await _dummy(Vector3(0, 0, -5))
	for i in 3:
		player.call("_add_rust", e)
	player.call("_use_skill")
	await _wait_blade_back()
	var blade_hits := _hits_on(e, "blade")
	assert_int(blade_hits.size()).is_equal(2)
	var rip := float(Roster.data("fantassin")["passive"]["rip_damage_per_mark"])
	assert_float(float(blade_hits[0]["base"])).is_equal(12.0 + 3.0 * rip)   # aller : 12 + 3 marques
	assert_float(float(blade_hits[1]["base"])).is_equal(12.0)   # retour : plus de marques


## CA-06 : jauge pleine + E → 0,3 s de préparation invulnérable, 8 lames, ennemi à 5 m touché 2 × 18, marques
## arrachées, jauge à 0 et les coups de l'ultime ne la remplissent pas.
func test_scrap_storm_throws_eight_blades_that_hit_twice() -> void:
	var e := await _dummy(Vector3(0, 0, -5))
	player.call("_add_rust", e)
	player.set("ult_charge", 100.0)
	player.call("_use_ultimate")
	assert_float(player.get("ult_charge")).is_equal(0.0)
	assert_bool(player.call("is_invulnerable")).is_true()
	var u: Dictionary = Roster.data("fantassin")["ultimate"]
	for i in roundi(float(u["windup"]) * 60.0) + 2:
		await get_tree().physics_frame
	var blades := arena.get_children().filter(func(n: Node) -> bool:
		return n.get_script() == BoomerangScript and bool(n.get("from_ult")))
	assert_int(blades.size()).is_equal(int(u["blades"]))
	for i in 90:
		await get_tree().physics_frame
	var ult_hits := _hits_on(e, "blade_ult")
	assert_int(ult_hits.size()).is_equal(2)
	var rip := float(Roster.data("fantassin")["passive"]["rip_damage_per_mark"])
	assert_float(float(ult_hits[0]["base"])).is_equal(float(u["damage"]) + rip)   # 1 marque arrachée
	assert_float(float(ult_hits[1]["base"])).is_equal(float(u["damage"]))
	assert_int(int(e.get_node("RustMarks").get("count"))).is_equal(0)
	assert_float(player.get("ult_charge")).is_equal(0.0)


## Audit 2026-12-04 point 24 : la lame (compétence du Fantassin) tire le critique et porte `crit_damage`,
## comme les autres coups du héros (GDD Combat & dégâts F2 : un tirage par coup, flux `combat`).
func test_blade_with_full_crit_chance_lands_crits() -> void:
	# Arrange : critique certain, partie à graine (flux `combat`)
	Rng.begin_match(424242)
	Rng.authority_override = 1
	player.stat_block.add_modifier(&"crit_chance", "flat", 1.0, "test_crit")
	var e := await _dummy(Vector3(0, 0, -5))
	var packets: Array = []
	var spy := func(packet: RefCounted, target: Object) -> void:
		if target == e and packet.tag == "blade":
			packets.append({"crit": packet.is_crit, "crit_damage": packet.crit_damage})
	Combat.events().hit_landed.connect(spy)
	# Act
	player.call("_use_skill")
	await _wait_blade_back()
	Combat.events().hit_landed.disconnect(spy)
	Rng.authority_override = -1
	# Assert
	assert_int(packets.size()).is_greater(0)
	for p: Dictionary in packets:
		assert_bool(bool(p["crit"])).is_true()
		assert_float(float(p["crit_damage"])).is_equal_approx(float(player.call("stat", "crit_damage")), 0.0001)
