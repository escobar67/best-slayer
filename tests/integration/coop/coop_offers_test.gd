extends GdUnitTestSuite
## Plan multijoueur E05a-c : offres d'amélioration par joueur, sans pause en coop (GDD Multijoueur PVE, « Améliorations
## (augments) en multijoueur », critères AM-01 à AM-12). Le serveur tire l'offre à la montée de niveau et la range dans
## la réserve de l'emplacement ; l'écran local l'ouvre en bande de cartes (C / LB), sans pause ni voile, le héros reste
## pilotable. Arène réelle à 2 héros sans bot (la réserve du joueur 2 n'est jamais vidée par un pilote).

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const LevelUpUI := preload("res://src/ui/levelup_ui.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const Rng := preload("res://src/core/rng.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")

var fixture: RefCounted
var arena: Node
var server: Node
var ui: Node
var player: Node


func before_test() -> void:
	Settings.gameplay["offer_reserve"] = false   # ce test couvre l'ouverture immédiate du solo (la réserve est testée à part)
	fixture = Fixture.new()


func after_test() -> void:
	await _stop()


func _start(players: Array = Fixture.party(1, 1, false), team_mode := "coop") -> void:
	fixture.call("begin", players, team_mode)
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, players.size())
	ui = arena.get_node("LevelUpUI")
	player = arena.get_node("Player")


func _stop() -> void:
	Rng.authority_override = -1
	_axis(JOY_AXIS_LEFT_X, 0.0)   # sticks au repos : aucun état de manette ne passe au test suivant
	_axis(JOY_AXIS_RIGHT_X, 0.0)
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")


func _press(action: StringName) -> void:
	var ev := InputEventAction.new()
	ev.action = action
	ev.pressed = true
	ui.call("_input", ev)


func _key(code: Key, pressed := true) -> InputEventKey:
	var ev := InputEventKey.new()
	ev.physical_keycode = code
	ev.keycode = code
	ev.pressed = pressed
	return ev


func _ids(items: Array) -> Array:
	var out: Array = []
	for item: Dictionary in items:
		out.append(str(item.get("id", "")))
	return out


## Une image complète : `process_frame` est émis AVANT les _process de l'image, il en faut deux pour lire le HUD à jour.
func _hud_frame() -> void:
	await get_tree().process_frame
	await get_tree().process_frame


## Offres ouvertes (non résolues) de l'emplacement `slot` dans le registre du serveur.
func _open_offers(slot: int) -> int:
	return (server.get("offers").call("open_offers", slot) as Array).size()


## Relances restantes de l'emplacement `slot` (compteur par emplacement du serveur).
func _rerolls(slot: int) -> int:
	return int((server.get("rerolls") as RefCounted).call("remaining", slot))


## Axe de manette posé dans l'état d'`Input` (et envoyé comme événement), comme un vrai stick.
func _axis(axis: JoyAxis, value: float) -> void:
	var ev := InputEventJoypadMotion.new()
	ev.device = 0
	ev.axis = axis
	ev.axis_value = value
	Input.parse_input_event(ev)
	Input.flush_buffered_events()


## Attend la levée du verrou anti-clic (temps réel : 0,5 s sans commande de l'écran, progression.json).
func _wait_unlock() -> void:
	await get_tree().create_timer(0.65, true, false, true).timeout


func _reader() -> Node:
	return player.get_node("LocalInput")


# --- E05a : serveur -------------------------------------------------------------------------

## AM-01 : la montée de niveau du joueur 2 range une offre dans SA réserve ; rien ne s'arrête.
func test_level_up_of_player_two_reserves_offer_without_pause() -> void:
	# Arrange
	await _start()
	var second: Node = server.call("hero_in_slot", 2)
	var tick_before := int(server.get("tick"))
	# Act
	second.call("add_xp", int(second.call("xp_needed")))
	for i in 10:
		await get_tree().physics_frame
	# Assert
	assert_int((server.get("offers").call("open_offers", 2) as Array).size()).is_equal(1)
	assert_int((server.get("offers").call("open_offers", 1) as Array).size()).is_equal(0)
	assert_bool(get_tree().paused).is_false()
	assert_int(int(server.get("tick"))).is_greater_equal(tick_before + 10)


