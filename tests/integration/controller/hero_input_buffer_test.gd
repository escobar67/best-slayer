extends GdUnitTestSuite
## Audit du 2026-12-04, point 5 (GDD Contrôleur du héros F7, `hero_controller.json > input > buffer_seconds`) : un appui
## sur dash ou saut fait un peu trop tôt (fin de recharge, héros en l'air) n'est pas perdu, il part dès que l'action
## devient possible, dans la limite de la mémoire d'entrée. Au-delà, il est oublié.

const Hub := preload("res://src/levels/hub/hub.tscn")
const Menu := preload("res://src/ui/main_menu.tscn")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const GameData := preload("res://src/core/game_data.gd")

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


func _tick(hero: Node, buttons := 0, count := 1) -> void:
	for i in count:
		hero.submit_frame(InputFrame.make(0, Vector2(0.0, -1.0), 0.0, buttons if i == 0 else 0, 0))
		hero._physics_process(1.0 / 60.0)


func _buffer_ticks() -> int:
	return roundi(float(GameData.get_domain("hero_controller")["input"]["buffer_seconds"]) * 60.0)


func test_dash_pressed_just_before_the_cooldown_ends_still_dashes() -> void:
	# Arrange : recharge du dash qui finit dans 3 ticks
	var hero := await _hero()
	hero.set("_dash_cd_ticks", 3)
	# Act : appui maintenant, puis rien
	_tick(hero, InputFrame.DASH, 1)
	_tick(hero, 0, 4)
	# Assert
	assert_bool(bool(hero.get("is_dashing"))).is_true()


func test_dash_pressed_too_early_is_forgotten() -> void:
	# Arrange : recharge plus longue que la mémoire d'entrée
	var hero := await _hero()
	hero.set("_dash_cd_ticks", _buffer_ticks() + 6)
	# Act
	_tick(hero, InputFrame.DASH, 1)
	_tick(hero, 0, _buffer_ticks() + 8)
	# Assert
	assert_bool(bool(hero.get("is_dashing"))).is_false()


func test_jump_pressed_while_stunned_jumps_when_it_ends() -> void:
	# Arrange : étourdi 3 ticks encore (le saut est refusé pendant)
	var hero := await _hero()
	hero.set("_stagger_ticks", 3)
	# Act
	_tick(hero, InputFrame.JUMP, 1)
	_tick(hero, 0, 4)
	# Assert : le héros a quitté le sol en montant
	assert_float(hero.velocity.y).is_greater(0.0)
