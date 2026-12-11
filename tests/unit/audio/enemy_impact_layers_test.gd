extends GdUnitTestSuite
## Son d'impact en 2 couches par type d'ennemi (2026-11-26) : chaque type commun a une « claque » et une « masse »,
## faites de fichiers déjà présents dans la banque ; pas de couche sur un boss, un héros, des dégâts sur la durée ou
## un coup qui ne vient pas d'un héros.

const AudioService := preload("res://src/core/audio_service.gd")
const DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")
const TYPES := ["faucheur", "tireur", "tank", "petard", "fissureur"]


func _cfg() -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/audio.json"))


func _packet(team := "hero", soft := false, dmg := 10) -> RefCounted:
	var p: RefCounted = DamagePacket.make(10.0, Vector3.ZERO, 0.0)
	p.set("team", team)
	p.set("soft", soft)
	p.set("final_damage", dmg)
	return p


func _enemy(id: String, group := "enemy") -> Node:
	var n: Node = auto_free(Node3D.new())
	n.set_script(load("res://tests/unit/audio/fixtures/fake_enemy.gd"))
	n.set("enemy_id", id)
	n.add_to_group(group)
	return n


func test_every_enemy_type_has_two_layers_made_of_existing_files() -> void:
	var cfg := _cfg()
	var events: Dictionary = cfg["events"]
	for t: String in TYPES:
		var layers: Array = (cfg["enemy_impacts"] as Dictionary).get(t, [])
		assert_int(layers.size()).override_failure_message("%s : %d couches" % [t, layers.size()]).is_equal(2)
		for layer: String in layers:
			assert_bool(events.has(layer)).override_failure_message(layer + " absent de events").is_true()
			for f: Variant in (events[layer] as Dictionary)["files"]:
				assert_bool(FileAccess.file_exists("res://assets/audio/sfx/" + str(f))) \
					.override_failure_message("%s : fichier %s introuvable" % [layer, f]).is_true()


func test_layers_never_outrank_hero_sounds_and_stay_short() -> void:
	var events: Dictionary = _cfg()["events"]
	for t: String in TYPES:
		for layer: String in (_cfg()["enemy_impacts"] as Dictionary)[t]:
			var ev: Dictionary = events[layer]
			assert_int(int(ev["priority"])).is_equal(4)
			assert_float(float(ev.get("pitch", 1.0))).is_between(0.5, 2.0)
			assert_float(float(ev["volume_db"])).is_less_equal(-6.0)


func test_layers_follow_the_type_of_the_target() -> void:
	var cfg := _cfg()
	assert_array(AudioService.impact_layers(cfg, _packet(), _enemy("tank"))) \
		.contains_exactly(["imp_tank_claque", "imp_tank_masse"])
	assert_array(AudioService.impact_layers(cfg, _packet(), _enemy("petard"))) \
		.contains_exactly(["imp_petard_claque", "imp_petard_masse"])


func test_no_layer_for_boss_hero_soft_enemy_team_or_zero_damage() -> void:
	var cfg := _cfg()
	assert_array(AudioService.impact_layers(cfg, _packet(), _enemy("faucheur", "boss"))).is_empty()
	assert_array(AudioService.impact_layers(cfg, _packet(), _enemy("faucheur", "player"))).is_empty()
	assert_array(AudioService.impact_layers(cfg, _packet("hero", true), _enemy("faucheur"))).is_empty()
	assert_array(AudioService.impact_layers(cfg, _packet("enemy"), _enemy("faucheur"))).is_empty()
	assert_array(AudioService.impact_layers(cfg, _packet("hero", false, 0), _enemy("faucheur"))).is_empty()
	assert_array(AudioService.impact_layers(cfg, _packet(), _enemy("inconnu"))).is_empty()