## AM-02 : même graine ⇒ mêmes cartes pour l'offre de niveau, qu'elle soit ouverte tout de suite (partie A) ou plus tard
## (partie B : une récompense d'Autel passe devant, un objet de Chance gagné, 2 s de jeu). Lu sur le serveur.
func test_offer_cards_are_the_same_opened_now_or_later() -> void:
	# Arrange / Act, partie A : ouverte tout de suite (touche C)
	await _start()
	player.call("add_xp", int(player.call("xp_needed")))
	var level_a := int((server.call("offer_queue", 1) as Array)[0])
	get_viewport().push_input(_key(KEY_C))
	var shown_a := int((ui.get("model") as RefCounted).get("current")["id"])
	var now := _ids((server.call("offer_info", level_a) as Dictionary)["items"])
	await _stop()
	# Partie B : même graine, ouverte plus tard
	await _start()
	player.call("add_xp", int(player.call("xp_needed")))
	var level_b := int((server.call("offer_queue", 1) as Array)[0])
	(arena.get_node("WaveManager").get("events") as Node).emit_signal("pact_made", 1, 1)   # Autel du joueur 1
	player.call("add_item", {"id": "test_luck", "rarity": "commun", "stats": {"luck": 50}})
	for i in 120:
		await get_tree().physics_frame
	get_viewport().push_input(_key(KEY_C))
	var shown_b: Dictionary = (ui.get("model") as RefCounted).get("current")
	var later := _ids((server.call("offer_info", level_b) as Dictionary)["items"])
	# Assert
	assert_int(shown_a).is_equal(level_a)
	assert_int(now.size()).is_equal(3)
	assert_str(str(shown_b["kind"])).is_equal("boss")   # la récompense est servie avant l'offre de niveau
	assert_int(level_b).is_equal(level_a)
	assert_array(later).is_equal(now)


## Boss en coop : une récompense pour CHAQUE héros, même à terre (sa réserve s'ouvrira seule).
func test_boss_death_reserves_a_reward_for_every_hero() -> void:
	# Arrange
	await _start()
	var second: Node = server.call("hero_in_slot", 2)
	second.call("_die")
	var boss := Node3D.new()
	arena.add_child(boss)
	# Act
	arena.get_node("WaveManager").call("_on_boss_died", boss)
	# Assert
	await get_tree().process_frame   # (avant E05a, l'offre de boss passait par un appel différé de l'écran)
	for slot in [1, 2]:
		var queue: Array = server.get("offers").call("open_offers", slot)
		assert_int(queue.size()).is_equal(1)
		if not queue.is_empty():
			assert_bool(bool(server.get("offers").call("is_boss", int(queue[0])))).is_true()
	boss.queue_free()


## Autel : l'offre épique revient à celui qui conclut le pacte (ici le joueur 2), pas au joueur 1.
func test_pact_reward_goes_to_the_slot_that_made_it() -> void:
	# Arrange
	await _start()
	# Act
	arena.get_node("WaveManager").call("_on_pact_made", 2, 1)
	await get_tree().process_frame
	# Assert
	assert_int(_open_offers(2)).is_equal(1)
	assert_int(_open_offers(1)).is_equal(0)


## Faille (R-F4) : la récompense suit l'emplacement du héros, pas son rang d'inscription (héros local en emplacement 2,
## inscrit le premier ; seul lui est vivant).
func test_rift_reward_follows_slot_not_registration_order() -> void:
	# Arrange
	await _start(Fixture.party(2, 1, false))
	(server.call("hero_in_slot", 1) as Node).call("_die")
	var rift: Node = arena.get_node("WaveManager").get("rift")
	rift.set("wave_active", true)
	var gold := {1: int(server.call("wallet", 1).call("earned", "gold")), 2: int(server.call("wallet", 2).call("earned", "gold"))}
	# Act
	var paid := int(rift.call("on_wave_cleared"))
	await get_tree().process_frame
	# Assert
	assert_int(paid).is_equal(1)
	assert_int(_open_offers(2)).is_equal(1)
	assert_int(_open_offers(1)).is_equal(0)
	assert_int(int(server.call("wallet", 1).call("earned", "gold"))).is_equal(gold[1])
	assert_int(int(server.call("wallet", 2).call("earned", "gold"))).is_greater(gold[2])


