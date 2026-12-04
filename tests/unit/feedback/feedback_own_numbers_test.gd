# Chiffres de dégâts en coop : chaque joueur ne voit que les siens (décision de Juan David du 2026-12-04, après le
# test coop à 3 où un seul chiffre additionnait les coups de tous les joueurs sur le boss).
extends GdUnitTestSuite

const FeedbackService := preload("res://src/core/feedback_service.gd")
const DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")
const LOCAL := 2
const OTHER := 3


func test_own_hits_show_a_number() -> void:
	# Arrange / Act / Assert
	assert_bool(FeedbackService.shows_number_for(LOCAL, LOCAL)).is_true()


func test_another_players_hits_show_no_number() -> void:
	# Arrange / Act / Assert
	assert_bool(FeedbackService.shows_number_for(OTHER, LOCAL)).is_false()


func test_hits_not_from_a_hero_always_show_a_number() -> void:
	# Arrange / Act / Assert : ennemis, pièges, explosion du Pétard (emplacement 0)
	assert_bool(FeedbackService.shows_number_for(0, LOCAL)).is_true()


func test_attacker_slot_comes_from_the_hero_source() -> void:
	# Arrange
	var hero: Node = auto_free(Node.new())
	var p: RefCounted = DamagePacket.make(10.0, Vector3.ZERO)
	p.attacker_slot = OTHER
	# Act : une source qui n'est pas un héros laisse l'emplacement reçu du réseau
	p.source = hero
	var from_network := FeedbackService.attacker_slot(p)
	p.source = null
	var no_source := FeedbackService.attacker_slot(p)
	# Assert
	assert_int(from_network).is_equal(OTHER)
	assert_int(no_source).is_equal(OTHER)


func test_attacker_slot_reads_the_slot_of_a_hero_source() -> void:
	# Arrange : un nœud du groupe « player » avec une propriété `slot`
	var hero := Node3D.new()
	var script := GDScript.new()
	script.source_code = "extends Node3D\nvar slot := 0\n"
	script.reload()
	hero.set_script(script)
	hero.set("slot", LOCAL)
	hero.add_to_group(&"player")
	auto_free(hero)
	var p: RefCounted = DamagePacket.make(10.0, Vector3.ZERO)
	# Act
	p.source = hero
	var slot := FeedbackService.attacker_slot(p)
	# Assert
	assert_int(slot).is_equal(LOCAL)
