extends GdUnitTestSuite
## Plan multijoueur E06a : en coop, rien ne met la partie en pause (GDD Multijoueur PVE, règle commune 2). Échap ouvre
## le menu PAR-DESSUS le jeu qui continue ; le Forgeron et le Marchand s'ouvrent sans pause (le héros reste
## vulnérable). Toutes les demandes passent par `MatchServer.set_paused`, qui les refuse hors solo. Le solo garde sa
## pause (tests existants `tests/integration/menus/pause_menu_test.gd`, `forge_shop_test.gd`, `events_director_test.gd`).
## Arène réelle en coop, sans bot.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const PauseMenu := preload("res://src/ui/pause_menu.gd")
const Rng := preload("res://src/core/rng.gd")

var fixture: RefCounted
var arena: Node
var server: Node
var player: Node3D


func before_test() -> void:
	fixture = Fixture.new()


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	Input.action_release(&"move_forward")
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")


func _start(players: Array = Fixture.party(1, 1, false)) -> void:
	fixture.call("begin", players, "coop")
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, players.size())
	player = arena.get_node("Player") as Node3D


func _pause_menu() -> CanvasLayer:
	return arena.find_children("*", "CanvasLayer", true, false).filter(func(n: Node) -> bool:
		return n.get_script() == PauseMenu)[0]


## Vrai si l'horloge du serveur avance encore d'au moins `frames` ticks. `physics_frame` est émis AU DÉBUT du pas de
## physique, avant le tick du serveur : on attend donc un pas de plus.
func _ticking(frames: int) -> bool:
	var before := int(server.get("tick"))
	for i in frames + 1:
		await get_tree().physics_frame
	return int(server.get("tick")) >= before + frames


func test_set_paused_is_ignored_in_coop() -> void:
	# Arrange
	await _start()
	# Act
	server.call("set_paused", true)
	# Assert
	assert_bool(get_tree().paused).is_false()
	assert_bool(await _ticking(3)).is_true()


## Échap : le menu s'ouvre par-dessus le jeu, la souris est libérée, l'horloge du serveur continue.
func test_escape_in_coop_opens_the_menu_without_stopping_the_tick() -> void:
	# Arrange
	await _start()
	var menu := _pause_menu()
	var esc := InputEventAction.new()
	esc.action = &"ui_cancel"
	esc.pressed = true
	# Act
	menu.call("_input", esc)
	# Assert
	assert_bool(bool(menu.get("_open"))).is_true()
	assert_bool(get_tree().paused).is_false()
	assert_bool(await _ticking(3)).is_true()
	assert_int(Input.mouse_mode).is_equal(Input.MOUSE_MODE_VISIBLE)
	assert_bool((menu.get("_coop_note") as Label).visible).is_true()
	assert_bool((menu.get("_suspend_button") as Button).disabled).is_true()


## Fermer le menu en coop ne « reprend » rien : la partie n'était pas en pause.
func test_closing_the_menu_in_coop_leaves_the_game_running() -> void:
	# Arrange
	await _start()
	var menu := _pause_menu()
	menu.call("open")
	# Act
	menu.call("close")
	# Assert
	assert_bool(bool(menu.get("_open"))).is_false()
	assert_bool(get_tree().paused).is_false()
	assert_bool(await _ticking(2)).is_true()


## Forgeron en coop (entre les vagues) : l'écran s'ouvre pour le joueur local, avec les voies de SON héros, sans pause.
func test_forge_screen_in_coop_opens_without_stopping_the_tick() -> void:
	# Arrange
	await _start()
	var shop: Node = arena.get_node("HUD/ForgeShop")
	# Act
	shop.call("open")
	# Assert
	assert_bool((shop.get("_panel") as Control).visible).is_true()
	assert_bool(get_tree().paused).is_false()
	assert_bool(await _ticking(3)).is_true()
	assert_int((shop.get("_track_buttons") as Dictionary).size()).is_greater(0)
	assert_str(str(shop.get("_tracks_for"))).is_equal(str(player.get("hero_id")))
	assert_array(server.call("break_busy_slots")).is_equal([1])   # la pause à plusieurs attend ce joueur
	# Fermeture : toujours rien en pause
	shop.call("_close")
	assert_bool(get_tree().paused).is_false()
	assert_array(server.call("break_busy_slots")).is_empty()


## Marchand en coop, même seul dans la partie (mode explicite, pas le nombre de héros) : l'étal s'ouvre sans pause.
func test_merchant_in_coop_opens_without_pause_even_alone() -> void:
	# Arrange
	await _start(Fixture.party(1, 0, false))
	var events: Node = arena.get_node("WaveManager").get("events")
	events.call("start_event", "marchand_louche")
	var shop: Node = arena.get_node("HUD/MerchantShop")
	await _on_poi(events)
	# Act
	events.call("open_merchant", player)
	await get_tree().process_frame
	# Assert
	assert_bool(bool(shop.call("is_open"))).is_true()
	assert_bool(get_tree().paused).is_false()
	assert_bool(await _ticking(3)).is_true()
	assert_bool(bool(shop.call("is_open"))).is_true()   # le héros est resté au marchand
	# Pause à plusieurs (retour du test du 2026-11-22) : l'étal ouvert retient la pause entre les vagues, fermé non
	assert_array(server.call("break_busy_slots")).is_equal([1])
	shop.call("_close")
	assert_array(server.call("break_busy_slots")).is_empty()