## Relances par emplacement : celle du joueur 2 ne touche pas au compteur du joueur 1.
func test_rerolls_are_counted_per_slot() -> void:
	# Arrange
	await _start()
	var total := int(server.call("rerolls_total"))
	var id := int(server.call("reserve_offer", 2, false, 2))
	# Act
	var answer: Dictionary = server.call("request_reroll", 2, id)
	# Assert
	assert_bool(bool(answer["ok"])).is_true()
	assert_int(int(server.call("rerolls_left", 2))).is_equal(total - 1)
	assert_int(int(server.call("rerolls_left", 1))).is_equal(total)


# --- E05c : bande de cartes ------------------------------------------------------------------

## AM-01, AM-03 : C ouvre la bande sans pause ni voile ; la simulation avance ; la souris n'est pas libérée.
func test_open_key_shows_band_without_pause_and_simulation_runs() -> void:
	# Arrange
	await _start()
	player.call("add_xp", int(player.call("xp_needed")))
	var mouse_before := Input.mouse_mode
	# Act
	_press(&"open_offer")
	var tick_open := int(server.get("tick"))
	for i in 10:
		await get_tree().physics_frame
	# Assert
	assert_bool(bool(ui.get("_open"))).is_true()
	assert_bool(bool(ui.get("_band"))).is_true()
	assert_bool(get_tree().paused).is_false()
	assert_int(int(server.get("tick"))).is_greater_equal(tick_open + 10)
	assert_bool((ui.get("_dim") as Control).visible).is_false()
	assert_int((ui.get("_root") as Control).mouse_filter).is_equal(Control.MOUSE_FILTER_IGNORE)
	assert_int(Input.mouse_mode).is_equal(mouse_before)


## AM-04 : pendant le verrou anti-clic (bande ouverte à l'instant), le dash passe au héros.
func test_dash_passes_through_band_while_locked() -> void:
	# Arrange
	await _start()
	player.call("add_xp", int(player.call("xp_needed")))
	_press(LevelUpUI.open_action())
	# Act : la vraie touche (Maj) ; avant E05c, le verrou anti-clic absorbait tout appui clavier, dash compris (E5)
	get_viewport().push_input(_key(KEY_SHIFT))
	# Assert
	assert_bool(bool(ui.get("_open"))).is_true()
	assert_bool(bool(ui.get("_is_unlocked"))).is_false()
	assert_int(int(_reader().get("_pending")) & InputFrame.DASH).is_equal(InputFrame.DASH)


## AM-05 : Espace saute sans prendre de carte, Y lance l'Ultime sans brûler de relance, R bref ne fait rien,
## R maintenu 0,5 s relance.
func test_jump_and_ultimate_do_not_touch_band_and_reroll_needs_hold() -> void:
	# Arrange
	await _start()
	player.call("add_xp", int(player.call("xp_needed")))
	_press(LevelUpUI.open_action())
	ui.set("_is_unlocked", true)
	var rerolls := _rerolls(1)
	var y := InputEventJoypadButton.new()
	y.button_index = JOY_BUTTON_Y
	y.pressed = true
	# Act : Espace, puis Y
	get_viewport().push_input(_key(KEY_SPACE))
	get_viewport().push_input(y)
	# Assert
	assert_bool(bool(ui.get("_open"))).is_true()
	assert_int((player.get("inventory") as Dictionary).size()).is_equal(0)
	var pending := int(_reader().get("_pending"))
	assert_int(pending & InputFrame.JUMP).is_equal(InputFrame.JUMP)
	assert_int(pending & InputFrame.ULTIMATE).is_equal(InputFrame.ULTIMATE)
	assert_int(_rerolls(1)).is_equal(rerolls)
	# Act : R bref (appui puis relâché), puis R maintenu
	ui.call("_input", _key(KEY_R))
	ui.call("_process", 0.2)
	ui.call("_input", _key(KEY_R, false))
	ui.call("_process", 0.6)
	assert_int(_rerolls(1)).is_equal(rerolls)
	ui.call("_input", _key(KEY_R))
	ui.call("_process", 0.3)
	ui.call("_process", 0.3)
	assert_int(_rerolls(1)).is_equal(rerolls - 1)


