extends GdUnitTestSuite
## Écrans de fin (GDD HUD de combat R7, CA-08 ; story hud-006) : bilan complet, cause de la défaite, boutons
## « Rejouer » / « Retour au hub », verrou contre les appuis lancés en plein combat.

const Rng := preload("res://src/core/rng.gd")
const Model := preload("res://src/ui/combat_hud_model.gd")
const GameData := preload("res://src/core/game_data.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")

var arena: Node
var wm: Node
var server: Node
var hud: CanvasLayer
var player: Node3D

var _saved_mode := ""
var _saved_profile := {}
var _saved_read_only := false


func before_test() -> void:
	# Ces tests terminent des parties : le profil du joueur est mis de côté puis remis, et n'est pas enregistré
	# (le marqueur « partie en cours » reste écrit puis effacé par le service, comme dans les autres tests).
	_saved_profile = (ProfileService.profile as Dictionary).duplicate(true)
	_saved_read_only = ProfileService.read_only
	ProfileService.read_only = true
	_saved_mode = MatchSettings.mode
	MatchSettings.mode = "complete"   # le mode qui a un plafond de durée (défaite par temps écoulé)
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager")
	server = arena.get_node("MatchServer")
	hud = arena.get_node("HUD") as CanvasLayer
	player = get_tree().get_first_node_in_group("player") as Node3D


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	MatchSettings.mode = _saved_mode
	ProfileService.profile = _saved_profile
	ProfileService.read_only = _saved_read_only


## Écran de fin créé par le HUD. Vérifie d'abord le branchement réel (demandes reliées au HUD, verrou lu dans
## `hud.json`), puis le détache des changements de scène : un test ne doit ni recharger ni quitter l'arène.
func _screen(lock: float) -> Control:
	var screen: Control = hud.get("end_screen")
	if screen == null:
		return null
	var replay := Callable(hud, "_on_replay_requested")
	var to_hub := Callable(hud, "_on_hub_requested")
	assert_bool(screen.is_connected("replay_requested", replay)).is_true()
	assert_bool(screen.is_connected("hub_requested", to_hub)).is_true()
	var data: Dictionary = GameData.get_domain("hud")
	assert_float(float(screen.get("lock"))).is_equal(float(data["end_screen_lock"]))
	assert_float(float(screen.get("lock_quiet"))).is_equal(float(data["end_screen_lock_quiet"]))
	assert_float(float(screen.get("lock_max"))).is_equal(float(data["end_screen_lock_max"]))
	screen.disconnect("replay_requested", replay)
	screen.disconnect("hub_requested", to_hub)
	screen.set("lock", lock)
	return screen


## Compte les demandes émises par l'écran : {"replay": n, "hub": n}.
func _count_requests(screen: Control) -> Dictionary:
	var counts := {"replay": 0, "hub": 0}
	screen.connect("replay_requested", func() -> void: counts["replay"] += 1)
	screen.connect("hub_requested", func() -> void: counts["hub"] += 1)
	return counts


## Appui puis relâchement d'une action d'interface, comme une vraie touche (le bouton valide au relâchement).
func _tap(action: String) -> void:
	for pressed: bool in [true, false]:
		var ev := InputEventAction.new()
		ev.action = action
		ev.pressed = pressed
		Input.parse_input_event(ev)
		Input.flush_buffered_events()
		await get_tree().process_frame


func _texts(node: Node) -> Array[String]:
	var out: Array[String] = []
	for l in node.find_children("*", "Label", true, false):
		if (l as Label).is_visible_in_tree():
			out.append((l as Label).text)
	return out


## Bilan affiché : {LIBELLÉ: valeur}, lu colonne par colonne dans le panneau.
func _stats(screen: Control) -> Dictionary:
	var out := {}
	var row: Node = screen.find_child("Stats", true, false).get_child(0)
	for cell in row.get_children():
		out[(cell.get_child(1) as Label).text] = (cell.get_child(0) as Label).text
	return out


