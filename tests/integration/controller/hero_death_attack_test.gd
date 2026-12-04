extends GdUnitTestSuite
## Audit du 2026-12-04, point 21 (GDD Contrôleur du héros, mort et réapparition) : un héros tué pendant un coup ou une
## ruée (Estoc chargé, attaque en dash) ne reprend pas ce coup à sa réapparition. Avant la correction, seule Brèche
## remettait son attaque à zéro à la mort.

const HEROES := ["fantassin", "severe", "breche", "demain_9"]


func _hero(id: String) -> Node:
	var p: Node = auto_free((load("res://src/gameplay/player/player.tscn") as PackedScene).instantiate())
	p.set("is_local", false)
	p.set("use_roster_selection", false)
	p.set("hero_id", id)
	add_child(p)
	return p


func test_hero_killed_mid_rush_respawns_without_an_attack_in_progress() -> void:
	for id: String in HEROES:
		# Arrange : ruée en cours (attaque en dash, 10 ticks restants)
		var p := _hero(id)
		await get_tree().process_frame
		p.set("is_attacking", true)
		p.set("_special_kind", "dash")
		p.set("_strike_ticks_left", 10)
		p.set("_attack_buffered", true)
		# Act
		p.call("_die")
		p.call("respawn", Vector3.ZERO, 1.0)
		# Assert
		assert_bool(bool(p.get("is_attacking"))).override_failure_message("%s attaque encore" % id).is_false()
		assert_int(int(p.get("_strike_ticks_left"))).override_failure_message("%s : ruée restante" % id).is_equal(0)
		assert_str(str(p.get("_special_kind"))).override_failure_message("%s : coup spécial restant" % id).is_empty()
		assert_bool(bool(p.get("_attack_buffered"))).override_failure_message("%s : clic gardé" % id).is_false()
