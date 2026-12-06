extends GdUnitTestSuite
## État d'emplacement hôte → invité (`src/net/slot_delta.gd`) : seules les clés changées partent, le premier envoi
## est complet, la barre d'XP part toujours entière.

const SlotDelta := preload("res://src/net/slot_delta.gd")


func _state() -> Dictionary:
	return {
		"rerolls": 2, "economy": true, "wallet": {"gold": 10},
		"forge": {"ok": true, "state": {}, "offer": {"tracks": []}, "cost": 3, "refusals": {"t_a": "", "m_b": "cost"}},
		"xp": 4, "needed": 10, "level": 2, "pacts": 1,
	}


func test_diff_from_empty_sends_the_whole_state() -> void:
	# Arrange
	var cur := _state()
	# Act
	var got := SlotDelta.diff({}, cur)
	# Assert
	assert_dict(got).is_equal(cur)


func test_diff_without_change_is_empty() -> void:
	# Arrange
	var prev := _state()
	var cur := _state()
	# Act
	var got := SlotDelta.diff(prev, cur)
	# Assert
	assert_dict(got).is_empty()


func test_diff_wallet_change_sends_only_the_wallet() -> void:
	# Arrange : une pièce ramassée, la forge ne bouge pas
	var prev := _state()
	var cur := _state()
	cur["wallet"] = {"gold": 11}
	# Act
	var got := SlotDelta.diff(prev, cur)
	# Assert
	assert_dict(got).is_equal({"wallet": {"gold": 11}})


func test_diff_xp_change_sends_the_whole_xp_group() -> void:
	# Arrange : une gemme d'XP, ni le seuil ni le niveau ne changent
	var prev := _state()
	var cur := _state()
	cur["xp"] = 5
	# Act
	var got := SlotDelta.diff(prev, cur)
	# Assert : l'invité lit xp et needed ensemble
	assert_dict(got).is_equal({"xp": 5, "needed": 10, "level": 2})


func test_diff_nested_forge_change_sends_the_forge() -> void:
	# Arrange : un refus de la forge change (portefeuille trop bas)
	var prev := _state()
	var cur := _state()
	cur["forge"] = (cur["forge"] as Dictionary).duplicate(true)
	cur["forge"]["refusals"]["t_a"] = "cost"
	# Act
	var got := SlotDelta.diff(prev, cur)
	# Assert
	assert_dict(got).contains_keys(["forge"])
	assert_int(got.size()).is_equal(1)


func test_diff_new_key_is_sent() -> void:
	# Arrange : les gains de méta apparaissent à la vague 2
	var prev := _state()
	var cur := _state()
	cur["run"] = {"shards": 3}
	# Act
	var got := SlotDelta.diff(prev, cur)
	# Assert
	assert_dict(got).is_equal({"run": {"shards": 3}})