## AM-06 : stick gauche = déplacement (sélection inchangée) ; stick droit = une carte par geste, défilement si tenu,
## caméra au stick suspendue ; rendue à la fermeture.
func test_right_stick_moves_one_card_and_camera_stick_is_suspended() -> void:
	# Arrange
	await _start()
	player.call("add_xp", int(player.call("xp_needed")))
	_press(LevelUpUI.open_action())
	ui.set("_is_unlocked", true)
	var model: RefCounted = ui.get("model")
	# Act / Assert : stick gauche
	_axis(JOY_AXIS_LEFT_X, 0.9)
	ui.call("_process", 0.016)
	_axis(JOY_AXIS_LEFT_X, 0.0)
	assert_int(int(model.get("selected"))).is_equal(0)
	assert_bool(bool(_reader().get("look_suspended"))).is_true()
	# Stick droit : un geste = une carte, puis défilement après 0,4 s
	_axis(JOY_AXIS_RIGHT_X, 0.8)
	ui.call("_process", 0.016)
	assert_int(int(model.get("selected"))).is_equal(1)
	ui.call("_process", 0.3)
	assert_int(int(model.get("selected"))).is_equal(1)
	ui.call("_process", 0.11)
	_axis(JOY_AXIS_RIGHT_X, 0.0)
	assert_int(int(model.get("selected"))).is_equal(2)
	# Fermeture : la caméra au stick revient
	_press(&"ui_cancel")
	assert_bool(bool(_reader().get("look_suspended"))).is_false()


## AM-07 : 3 offres ; après le premier choix, la deuxième s'affiche aussitôt « (2/3) » ; Échap ferme et l'indicateur
## annonce les 2 restantes.
func test_after_a_choice_next_offer_shows_and_escape_keeps_the_rest() -> void:
	# Arrange
	await _start()
	for level in [2, 3, 4]:
		player.emit_signal("leveled_up", level)
	_press(LevelUpUI.open_action())
	assert_str((ui.get("_title") as Label).text).contains("(1/3)")
	# Act
	ui.set("_is_unlocked", true)
	ui.call("_pick", 0)
	# Assert
	assert_bool(bool(ui.get("_open"))).is_true()
	assert_str((ui.get("_title") as Label).text).contains("(2/3)")
	_press(&"ui_cancel")
	assert_bool(bool(ui.get("_open"))).is_false()
	await _hud_frame()
	var indicator: Node = arena.find_child("OfferIndicator", true, false)
	assert_str(str(indicator.call("shown_text"))).contains("OFFRES ×2")


## AM-11 : tableau de bord (Tab) maintenu → la bande se cache sans se fermer ; au relâchement, même sélection.
func test_holding_sheet_hides_band_and_release_restores_it() -> void:
	# Arrange
	await _start()
	player.call("add_xp", int(player.call("xp_needed")))
	_press(LevelUpUI.open_action())
	ui.set("_is_unlocked", true)
	(ui.get("model") as RefCounted).call("move_selection", 1)
	# Act
	Input.action_press(&"sheet")
	ui.call("_process", 0.016)
	var hidden := not (ui.get("_root") as Control).visible
	Input.action_release(&"sheet")
	ui.call("_process", 0.016)
	# Assert
	assert_bool(hidden).is_true()
	assert_bool((ui.get("_root") as Control).visible).is_true()
	assert_bool(bool(ui.get("_open"))).is_true()
	assert_int(int((ui.get("model") as RefCounted).get("selected"))).is_equal(1)


