# GdUnit generated
extends GdUnitTestSuite
## Couvre : GDD IA ennemie — valeurs de base des 4 types (assets/data/enemies.json) et réduction d'armure.

const GameData := preload("res://src/core/game_data.gd")


func test_four_mvp_types_have_base_values() -> void:
	var types: Dictionary = GameData.load_json("res://assets/data/enemies.json")["types"]
	for id in ["rouillard", "cracheur", "bastion", "petard"]:
		assert_bool(types.has(id)).is_true()
		var t: Dictionary = types[id]
		for key in ["health", "speed", "damage", "xp", "cost"]:
			assert_bool(t.has(key)).is_true()


func test_bastion_shield_reduces_frontal_hit() -> void:
	var bastion: Node3D = auto_free((load("res://src/gameplay/enemies/bastion.tscn") as PackedScene).instantiate())
	add_child(bastion)
	await get_tree().process_frame
	# Le Bastion regarde vers -Z : un coup venant de -Z est « de face »
	var DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")
	var front: RefCounted = DamagePacket.make(10.0, bastion.global_position + Vector3(0, 0, -3))
	var back: RefCounted = DamagePacket.make(10.0, bastion.global_position + Vector3(0, 0, 3))
	var area: RefCounted = DamagePacket.make(10.0, bastion.global_position + Vector3(0, 0, -3))
	area.area = true
	assert_float(bastion.call("incoming_multiplier", front)).is_equal_approx(0.2, 0.001)
	assert_float(bastion.call("incoming_multiplier", back)).is_equal_approx(1.0, 0.001)
	assert_float(bastion.call("incoming_multiplier", area)).is_equal_approx(1.0, 0.001)


## Régression : bastion.tscn et petard.tscn n'avaient pas d'enemy_id et chargeaient les valeurs du Rouillard.
func test_each_scene_loads_its_own_type_values() -> void:
	var scenes := {"rouillard": "res://src/gameplay/enemies/enemy.tscn", "cracheur": "res://src/gameplay/enemies/enemy_ranged.tscn",
			"bastion": "res://src/gameplay/enemies/bastion.tscn", "petard": "res://src/gameplay/enemies/petard.tscn"}
	for id: String in scenes:
		var e: Node = auto_free((load(scenes[id]) as PackedScene).instantiate())
		assert_str(str(e.get("enemy_id"))).is_equal(id)
