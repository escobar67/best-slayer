# Epic XP & niveaux, story 003 : partage d'XP par proximité (GDD R3, F4, CA-05)
extends GdUnitTestSuite

const XpDistributor := preload("res://src/gameplay/progression/xp_distributor.gd")
const GameData := preload("res://src/core/game_data.gd")

const SHARE_DISTANCE := 15.0  # GDD F4
const GEM := 5.0


func test_xp_share_solo_picker_gets_full_value() -> void:
	var gains := XpDistributor.shares(0, [Vector3.ZERO], [true], GEM)
	assert_array(gains).is_equal([GEM])


## CA-05 : deux héros à moins de 15 m du ramasseur reçoivent toute la valeur.
func test_xp_share_two_allies_within_range_get_full_value() -> void:
	var pos := [Vector3.ZERO, Vector3(10, 0, 0), Vector3(0, 0, -14.9)]
	var gains := XpDistributor.shares(0, pos, [true, true, true], GEM, SHARE_DISTANCE, 1.0)
	assert_array(gains).is_equal([GEM, GEM, GEM])


func test_xp_share_far_ally_gets_nothing() -> void:
	var pos := [Vector3.ZERO, Vector3(15.0, 0, 0), Vector3(20, 0, 0)]
	var gains := XpDistributor.shares(0, pos, [true, true, true], GEM, SHARE_DISTANCE, 1.0)
	assert_array(gains).is_equal([GEM, 0.0, 0.0])  # « à moins de » : 15 m pile est exclu


func test_xp_share_distance_is_flat() -> void:
	var pos := [Vector3.ZERO, Vector3(12, 9, 0)]  # 15 m en 3D, 12 m à plat
	var gains := XpDistributor.shares(0, pos, [true, true], GEM, SHARE_DISTANCE, 1.0)
	assert_float(gains[1]).is_equal(GEM)


func test_xp_share_dead_ally_excluded() -> void:
	var pos := [Vector3.ZERO, Vector3(2, 0, 0)]
	var gains := XpDistributor.shares(0, pos, [true, false], GEM, SHARE_DISTANCE, 1.0)
	assert_array(gains).is_equal([GEM, 0.0])


func test_xp_share_measured_from_picker() -> void:
	var pos := [Vector3(30, 0, 0), Vector3.ZERO, Vector3(25, 0, 0)]
	var gains := XpDistributor.shares(1, pos, [true, true, true], GEM, SHARE_DISTANCE, 1.0)
	assert_array(gains).is_equal([0.0, GEM, 0.0])


func test_xp_share_fraction_applies_to_allies_only() -> void:
	var pos := [Vector3.ZERO, Vector3(1, 0, 0)]
	var gains := XpDistributor.shares(0, pos, [true, true], 4.0, SHARE_DISTANCE, 0.5)
	assert_array(gains).is_equal([4.0, 2.0])


## Décision côté serveur uniquement : un client ne distribue rien.
func test_xp_share_client_distributes_nothing() -> void:
	var pos := [Vector3.ZERO, Vector3(1, 0, 0)]
	var gains := XpDistributor.shares(0, pos, [true, true], GEM, SHARE_DISTANCE, 1.0, false)
	assert_array(gains).is_equal([0.0, 0.0])


func test_xp_share_settings_read_from_data() -> void:
	GameData.reset()
	var cfg := XpDistributor.settings(GameData.get_domain("progression"))
	assert_float(cfg["distance"]).is_equal(SHARE_DISTANCE)
	assert_float(cfg["fraction"]).is_equal(1.0)