## AM-09 : à la mort, la réserve s'ouvre seule et le délai de réapparition continue de baisser (coop).
func test_death_opens_reserve_and_respawn_delay_keeps_running() -> void:
	# Arrange
	await _start()
	player.emit_signal("leveled_up", 2)
	player.emit_signal("leveled_up", 3)
	# Act
	player.call("_die")
	await get_tree().process_frame
	var first := float((server.call("downed") as Array)[0]["seconds_left"])
	for i in 30:
		await get_tree().physics_frame
	var later := float((server.call("downed") as Array)[0]["seconds_left"])
	# Assert
	assert_bool(bool(ui.get("_open"))).is_true()
	assert_bool(bool(server.get("offer_open"))).is_true()
	assert_float(later).is_less(first)


## AM-08 : l'indicateur affiche la touche liée ; remappée sur V → « [V] » ; après un bouton de manette → « [LB] ».
func test_indicator_shows_the_bound_key_and_follows_the_device() -> void:
	# Arrange
	await _start()
	var settings := get_node("/root/Settings")
	var before: Dictionary = (settings.get("bindings") as Dictionary)["open_offer"]["kb"]
	var saved_path: String = settings.get("save_path")
	settings.set("save_path", "user://test_offer_indicator_settings.cfg")   # ne touche pas aux réglages du joueur
	player.emit_signal("leveled_up", 2)
	var indicator: Node = arena.find_child("OfferIndicator", true, false)
	await _hud_frame()
	var default_text := str(indicator.call("shown_text"))
	# Act
	settings.call("rebind", "open_offer", {"t": "key", "c": KEY_V})
	await _hud_frame()
	var remapped := str(indicator.call("shown_text"))
	var pad := InputEventJoypadButton.new()
	pad.button_index = JOY_BUTTON_A
	pad.pressed = true
	indicator.call("_input", pad)
	await _hud_frame()
	var pad_text := str(indicator.call("shown_text"))
	settings.call("rebind", "open_offer", before)
	settings.set("save_path", saved_path)
	DirAccess.remove_absolute(ProjectSettings.globalize_path("user://test_offer_indicator_settings.cfg"))
	# Assert
	assert_str(default_text).is_equal("◆ OFFRE ×1   [C]")
	assert_str(remapped).is_equal("◆ OFFRE ×1   [V]")
	assert_str(pad_text).is_equal("◆ OFFRE ×1   [LB]")


## AM-12 (CA-01) : en solo, rien ne change : ouverture immédiate, pause, écran centré avec voile ; aucune offre mise en
## réserve par le serveur (l'écran tire à l'ouverture, comme avant).
func test_solo_level_up_still_opens_at_once_with_pause() -> void:
	# Arrange
	await _start(Fixture.party(1, 0, false), "solo")
	var reserved := []
	server.connect("offer_reserved", func(slot: int, id: int) -> void: reserved.append([slot, id]))
	# Act
	player.call("add_xp", int(player.call("xp_needed")))
	# Assert
	assert_bool(bool(ui.get("_open"))).is_true()
	assert_bool(get_tree().paused).is_true()
	assert_bool(bool(ui.get("_band"))).is_false()
	assert_bool((ui.get("_dim") as Control).visible).is_true()
	assert_array(reserved).is_empty()
	assert_bool(bool(server.get("offer_open"))).is_true()


# --- Relecture G1 : demandes refusées, cartes invalides, fin de partie, menus, forge --------------

