extends GdUnitTestSuite
## Vagues en coop dans l'arène réelle (GDD Multijoueur PVE V4, V5, V7, CA-02 ; recommandation 9) : un ennemi apparu
## à 4 héros a ses PV × H(4) = 1,6 (N lu au début de la vague) ; un Élite à deux affixes cumule leurs effets.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const GameData := preload("res://src/core/game_data.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")
const Rng := preload("res://src/core/rng.gd")

var fixture: RefCounted
var arena: Node
var server: Node
var wm: Node3D


func before_test() -> void:
	fixture = Fixture.new()


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")


func _start_arena(players: Array) -> void:
	fixture.call("begin", players, "coop" if players.size() > 1 else "solo")
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, players.size())
	wm = arena.get_node("WaveManager") as Node3D


func _spawn(entry: Dictionary) -> Node:
	wm.call("_spawn_enemy", entry, Vector3(8, 0, 8))
	return get_tree().get_nodes_in_group("enemy").back()


## CA-02 dans l'arène : vague 10 à 4 héros → Faucheur de 311,616 PV (30 × 6,492 × 1,6).
func test_faucheur_of_wave_ten_has_coop_health_with_four_heroes() -> void:
	# Arrange
	await _start_arena(Fixture.party(1, 3, true))
	wm.set("current_wave", 9)
	wm.call("_start_next_wave")
	# Act
	var enemy := _spawn({"type": "faucheur", "elite": false, "affix": ""})
	# Assert
	assert_int(int(wm.get("current_wave"))).is_equal(10)
	assert_float(float(enemy.get("max_health"))).is_equal_approx(311.616, 0.01)


## V7 : la vague garde le N de son début ; le solo reste à H(1) = 1 (194,76 PV).
func test_solo_faucheur_of_wave_ten_keeps_solo_health() -> void:
	await _start_arena(Fixture.party(1, 0, false))
	wm.set("current_wave", 9)
	wm.call("_start_next_wave")
	var enemy := _spawn({"type": "faucheur", "elite": false, "affix": ""})
	assert_float(float(enemy.get("max_health"))).is_equal_approx(30.0 * WaveComposer.health_multiplier(10, wm.get("cfg")), 0.5)


## V5 : un Élite « Rapide · Blindé » a l'armure du Blindé (+50) et la vitesse du Rapide (×1,35).
func test_elite_with_two_affixes_applies_both() -> void:
	await _start_arena(Fixture.party(1, 2, true))
	var affixes: Dictionary = GameData.get_domain("enemies")["elite"]["affixes"]
	var plain := _spawn({"type": "faucheur", "elite": true, "affix": "rapide"})
	var both := _spawn({"type": "faucheur", "elite": true, "affix": "rapide", "affix2": "blinde"})
	assert_bool(bool(both.call("has_affix", "blinde"))).is_true()
	assert_bool(bool(both.call("has_affix", "rapide"))).is_true()
	assert_bool(bool(plain.call("has_affix", "blinde"))).is_false()
	assert_float(float(both.get("armor")) - float(plain.get("armor"))).is_equal_approx(float(affixes["blinde"]["armor"]), 0.001)
	assert_float(float(both.get("move_speed"))).is_equal_approx(float(plain.get("move_speed")), 0.001)
