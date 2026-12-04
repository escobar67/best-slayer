extends GdUnitTestSuite
## Audit du 2026-12-04, point 56 : le dash annule l'Estoc chargé du Fantassin, comme toute attaque en cours
## (GDD Contrôleur du héros, règle 3 « Annule une attaque en cours » ; GDD Héros & compétences > Règles communes :
## « un dash [...] annulent la charge »). Avant la correction, la ruée de l'Estoc ignorait le dash.

const Hub := preload("res://src/levels/hub/hub.tscn")
const Menu := preload("res://src/ui/main_menu.tscn")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const A := InputFrame.ATTACK

var _root: Node3D
var _previous_hero: String


func before_test() -> void:
	_previous_hero = MatchSettings.hero
	_root = Node3D.new()
	add_child(_root)


func after_test() -> void:
	MatchSettings.hero = _previous_hero
	_root.queue_free()
	await get_tree().process_frame


func _hero() -> CharacterBody3D:
	var menu := Menu.instantiate()
	_root.add_child(menu)
	menu._select_hero("fantassin")
	var hub := Hub.instantiate()
	_root.add_child(hub)
	var hero: CharacterBody3D = hub.player
	hero.set_physics_process(false)
	await get_tree().physics_frame
	await get_tree().physics_frame
	_tick(hero, 0, 30)   # posé au sol
	return hero


## `count` ticks ; `buttons` est appuyé au premier tick seulement, `held` est tenu à chaque tick.
func _tick(hero: Node, buttons := 0, count := 1, held := 0) -> void:
	for i in count:
		hero.submit_frame(InputFrame.make(0, Vector2(0.0, -1.0), 0.0, buttons if i == 0 else 0, held))
		hero._physics_process(1.0 / 60.0)


## Clic maintenu jusqu'à la pleine charge (sans relâcher).
func _charge_fully(hero: Node) -> void:
	var c: Dictionary = hero.hero["combos"]["charge"]
	_tick(hero, A, 1, A)
	_tick(hero, 0, int(c["hold_ticks"]) + int(c["full_ticks"]) + 2, A)
	assert_bool(hero.is_charging()).is_true()


func test_dash_during_the_charged_thrust_rush_cancels_it_and_dashes() -> void:
	# Arrange : Estoc chargé relâché, la ruée est en cours
	var hero := await _hero()
	await _charge_fully(hero)
	_tick(hero, 0, 1)
	assert_str(str(hero.get("_special_kind"))).is_equal("charge")
	assert_int(int(hero.get("_strike_ticks_left"))).is_greater(1)
	# Act : dash pendant la ruée
	_tick(hero, InputFrame.DASH, 1)
	# Assert : le dash part, l'Estoc est annulé
	assert_bool(bool(hero.get("is_dashing"))).is_true()
	assert_int(int(hero.get("_strike_ticks_left"))).is_equal(0)
	assert_str(str(hero.get("_special_kind"))).is_equal("")
	assert_bool(bool(hero.get("is_attacking"))).is_false()


func test_dash_while_charging_cancels_the_charge_and_dashes() -> void:
	# Arrange : clic toujours maintenu, charge pleine
	var hero := await _hero()
	await _charge_fully(hero)
	# Act
	_tick(hero, InputFrame.DASH, 1, A)
	# Assert
	assert_bool(bool(hero.get("is_dashing"))).is_true()
	assert_bool(hero.is_charging()).is_false()