## Deux offres en réserve proposent le même objet borné (max_stacks 1) : pris dans la 1re, la 2e le refuse (« maxed »,
## l'offre reste ouverte), puis l'ouverture de la 2e le remplace par un tirage de relance (sans relance consommée).
func test_maxed_item_in_second_reserved_offer_is_refused_then_replaced() -> void:
	# Arrange
	await _start()
	var catalog: Array = (ItemDB.data().get("items", []) as Array).filter(func(i: Dictionary) -> bool:
		return str(i.get("hero", "fantassin")) == "fantassin")
	var bounded: Dictionary = catalog.filter(func(i: Dictionary) -> bool: return int(i.get("max_stacks", 0)) == 1)[0]
	var free: Array = catalog.filter(func(i: Dictionary) -> bool: return int(i.get("max_stacks", 0)) == 0)
	var ledger: RefCounted = server.get("offers")
	var first := int(ledger.call("register", 1, [bounded, free[0], free[1]], false, 2))
	var second := int(ledger.call("register", 1, [free[2], bounded, free[3]], false, 3))
	var rerolls := _rerolls(1)
	# Act
	var taken: Dictionary = server.call("request_offer_choice", 1, first, 0)
	var refused: Dictionary = server.call("request_offer_choice", 1, second, 1)
	get_viewport().push_input(_key(KEY_C))   # la bande s'ouvre sur la 2e offre
	var shown := _ids((server.call("offer_info", second) as Dictionary)["items"])
	# Assert
	assert_bool(bool(taken["ok"])).is_true()
	assert_str(str(refused["reason"])).is_equal("maxed")
	assert_str(str(ledger.call("refusal", 1, second))).is_empty()
	assert_int(int((player.get("inventory") as Dictionary).get(str(bounded["id"]), 0))).is_equal(1)
	assert_int(shown.size()).is_equal(3)
	assert_bool(shown.has(str(bounded["id"]))).is_false()
	assert_str(str(shown[0])).is_equal(str(free[2]["id"]))
	assert_str(str(shown[2])).is_equal(str(free[3]["id"]))
	assert_array(_ids(ui.get("_choices"))).is_equal(shown)
	assert_int(_rerolls(1)).is_equal(rerolls)


## Aucun héros dans l'emplacement : la demande est refusée et l'offre reste ouverte (elle n'est jamais perdue).
func test_choice_without_hero_in_slot_keeps_offer_open() -> void:
	# Arrange
	await _start()
	var ledger: RefCounted = server.get("offers")
	var orphan := int(ledger.call("register", 3, [{"id": "x"}, {"id": "y"}, {"id": "z"}], false, 2))
	# Act
	var answer: Dictionary = server.call("request_offer_choice", 3, orphan, 0)
	# Assert
	assert_str(str(answer["reason"])).is_equal("no_hero")
	assert_str(str(ledger.call("refusal", 3, orphan))).is_empty()


## Mauvais emplacement, index hors des cartes, double choix : refusés, et seul le premier choix compte.
func test_requests_refuse_wrong_slot_bad_index_and_second_choice() -> void:
	# Arrange
	await _start()
	var mine := int(server.call("reserve_offer", 1, false, 2))
	var theirs := int(server.call("reserve_offer", 2, false, 2))
	# Act
	var wrong: Dictionary = server.call("request_offer_choice", 1, theirs, 0)
	var bad: Dictionary = server.call("request_offer_choice", 1, mine, 7)
	var ok: Dictionary = server.call("request_offer_choice", 1, mine, 0)
	var again: Dictionary = server.call("request_offer_choice", 1, mine, 1)
	# Assert
	assert_str(str(wrong["reason"])).is_equal("wrong_slot")
	assert_str(str(bad["reason"])).is_equal("bad_index")
	assert_bool(bool(ok["ok"])).is_true()
	assert_str(str(again["reason"])).is_equal("already_resolved")
	assert_int((player.get("inventory") as Dictionary).size()).is_equal(1)
	assert_int(int(server.call("pending_offers", 2))).is_equal(1)


## Fin de partie avec une réserve et la bande ouverte : la bande se ferme, la réserve est annulée, choix et relance sont
## refusés (« match_over »).
func test_match_end_closes_band_cancels_reserve_and_refuses_requests() -> void:
	# Arrange
	await _start()
	player.emit_signal("leveled_up", 2)
	player.emit_signal("leveled_up", 3)
	var id := int((server.call("offer_queue", 1) as Array)[0])
	get_viewport().push_input(_key(KEY_C))
	# Act
	server.call("lose", "test")
	var reroll: Dictionary = server.call("request_reroll", 1, id)
	var choice: Dictionary = server.call("request_offer_choice", 1, id, 0)
	# Assert
	assert_bool(bool(ui.get("_open"))).is_false()
	assert_int(int(server.call("pending_offers", 1))).is_equal(0)
	assert_str(str(reroll["reason"])).is_equal("match_over")
	assert_str(str(choice["reason"])).is_equal("match_over")