## CA-08 : défaite par temps écoulé → « Temps écoulé », temps, kills, niveau et vague.
func test_defeat_by_time_shows_cause_and_full_summary() -> void:
	# Arrange : niveau 3, 7 kills, vague 4, chrono posé sur le plafond de durée du mode
	player.set("level", 3)
	for i in 7:
		server.call("register_kill")
	wm.set("current_wave", 4)
	var cap := float((server.get("mode_cfg") as Dictionary).get("hard_cap", 0))
	assert_float(cap).is_greater(0.0)
	server.set("tick", int(cap * MatchServerScript.TICKS_PER_SECOND))
	# Act : le serveur constate le temps écoulé au tick suivant
	await get_tree().physics_frame
	await get_tree().process_frame
	# Assert
	assert_str(str(server.get("defeat_reason"))).is_equal("time")
	var screen := _screen(0.0)
	assert_object(screen).is_not_null()
	var texts := _texts(screen)
	assert_bool(texts.has("DÉFAITE")).is_true()
	assert_bool(texts.has("Temps écoulé")).is_true()
	var stats := _stats(screen)
	assert_str(str(stats.get("TEMPS", ""))).is_equal(Model.format_clock(float(wm.get("elapsed"))))
	assert_str(str(stats.get("TEMPS", ""))).is_equal("40:00")
	assert_str(str(stats.get("KILLS", ""))).is_equal("7")
	assert_str(str(stats.get("NIVEAU", ""))).is_equal("3")
	assert_str(str(stats.get("VAGUE ATTEINTE", ""))).is_equal("4")


## CA-08 : Entrée relance une partie. Le focus part sur « Rejouer » ; une seule demande, même si on insiste.
func test_enter_on_focused_replay_button_requests_one_replay() -> void:
	# Arrange
	server.call("lose", "time")
	var screen := _screen(0.0)
	var counts := _count_requests(screen)
	await get_tree().process_frame
	await get_tree().process_frame
	var replay: Button = screen.get("replay_button")
	assert_bool(bool(screen.get("unlocked"))).is_true()
	assert_bool(replay.disabled).is_false()
	assert_bool(replay.has_focus()).is_true()
	assert_str(replay.text).is_equal("Rejouer")
	# Act
	await _tap("ui_accept")
	await _tap("ui_accept")
	# Assert
	assert_int(counts["replay"]).is_equal(1)
	assert_int(counts["hub"]).is_equal(0)


## Verrou : tant que l'écran apparaît, les boutons sont inactifs et ni Entrée ni Échap ne font quoi que ce soit.
func test_buttons_ignore_presses_while_the_screen_is_locked() -> void:
	# Arrange : verrou long, pour que le test ne dépende pas de la vitesse de la machine
	server.call("lose", "no_lives")
	var screen := _screen(60.0)
	var counts := _count_requests(screen)
	await get_tree().process_frame
	# Act
	await _tap("ui_accept")
	await _tap("ui_cancel")
	# Assert
	assert_bool(bool(screen.get("unlocked"))).is_false()
	assert_bool((screen.get("replay_button") as Button).disabled).is_true()
	assert_bool((screen.get("hub_button") as Button).disabled).is_true()
	assert_int(counts["replay"]).is_equal(0)
	assert_int(counts["hub"]).is_equal(0)
	assert_bool(_texts(screen).has("Plus de réapparition")).is_true()


## Un joueur qui martèle une touche au moment de la fin garde le verrou fermé tant qu'il n'a pas levé le doigt
## pendant `lock_quiet` secondes : l'appui ne relance rien, et le verrou s'ouvre dès que le calme est revenu.
func test_presses_during_the_lock_keep_it_closed_until_quiet() -> void:
	# Arrange : durée minimale nulle, calme exigé très long (le test ne dépend pas de l'horloge)
	server.call("lose", "time")
	var screen := _screen(0.0)
	screen.set("lock_quiet", 60.0)
	screen.set("lock_max", 120.0)
	var counts := _count_requests(screen)
	# Act : appui avant la première image de l'écran
	await _tap("ui_accept")
	await get_tree().process_frame
	# Assert
	assert_bool(bool(screen.get("unlocked"))).is_false()
	assert_int(counts["replay"]).is_equal(0)
	# Act : le calme exigé est écoulé
	screen.set("lock_quiet", 0.0)
	await get_tree().process_frame
	await get_tree().process_frame
	# Assert
	assert_bool(bool(screen.get("unlocked"))).is_true()
	assert_int(counts["replay"]).is_equal(0)


