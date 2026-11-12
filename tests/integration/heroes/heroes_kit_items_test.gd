extends GdUnitTestSuite
## Couvre : GDD Héros & compétences R8, CA-11, TR-heros-004 — un objet modifie une pièce du kit sans modifier le héros
## (Boomerang Jumeau sur la compétence, Tempête élargie sur l'ultime). Story heros-et-competences-005.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rng := preload("res://src/core/rng.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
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
	for e in get_tree().get_nodes_in_group("enemy"):
		e.queue_free()
	var waves := arena.find_child("WaveManager", true, false)
	if waves:
		waves.process_mode = Node.PROCESS_MODE_DISABLED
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


func _item(id: String) -> Dictionary:
	for item: Dictionary in ItemDB.data()["items"]:
		if item["id"] == id:
			return item
	return {}


func _dummy(offset: Vector3) -> Node3D:
	var e := (load("res://src/gameplay/enemies/enemy.tscn") as PackedScene).instantiate() as Node3D
	arena.add_child(e)
	e.global_position = player.global_position + offset
	e.set("health", 1000.0)
	e.set("max_health", 1000.0)
	e.set_physics_process(false)
	await get_tree().physics_frame
	return e


func _marks(e: Node3D) -> int:
	var label := e.get_node_or_null("RustMarks")
	return int(label.get("count")) if label else 0


func _wait_blades() -> void:
	var frames := 0
	while player.call("is_skill_in_flight") and frames < 200:
		await get_tree().physics_frame
		frames += 1


## CA-11 : avec le Boomerang Jumeau, chaque lame arrache seulement les marques des ennemis qu'elle touche.
func test_twin_blades_each_rip_only_the_marks_they_touch() -> void:
	player.call("add_item", _item("boomerang_jumeau"))
	var spread := deg_to_rad(ItemDB.special_param("twin_boomerang", "angle_deg", 22.0))
	var on_main := await _dummy(Vector3.FORWARD * 6.0)
	var on_twin := await _dummy(Vector3.FORWARD.rotated(Vector3.UP, spread) * 6.0)
	var aside := await _dummy(Vector3.FORWARD.rotated(Vector3.UP, -deg_to_rad(70.0)) * 6.0)
	for e in [on_main, on_twin, aside]:
		for i in 3:
			player.call("_add_rust", e)
	player.call("_use_skill")
	assert_int((player.get("_boomerangs") as Array).size()).is_equal(2)
	await _wait_blades()
	assert_int(_marks(on_main)).is_equal(0)
	assert_int(_marks(on_twin)).is_equal(0)
	assert_int(_marks(aside)).is_equal(3)
	var rip := 12.0 + 3.0 * float(Roster.data("fantassin")["passive"]["rip_damage_per_mark"])
	for e in [on_main, on_twin]:
		var blade_hits := _hits.filter(func(h: Dictionary) -> bool: return h["target"] == e and h["tag"] == "blade")
		assert_float(float(blade_hits[0]["base"])).is_equal(rip)
		# Toute autre touche de lame sur cet ennemi (retour, autre lame) ne fait que ses dégâts de base
		for h in blade_hits.slice(1):
			assert_float(float(h["base"])).is_equal(12.0)


## TR-heros-004 : « Tempête élargie » ajoute 4 lames à l'ultime ; la fiche du héros n'est pas modifiée.
func test_wide_storm_item_adds_four_ultimate_blades() -> void:
	var base_blades := int(Roster.data("fantassin")["ultimate"]["blades"])
	player.call("add_item", _item("tempete_elargie"))
	player.set("ult_charge", 100.0)
	player.call("_use_ultimate")
	for i in 22:
		await get_tree().physics_frame
	var blades := arena.get_children().filter(func(n: Node) -> bool:
		return n.get_script() == BoomerangScript and bool(n.get("from_ult")))
	assert_int(blades.size()).is_equal(base_blades + int(ItemDB.special_param("storm_blades", "blades_add", 0.0)))
	assert_int(int(Roster.data("fantassin")["ultimate"]["blades"])).is_equal(base_blades)


## « Lame de renfort » : chaque exemplaire ajoute une lame au lancer, cumulable avec le Boomerang Jumeau, sans limite.
func test_reinforcement_blades_stack_with_twin_boomerang() -> void:
	player.call("add_item", _item("boomerang_jumeau"))
	for i in 4:
		player.call("add_item", _item("blade_count_epique"))
	player.call("_use_skill")
	var blades: Array = player.get("_boomerangs")
	assert_int(blades.size()).is_equal(6)
	await _wait_blades()