## Héros à terre quand le boss tombe : sa récompense ouvre la bande d'elle-même (GDD Cas limites, règle 4).
func test_boss_reward_while_hero_is_down_opens_band_by_itself() -> void:
	# Arrange
	await _start()
	player.call("_die")
	await get_tree().process_frame
	var opened_on_death := bool(ui.get("_open"))   # réserve vide : rien à ouvrir
	var boss := Node3D.new()
	arena.add_child(boss)
	# Act
	arena.get_node("WaveManager").call("_on_boss_died", boss)
	await get_tree().process_frame
	# Assert
	assert_bool(opened_on_death).is_false()
	assert_bool(bool(ui.get("_open"))).is_true()
	assert_str(str((ui.get("model") as RefCounted).get("current")["kind"])).is_equal("boss")
	boss.queue_free()


## Menu pause puis Options ouverts par-dessus la bande (coop) : R va au menu, la bande ne prend rien et ne relance pas.
func test_menu_in_front_of_band_receives_keys_and_nothing_rerolls() -> void:
	# Arrange
	await _start()
	player.emit_signal("leveled_up", 2)
	get_viewport().push_input(_key(KEY_C))
	await _wait_unlock()
	var pause: Node = arena.get_node("HUD/PauseMenu")
	pause.call("open")
	var options_button: Button = null
	for b: Button in pause.find_children("*", "Button", true, false):
		if b.text == tr("pause.options"):
			options_button = b
	options_button.emit_signal("pressed")
	var rerolls := _rerolls(1)
	# Act
	get_viewport().push_input(_key(KEY_R))
	var taken_by_someone := get_viewport().is_input_handled()
	await get_tree().create_timer(0.7, true, false, true).timeout
	get_viewport().push_input(_key(KEY_R, false))
	pause.call("close")
	# Assert
	assert_bool(taken_by_someone).is_false()
	assert_int(_rerolls(1)).is_equal(rerolls)
	assert_bool(bool(ui.get("_open"))).is_true()


## Stick relâché pendant qu'un menu passe devant la bande : la sélection ne continue pas de défiler ensuite.
func test_stick_released_behind_a_menu_does_not_keep_scrolling() -> void:
	# Arrange
	await _start()
	player.emit_signal("leveled_up", 2)
	get_viewport().push_input(_key(KEY_C))
	await _wait_unlock()
	var model: RefCounted = ui.get("model")
	var pause: Node = arena.get_node("HUD/PauseMenu")
	_axis(JOY_AXIS_RIGHT_X, 0.8)
	ui.call("_process", 0.016)
	# Act : menu ouvert, stick relâché (l'événement va au menu), menu refermé
	pause.call("open")
	_axis(JOY_AXIS_RIGHT_X, 0.0)
	pause.call("close")
	for i in 10:
		ui.call("_process", 0.1)
	# Assert
	assert_int(int(model.get("selected"))).is_equal(1)


## Plus de relance : R affiche un refus (aide « Plus de relance », jauge grisée) au lieu de ne rien faire.
func test_reroll_without_rerolls_shows_a_refusal() -> void:
	# Arrange
	await _start()
	for i in int(server.call("rerolls_total")):
		server.call("try_reroll", 1)
	player.emit_signal("leveled_up", 2)
	get_viewport().push_input(_key(KEY_C))
	await _wait_unlock()
	# Act
	get_viewport().push_input(_key(KEY_R))
	await _hud_frame()
	# Assert
	assert_str((ui.get("_hint") as Label).text).is_equal(tr("offer.reroll_denied"))
	assert_bool((ui.get("_reroll_gauge") as Control).visible).is_true()


## Coop à un héros : une offre affichée n'interdit plus la forge (seule la pause du solo l'interdisait, règle 13).
func test_open_offer_does_not_block_the_forge_in_coop() -> void:
	# Arrange
	await _start(Fixture.party(1, 0, false), "coop")
	player.emit_signal("leveled_up", 2)
	# Act
	get_viewport().push_input(_key(KEY_C))
	# Assert
	assert_bool(bool(ui.get("_open"))).is_true()
	assert_bool(bool(server.call("can_use_forge"))).is_true()
