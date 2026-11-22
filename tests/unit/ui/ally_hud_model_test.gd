extends GdUnitTestSuite
## Plan multijoueur E22 : portraits des alliés (GDD HUD de combat R1 « haut droite », GDD Multijoueur PVE L5 et
## offres 14). Calcul pur : une ligne par allié, sans le joueur local ; vie, niveau, offres, état à terre en texte.

const Model := preload("res://src/ui/ally_hud_model.gd")

const HEROES := [
	{"slot": 3, "hero_id": "severe", "hp": 30.0, "hp_max": 120.0},
	{"slot": 1, "hero_id": "fantassin", "hp": 100.0, "hp_max": 100.0},
	{"slot": 2, "hero_id": "breche", "hp": 40.0, "hp_max": 80.0},
]


func _tr(key: String) -> String:
	return {"hud.ally.down": "À terre · retour {seconds} s", "hud.ally.revive_only": "À terre · à relever",
		"hud.ally.reviving": "relevé {percent} %"}.get(key, key)


func test_rows_list_allies_by_slot_without_the_local_player() -> void:
	# Act
	var rows := Model.rows(HEROES, 1, [], {2: {"level": 3, "offers": 2}, 3: {"level": 5, "offers": 0}})
	# Assert
	assert_int(rows.size()).is_equal(2)
	assert_int(int(rows[0]["slot"])).is_equal(2)
	assert_float(float(rows[0]["hp_ratio"])).is_equal_approx(0.5, 0.0001)
	assert_int(int(rows[0]["level"])).is_equal(3)
	assert_int(int(rows[0]["offers"])).is_equal(2)
	assert_bool(bool(rows[0]["down"])).is_false()
	assert_int(int(rows[1]["slot"])).is_equal(3)
	assert_float(float(rows[1]["hp_ratio"])).is_equal_approx(0.25, 0.0001)


func test_downed_ally_shows_empty_life_and_its_delay_in_text() -> void:
	# Arrange
	var downs := [{"slot": 2, "seconds_left": 11.2, "revive": 0.0, "pos": Vector3.ZERO}]
	# Act
	var row: Dictionary = Model.rows(HEROES, 1, downs, {})[0]
	# Assert
	assert_bool(bool(row["down"])).is_true()
	assert_float(float(row["hp_ratio"])).is_equal(0.0)
	assert_int(int(row["level"])).is_equal(1)   # niveau pas encore reçu : 1
	assert_str(Model.state_text(row, _tr)).is_equal("À terre · retour 12 s")


func test_revive_only_and_revive_progress_are_written() -> void:
	# Arrange : Cauchemar (pas de retour automatique), un allié relève à 40 %
	var downs := [{"slot": 3, "seconds_left": -1.0, "revive": 0.4, "pos": Vector3.ZERO}]
	# Act
	var row: Dictionary = Model.rows(HEROES, 1, downs, {})[1]
	# Assert
	assert_str(Model.state_text(row, _tr)).is_equal("À terre · à relever  ·  relevé 40 %")
	assert_str(Model.state_text(Model.rows(HEROES, 1, [], {})[0], _tr)).is_empty()


func test_disconnected_ally_is_written_as_such() -> void:
	# Arrange : l'allié J2 a perdu sa liaison (héros immobile et invulnérable en attendant son retour, E26)
	var heroes := HEROES.duplicate(true)
	heroes[2]["absent"] = true
	# Act
	var row: Dictionary = Model.rows(heroes, 1, [], {})[0]
	# Assert
	assert_str(Model.state_text(row, func(k: String) -> String: return k)).is_equal("hud.ally.absent")


func test_guest_sees_the_host_as_an_ally() -> void:
	# Act : poste de l'emplacement 2
	var rows := Model.rows(HEROES, 2, [], {})
	# Assert
	assert_array(rows.map(func(r: Dictionary) -> int: return int(r["slot"]))).is_equal([1, 3])