# --- Commandes retenues derrière un menu (relecture G1, bloquant) ------------------------------------------------------

## Pose le point d'intérêt actif sous le héros local et attend que la zone l'ait vu.
func _on_poi(events: Node) -> void:
	(events.call("poi") as Node3D).global_position = player.global_position
	for i in 4:
		await get_tree().physics_frame


func _horizontal(p: Vector3) -> Vector2:
	return Vector2(p.x, p.z)


## Avancer avec le menu pause ouvert : le héros ne bouge pas (le jeu continue derrière). Menu fermé : il avance.
func test_move_key_held_behind_the_pause_menu_does_not_move_the_hero() -> void:
	# Arrange
	await _start()
	var menu := _pause_menu()
	menu.call("open")
	var start := _horizontal(player.global_position)
	# Act
	Input.action_press(&"move_forward")
	for i in 20:
		await get_tree().physics_frame
	var behind_menu := _horizontal(player.global_position)
	menu.call("close")
	for i in 20:
		await get_tree().physics_frame
	Input.action_release(&"move_forward")
	# Assert
	assert_float(behind_menu.distance_to(start)).is_less(0.01)
	assert_float(_horizontal(player.global_position).distance_to(start)).is_greater(0.5)


## Interagir derrière le menu pause, sur l'Autel : aucun pacte (ni maintenant, ni à la fermeture du menu).
func test_interact_behind_the_pause_menu_makes_no_pact() -> void:
	# Arrange
	await _start()
	var events: Node = arena.get_node("WaveManager").get("events")
	events.call("start_event", "autel_pacte")
	await _on_poi(events)
	var menu := _pause_menu()
	menu.call("open")
	var ev := InputEventAction.new()
	ev.action = &"interact"
	ev.pressed = true
	# Act
	player.get_node("LocalInput").call("_unhandled_input", ev)
	for i in 3:
		await get_tree().physics_frame
	menu.call("close")
	for i in 3:
		await get_tree().physics_frame
	# Assert
	assert_int(int(events.call("pacts_of", player))).is_equal(0)


## Forgeron ouvert en coop : il se ferme quand la vague démarre (plus disponible), et rend les commandes au héros.
func test_forge_screen_closes_when_the_wave_starts() -> void:
	# Arrange
	await _start()
	var shop: Node = arena.get_node("HUD/ForgeShop")
	shop.call("open")
	var director = arena.get_node("WaveManager")
	# Act
	director.current_wave = 1
	director._enter(director.Phase.WAVE)
	await get_tree().process_frame
	# Assert
	assert_bool((shop.get("_panel") as Control).visible).is_false()
	assert_int(int(player.get_node("LocalInput").get("blocked"))).is_equal(0)


## Forgeron ouvert en coop au moment où le héros local tombe : l'écran se ferme.
func test_forge_screen_closes_when_the_local_hero_dies() -> void:
	# Arrange
	await _start()
	var shop: Node = arena.get_node("HUD/ForgeShop")
	shop.call("open")
	# Act
	player.call("_die")
	await get_tree().process_frame
	# Assert
	assert_bool((shop.get("_panel") as Control).visible).is_false()


## Étal ouvert en coop : il se ferme quand le héros s'éloigne du marchand ; un achat de loin est refusé par le serveur.
func test_merchant_shop_closes_when_the_hero_walks_away_and_far_buy_is_refused() -> void:
	# Arrange
	await _start()
	var events: Node = arena.get_node("WaveManager").get("events")
	events.call("start_event", "marchand_louche")
	server.call("grant", 1, {"gold": 900})
	await _on_poi(events)
	var shop: Node = arena.get_node("HUD/MerchantShop")
	events.call("open_merchant", player)
	await get_tree().process_frame
	assert_bool(bool(shop.call("is_open"))).is_true()
	# Act
	player.global_position += Vector3(12.0, 0.0, 0.0)
	for i in 4:
		await get_tree().physics_frame
	await get_tree().process_frame
	# Assert
	assert_bool(bool(shop.call("is_open"))).is_false()
	assert_str(str(events.call("buy_refusal", player, 0))).is_equal(tr("Trop loin du marchand"))


# --- Abandon par le menu pause en coop -----------------------------------------------------------------------------

## « Abandonner » confirmé en coop : seul le joueur local quitte la partie, qui continue ; il part au hub.
func test_abandon_from_the_pause_menu_in_coop_leaves_alone_and_goes_to_the_hub() -> void:
	# Arrange
	await _start()
	var menu := _pause_menu()
	var went: Array = []
	menu.set("change_scene", func(path: String) -> void: went.append(path))
	menu.call("open")
	# Act
	menu.call("_abandon_and_leave")
	# Assert
	assert_bool(bool(server.call("has_left", 1))).is_true()
	assert_bool(bool(server.call("is_over"))).is_false()
	assert_array(went).is_equal([PauseMenu.HUB_SCENE])
	assert_bool(bool(menu.get("_open"))).is_false()
