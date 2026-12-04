extends GdUnitTestSuite
## Audit du 2026-12-04, point 6 (GDD Contrôleur du héros F7, `hero_controller.json > input > buffer_seconds`) : un clic
## pendant un coup n'est gardé en mémoire que dans la dernière fenêtre de la mémoire d'entrée avant la fin du coup ; un
## clic au tout début d'un coup est oublié. Chez Sévère, un clic pendant le retour des croissants n'est plus effacé :
## il part dès qu'un croissant est revenu.

const Hub := preload("res://src/levels/hub/hub.tscn")
const Menu := preload("res://src/ui/main_menu.tscn")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const GameData := preload("res://src/core/game_data.gd")

var _root: Node3D
var _previous_hero: String
var _attacks := 0


func before_test() -> void:
	_previous_hero = MatchSettings.hero
	_attacks = 0
	_root = Node3D.new()
	add_child(_root)


func after_test() -> void:
	MatchSettings.hero = _previous_hero
	_root.queue_free()
	await get_tree().process_frame


func _hero(id: String) -> CharacterBody3D:
	var menu := Menu.instantiate()
	_root.add_child(menu)
	menu._select_hero(id)
	var hub := Hub.instantiate()
	_root.add_child(hub)
	var hero: CharacterBody3D = hub.player
	hero.set_physics_process(false)
	await get_tree().physics_frame
	await get_tree().physics_frame
	_tick(hero, 0, 30)   # posé au sol
	hero.attacked.connect(func(_step: int) -> void: _attacks += 1)
	return hero


func _tick(hero: Node, buttons := 0, count := 1) -> void:
	for i in count:
		hero.submit_frame(InputFrame.make(0, Vector2.ZERO, 0.0, buttons if i == 0 else 0, 0))
		hero._physics_process(1.0 / 60.0)


func _buffer_ticks() -> int:
	return roundi(float(GameData.get_domain("hero_controller")["input"]["buffer_seconds"]) * 60.0)


func _ticks_left(hero: Node) -> int:
	return int(hero.get("_attack_runner").ticks_left())


func test_click_at_the_start_of_a_swing_is_forgotten() -> void:
	# Arrange : premier coup lancé, il lui reste plus que la mémoire d'entrée
	var hero := await _hero("fantassin")
	_tick(hero, InputFrame.ATTACK, 1)
	assert_int(_attacks).is_equal(1)
	assert_int(_ticks_left(hero)).is_greater(_buffer_ticks() + 1)
	# Act : clic au tout début du coup, puis rien jusqu'à bien après la fin du coup
	_tick(hero, InputFrame.ATTACK, 1)
	_tick(hero, 0, 60)
	# Assert : aucun coup de plus
	assert_int(_attacks).is_equal(1)


func test_click_just_before_the_end_of_a_swing_chains() -> void:
	# Arrange : premier coup lancé, avancé jusqu'à ses derniers ticks
	var hero := await _hero("fantassin")
	_tick(hero, InputFrame.ATTACK, 1)
	while _ticks_left(hero) > _buffer_ticks():
		_tick(hero, 0, 1)
	# Act : clic dans la mémoire d'entrée
	_tick(hero, InputFrame.ATTACK, 1)
	_tick(hero, 0, _buffer_ticks() + 2)
	# Assert : le deuxième coup est parti tout seul
	assert_int(_attacks).is_equal(2)


func test_severe_click_while_crescents_return_fires_when_one_is_back() -> void:
	# Arrange : Sévère lance ses croissants jusqu'à ce qu'aucun ne soit disponible (retour ou séparation)
	var hero := await _hero("severe")
	var crescents: RefCounted = hero.get("_roster_kit").crescents
	var guard := 0
	while (crescents.next_step() >= 0 or bool(hero.get("is_attacking"))) and guard < 600:
		_tick(hero, InputFrame.ATTACK if crescents.next_step() >= 0 and not bool(hero.get("is_attacking")) else 0, 1)
		guard += 1
	assert_int(crescents.next_step()).is_equal(-1)
	assert_bool(bool(hero.get("is_attacking"))).is_false()
	var before := _attacks
	# Act : clic pendant le retour, puis rien jusqu'au retour d'un croissant
	_tick(hero, InputFrame.ATTACK, 1)
	guard = 0
	while crescents.next_step() < 0 and guard < 600:
		_tick(hero, 0, 1)
		guard += 1
	_tick(hero, 0, 2)
	# Assert : le clic gardé a lancé un coup
	assert_int(_attacks).is_equal(before + 1)