## Clavier / manette : droite passe de « Rejouer » à « Retour au hub », et valider demande alors le hub.
func test_right_moves_focus_to_hub_button_and_accept_requests_hub() -> void:
	# Arrange
	server.call("lose", "time")
	var screen := _screen(0.0)
	var counts := _count_requests(screen)
	await get_tree().process_frame
	await get_tree().process_frame
	var hub_button: Button = screen.get("hub_button")
	assert_str(hub_button.text).is_equal("Retour au hub")
	# Act
	await _tap("ui_right")
	# Assert
	assert_bool(hub_button.has_focus()).is_true()
	await _tap("ui_accept")
	assert_int(counts["hub"]).is_equal(1)
	assert_int(counts["replay"]).is_equal(0)


## Entrée relance même si plus aucun bouton n'a le focus (clic dans le vide).
func test_enter_requests_replay_when_no_button_has_focus() -> void:
	# Arrange
	server.call("lose", "time")
	var screen := _screen(0.0)
	var counts := _count_requests(screen)
	await get_tree().process_frame
	await get_tree().process_frame
	(screen.get("replay_button") as Button).release_focus()
	# Act
	await _tap("ui_accept")
	# Assert
	assert_int(counts["replay"]).is_equal(1)
	assert_int(counts["hub"]).is_equal(0)


## Échap reste le raccourci du retour au hub.
func test_escape_requests_hub() -> void:
	# Arrange
	server.call("lose", "time")
	var screen := _screen(0.0)
	var counts := _count_requests(screen)
	await get_tree().process_frame
	await get_tree().process_frame
	# Act
	await _tap("ui_cancel")
	# Assert
	assert_int(counts["hub"]).is_equal(1)
	assert_int(counts["replay"]).is_equal(0)


## Victoire : titre sans cause, quatre chiffres, HUD de combat masqué derrière l'écran.
## (La souris rendue au joueur ne se vérifie pas ici : sans écran, le mode de la souris ne change jamais.)
func test_victory_shows_summary_without_cause_and_hides_combat_hud() -> void:
	# Arrange
	wm.set("current_wave", 20)
	# Act
	server.call("win")
	var screen := _screen(0.0)
	await get_tree().process_frame
	# Assert
	assert_object(screen).is_not_null()
	var texts := _texts(screen)
	assert_bool(texts.has("VICTOIRE")).is_true()
	assert_bool((screen.get("cause_label") as Label).visible).is_false()
	var stats := _stats(screen)
	assert_int(stats.size()).is_equal(4)
	assert_str(str(stats.get("VAGUE ATTEINTE", ""))).is_equal("20")
	assert_bool((hud.get("health_bar") as Control).visible).is_false()
	assert_bool((hud.get("wave_label") as Control).visible).is_false()


## Après la fin, une montée de niveau (XP ramassée après la victoire) n'ouvre plus d'offre par-dessus l'écran de fin :
## l'offre mettait le jeu en pause, recouvrait le bilan et reprenait la souris.
func test_level_up_after_the_end_opens_no_offer_over_the_end_screen() -> void:
	# Arrange
	server.call("win")
	var screen := _screen(0.0)
	await get_tree().process_frame
	# Act
	player.emit_signal("leveled_up", 2)
	await get_tree().process_frame
	# Assert
	var offers: Node = arena.get_node("LevelUpUI")
	assert_bool(bool(offers.get("_open"))).is_false()
	assert_int(int(offers.get("_pending"))).is_equal(0)
	assert_bool(get_tree().paused).is_false()
	assert_bool(bool(screen.get("unlocked"))).is_true()


## Une seule fin par partie : un abandon après la victoire ne remplace ni l'écran ni son titre.
func test_first_result_stays_on_screen() -> void:
	# Arrange
	server.call("win")
	var first: Control = hud.get("end_screen")
	# Act
	server.call("abandon")
	hud.call("_on_defeat", 1, 0)
	await get_tree().process_frame
	# Assert
	assert_object(hud.get("end_screen")).is_same(first)
	assert_bool(_texts(first).has("VICTOIRE")).is_true()
