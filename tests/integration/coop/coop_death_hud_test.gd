extends GdUnitTestSuite
## Plan multijoueur E04 : HUD de combat en coop — compte à rebours du héros local en grand, alliés à terre en ligne
## discrète, pas de compteur de vies. Vraie arène, 2 héros (local en emplacement 1). GDD Multijoueur PVE M1, M3.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const HudExtraScript := preload("res://src/ui/hud_extra.gd")
const Model := preload("res://src/ui/combat_hud_model.gd")
const Rng := preload("res://src/core/rng.gd")

var fixture: RefCounted
var arena: Node
var server: Node


func before_test() -> void:
	fixture = Fixture.new()


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")


func _start() -> void:
	fixture.call("begin", Fixture.party(1, 1, false), "coop")
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 2)


func _extra() -> Control:
	for c in arena.find_children("*", "Control", true, false):
		if c.get_script() == HudExtraScript:
			return c as Control
	return null


func test_ally_down_shows_discreet_line_not_local_countdown() -> void:
	# Arrange
	await _start()
	var extra := _extra()
	assert_object(extra).is_not_null()
	# Act : l'allié de l'emplacement 2 tombe
	(server.call("hero_in_slot", 2) as Node).call("_die")
	await get_tree().process_frame
	await get_tree().process_frame
	# Assert
	var allies := extra.get("_allies_label") as Label
	var own := extra.get("_respawn_label") as Label
	assert_bool(allies.visible).is_true()
	assert_str(allies.text).contains("J2")
	assert_bool(own.visible).is_false()
	assert_bool((extra.get("_lives_label") as Label).visible).is_false()


func test_local_hero_down_shows_big_countdown() -> void:
	await _start()
	var extra := _extra()
	(server.call("hero_in_slot", 1) as Node).call("_die")
	await get_tree().process_frame
	await get_tree().process_frame
	var own := extra.get("_respawn_label") as Label
	assert_bool(own.visible).is_true()
	assert_str(own.text).starts_with(Model.coop_respawn_text(4.0, 0.0).substr(0, 12))


func test_coop_texts_come_from_translations() -> void:
	# Les clés existent dans assets/i18n/fr.po (sinon tr renvoie la clé brute)
	assert_str(Model.coop_respawn_text(4.5, 0.0)).is_equal("Réapparition dans 4.5 s")
	assert_str(Model.coop_respawn_text(-1.0, 0.5)).is_equal("À terre : un allié doit vous relever\nUn allié vous relève : 50 %")
	assert_str(Model.ally_down_text(3, 7.2)).is_equal("Allié J3 à terre · 8 s")
	assert_str(Model.ally_down_text(2, -1.0)).is_equal("Allié J2 à terre · à relever")
