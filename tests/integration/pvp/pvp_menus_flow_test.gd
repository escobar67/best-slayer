extends GdUnitTestSuite
## Plan PvP lot 6 : entrée dans le jeu, salon 2v2 et écran de fin du Débordement.
## - accueil → « Débordement (2v2) » → salon → « Lancer » : l'arène joue les héros et les équipes choisis ;
## - « Changer d'équipes » rouvre le salon avec exactement les mêmes choix (bots « aléatoires » compris) ;
## - « Rejouer » charge réellement une deuxième arène : nouvelle graine, bilan à zéro, un seul abonnement ;
## - l'arène lancée seule (F6) garde ses valeurs d'essai ; la difficulté du solo ne fuit pas dans le PvP ;
## - fin de partie → écran de fin PvP avec le bon résultat, la bonne raison et un bilan nourri par de vrais coups ;
## - abandon → écran de fin « Partie abandonnée », sans « Rejouer ».

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")
const LobbyModel := preload("res://src/ui/pvp_lobby_model.gd")
const PvpEndScreen := preload("res://src/ui/pvp_end_screen.gd")
const ARENA := "res://src/levels/pvp/debordement_arena.tscn"
const MENU := "res://src/ui/main_menu.tscn"
const HEROES := ["fantassin", "breche", "severe", "demain_9"]
## Graine du salon (tirage des bots « aléatoires »).
const LOBBY_SEED := 20261216
## Choix sans « aléatoire », héros distincts des valeurs d'essai de l'arène.
const ROSTER := {1: "severe", 2: "demain_9", 3: "breche", 4: "fantassin"}
## Choix du juge (P0-1) : le joueur hors de son héros de profil, deux bots « aléatoires ».
const MIXED := {1: "severe", 2: "random", 3: "breche", 4: "random"}
## Horloge d'essai en pleine Brèche (8:30 à 9:15), après la coque d'ouverture : héros et Fanaux se frappent.
const BREACH_CLOCK_S := 520.0
## Dégâts d'essai d'un coup de héros.
const HIT := 30.0
const OVERKILL := 99999.0

var arena: Node
var menu: Node
var fixture: RefCounted
var _saved := {}
var _saved_locale := ""


func before_test() -> void:
	fixture = Fixture.new()
	fixture.call("begin", [], "solo")
	_saved = {"pvp_roster": MatchSettings.pvp_roster, "pvp_choices": MatchSettings.pvp_choices,
		"menu_screen": MatchSettings.menu_screen, "intro": MatchSettings.intro, "practice": MatchSettings.practice}
	MatchSettings.pvp_roster = []
	MatchSettings.pvp_choices = {}
	MatchSettings.menu_screen = ""
	_saved_locale = TranslationServer.get_locale()
	TranslationServer.set_locale("fr")


func after_test() -> void:
	Rng.authority_override = -1
	Engine.time_scale = 1.0
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	if is_instance_valid(menu):
		menu.queue_free()
	if get_tree().current_scene != null:
		get_tree().unload_current_scene()
	await get_tree().process_frame
	await get_tree().process_frame
	for key: String in _saved:
		MatchSettings.set(key, _saved[key])
	fixture.call("end")
	TranslationServer.set_locale(_saved_locale)
	HitQuery.pvp_active = false
	PvpHeroCombat.duels_open = true


func _open_menu() -> Control:
	menu = (load(MENU) as PackedScene).instantiate()
	add_child(menu)
	await await_idle_frame()
	return menu.get("_pvp_lobby") as Control


func _players(choices: Dictionary) -> Array:
	return LobbyModel.resolve(choices, LOBBY_SEED, HEROES)


func _start_arena(offset := 0.0) -> Node:
	arena = (load(ARENA) as PackedScene).instantiate()
	arena.set("pvp_clock_offset_s", offset)
	add_child(arena)
	var server: Node = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 4)
	await get_tree().physics_frame
	return server


func _finish(winner: String, reason: String, scene: Node = null) -> Control:
	var root: Node = scene if scene != null else arena
	root.get_node("DebordementDirector").call("_finish", winner, reason)
	await get_tree().process_frame
	await get_tree().process_frame
	return root.get_node("HUD").get("end_screen") as Control


func _unlock(screen: Control) -> void:
	screen.set("start_delay", 0.0)
	screen.set("lock", 0.0)
	screen.set("lock_max", 0.0)
	screen.call("_refresh")


func _action(name: String) -> InputEventAction:
	var ev := InputEventAction.new()
	ev.action = name
	ev.pressed = true
	return ev


## Abonnements des directeurs de Débordement au signal des coups portés.
func _hit_subscriptions() -> int:
	var n := 0
	for c: Dictionary in Combat.events().hit_landed.get_connections():
		var owner: Object = (c["callable"] as Callable).get_object()
		if owner is Node and (owner as Node).is_in_group("pvp_director"):
			n += 1
	return n


## Tous les textes de libellés sous `root`.
func _texts(root: Node) -> Array:
	var out: Array = []
	for l: Node in root.find_children("*", "Label", true, false):
		out.append((l as Label).text)
	return out


# --- Accueil et salon ---------------------------------------------------------------------------

func test_menu_entry_opens_the_lobby_ready_to_launch() -> void:
	var lobby := await _open_menu()
	var entry := menu.find_child("PvpButton", true, false) as Button
	assert_object(entry).is_not_null()
	assert_str(entry.text).is_equal("Débordement (2v2)")
	assert_int(entry.focus_mode).is_equal(Control.FOCUS_ALL)
	assert_bool(lobby.visible).is_false()
	entry.pressed.emit()
	await await_idle_frame()
	assert_bool(lobby.visible).is_true()
	assert_bool((menu.get("_main_box") as Control).visible).is_false()
	# Pas d'illustration plein écran derrière le salon
	assert_bool((menu.get("_backdrop") as Control).visible).is_false()
	var cards: Dictionary = lobby.get("cards")
	assert_int(cards.size()).is_equal(4)
	# La configuration par défaut est jouable : le focus s'ouvre sur « Lancer »
	assert_bool((lobby.get("launch_button") as Control).has_focus()).is_true()
	var choices: Dictionary = lobby.get("choices")
	assert_str(str(choices[1])).is_equal(str(MatchSettings.hero))
	for slot: int in [2, 3, 4]:
		assert_str(str(choices[slot])).is_equal(LobbyModel.RANDOM)
	# Vocabulaire du joueur, pas des numéros d'emplacement ; la règle du mode en sous-titre
	var texts := _texts(lobby)
	# « VOUS » en capitales et à la couleur de mon équipe (colonnes du salon, 2026-12-19)
	for wanted: String in ["VOUS", "Allié (bot)", "Adversaire (bot)", "Défendez votre Fanal. Détruisez celui d'en face."]:
		assert_bool(texts.has(wanted)).is_true()


func test_gamepad_moves_between_slots_and_changes_heroes_both_ways() -> void:
	var lobby := await _open_menu()
	menu.call("_open_pvp_lobby", false)
	await await_idle_frame()
	var cards: Dictionary = lobby.get("cards")
	var launch := lobby.get("launch_button") as Button
	var back := lobby.get("back_button") as Button
	# Haut / bas : 1, 3 (mon équipe), 2, 4 (adverse), puis « Lancer »
	var order: Array = [cards[1], cards[3], cards[2], cards[4]]
	for i in 3:
		assert_object((order[i] as Control).get_node((order[i] as Control).focus_neighbor_bottom)).is_same(order[i + 1])
	assert_object((cards[4] as Control).get_node((cards[4] as Control).focus_neighbor_bottom)).is_same(launch)
	assert_object(launch.get_node(launch.focus_neighbor_top)).is_same(cards[4])
	assert_object(launch.get_node(launch.focus_neighbor_right)).is_same(back)
	# Gauche / droite sur une carte : héros précédent / suivant
	(cards[2] as Control).grab_focus()
	lobby.call("_input", _action("ui_right"))
	assert_str(str((lobby.get("choices") as Dictionary)[2])).is_equal("fantassin")
	lobby.call("_input", _action("ui_left"))
	lobby.call("_input", _action("ui_left"))
	assert_str(str((lobby.get("choices") as Dictionary)[2])).is_equal("demain_9")
	# « Valider » sur une carte descend sur « Lancer » sans changer le héros
	lobby.call("_input", _action("ui_accept"))
	assert_bool(launch.has_focus()).is_true()
	assert_str(str((lobby.get("choices") as Dictionary)[2])).is_equal("demain_9")
	# Le joueur ne peut pas se mettre en « aléatoire »
	(cards[1] as Control).grab_focus()
	for i in HEROES.size() + 1:
		lobby.call("_input", _action("ui_left"))
		assert_str(str((lobby.get("choices") as Dictionary)[1])).is_not_equal(LobbyModel.RANDOM)


func test_cancel_closes_the_lobby_and_forgets_the_last_roster() -> void:
	var lobby := await _open_menu()
	MatchSettings.pvp_roster = _players(ROSTER)
	menu.call("_open_pvp_lobby", false)
	await await_idle_frame()
	lobby.call("_unhandled_input", _action("ui_cancel"))
	assert_bool(lobby.visible).is_false()
	assert_bool((menu.get("_main_box") as Control).visible).is_true()
	assert_bool((menu.get("_backdrop") as Control).visible).is_true()
	# Plus de partie en vue : une arène lancée seule reprend ses valeurs d'essai
	assert_bool((MatchSettings.pvp_roster as Array).is_empty()).is_true()


func test_launch_fires_once_even_on_a_double_press() -> void:
	var lobby := await _open_menu()
	menu.call("_open_pvp_lobby", false)
	await await_idle_frame()
	lobby.disconnect("launch_requested", Callable(menu, "_start_pvp"))
	var heard: Array = []
	lobby.connect("launch_requested", func(players: Array, choices: Dictionary) -> void: heard.append([players, choices]))
	var launch := lobby.get("launch_button") as Button
	launch.pressed.emit()
	launch.pressed.emit()
	assert_int(heard.size()).is_equal(1)
	assert_bool(launch.disabled).is_true()


func test_lobby_choices_reach_the_arena_with_the_right_heroes_and_teams() -> void:
	var lobby := await _open_menu()
	menu.call("_open_pvp_lobby", false)
	await await_idle_frame()
	# « Lancer » ne change pas de scène ici : on écoute la demande à la place de l'accueil
	lobby.disconnect("launch_requested", Callable(menu, "_start_pvp"))
	var heard: Array = []
	lobby.connect("launch_requested", func(players: Array, choices: Dictionary) -> void: heard.append([players, choices]))
	lobby.set("roll_seed", LOBBY_SEED)
	# Emplacement 2 : aléatoire → Fantassin → Brèche → Sévère → Demain-9 (quatre clics sur sa carte)
	var cards: Dictionary = lobby.get("cards")
	for i in 4:
		(cards[2] as Button).pressed.emit()
	lobby.call("cycle", 3, 1)
	lobby.call("cycle", 3, 1)   # emplacement 3 : Brèche
	lobby.call("cycle", 4, 1)   # emplacement 4 : Fantassin
	lobby.call("cycle", 1, 1)
	lobby.call("cycle", 1, 1)   # joueur : Fantassin → Brèche → Sévère
	(lobby.get("launch_button") as Button).pressed.emit()
	assert_int(heard.size()).is_equal(1)
	var players: Array = heard[0][0]
	assert_array(players).is_equal(_players(ROSTER))
	assert_dict(heard[0][1]).is_equal(ROSTER)
	menu.call("_apply_pvp_settings", players, heard[0][1])
	assert_array(MatchSettings.pvp_roster).is_equal(players)
	assert_dict(MatchSettings.pvp_choices).is_equal(ROSTER)
	# La graine du salon ne sert qu'au tirage des héros : la partie tire la sienne à chaque lancement
	assert_int(int(MatchSettings.seed)).is_equal(0)
	assert_bool((MatchSettings.players as Array).is_empty()).is_true()
	menu.queue_free()
	await get_tree().process_frame
	var server: Node = await _start_arena()
	assert_str(str(MatchSettings.team_mode)).is_equal("pvp")
	for slot: int in ROSTER:
		var hero: Node = server.call("hero_in_slot", slot)
		assert_object(hero).is_not_null()
		assert_str(str(hero.get("hero_id"))).is_equal(str(ROSTER[slot]))
		assert_str(str(hero.get("pvp_team"))).is_equal(LobbyModel.team(slot))
		assert_bool(bool(hero.get("is_local"))).is_equal(slot == 1)
	# Le joueur est seul humain de son équipe : seule l'équipe adverse envoie d'elle-même
	assert_array(arena.get_node("DebordementDirector").get("auto_send_teams")).is_equal(["bleu"])
	arena.queue_free()
	await get_tree().process_frame
	await get_tree().process_frame
	# L'arène rend la liste des joueurs ; le héros du solo n'est pas changé par une partie de PvP, et le choix du
	# salon (Sévère) reste dans `pvp_choices` pour le rouvrir tel quel
	assert_bool((MatchSettings.players as Array).is_empty()).is_true()
	assert_str(str(MatchSettings.team_mode)).is_equal("solo")
	assert_str(str(MatchSettings.hero)).is_equal("fantassin")
	assert_str(str(MatchSettings.pvp_choices[1])).is_equal("severe")
	assert_array(MatchSettings.pvp_roster).is_equal(players)


func test_change_teams_reopens_the_lobby_with_exactly_the_same_choices() -> void:
	# Profil en Fantassin, partie jouée en Sévère avec deux bots « aléatoires » (cas du juge, P0-1)
	var lobby := await _open_menu()
	menu.call("_apply_pvp_settings", _players(MIXED), MIXED)
	menu.queue_free()
	await get_tree().process_frame
	await _start_arena()
	var hud: Node = arena.get_node("HUD")
	var left: Array = []
	hud.set("leave_match", func(path: String) -> void: left.append(path))
	var screen := await _finish("rouge", "fanal")
	_unlock(screen)
	(screen.get("lobby_button") as Button).pressed.emit()
	assert_array(left).is_equal([MENU])
	assert_str(str(MatchSettings.menu_screen)).is_equal("pvp_lobby")
	arena.queue_free()
	await get_tree().process_frame
	await get_tree().process_frame
	assert_str(str(MatchSettings.hero)).is_equal("fantassin")
	# L'accueil arrive : le salon se rouvre avec les quatre mêmes valeurs
	lobby = await _open_menu()
	assert_bool(lobby.visible).is_true()
	assert_str(str(MatchSettings.menu_screen)).is_equal("")
	assert_dict(lobby.get("choices")).is_equal(MIXED)


func test_a_hero_no_longer_playable_is_replaced_in_the_lobby() -> void:
	var lobby := await _open_menu()
	lobby.set("choices", MIXED.duplicate())
	lobby.call("open", "fantassin", ["fantassin", "breche"])
	var choices: Dictionary = lobby.get("choices")
	assert_str(str(choices[1])).is_equal("fantassin")
	assert_str(str(choices[2])).is_equal(LobbyModel.RANDOM)
	assert_str(str(choices[3])).is_equal("breche")


# --- Arène ----------------------------------------------------------------------------------------

func test_arena_alone_keeps_its_trial_roster() -> void:
	var server: Node = await _start_arena()
	var trial := {1: "fantassin", 2: "breche", 3: "severe", 4: "demain_9"}
	for slot: int in trial:
		assert_str(str((server.call("hero_in_slot", slot) as Node).get("hero_id"))).is_equal(str(trial[slot]))


func test_solo_difficulty_does_not_leak_into_the_match_and_is_given_back() -> void:
	MatchSettings.difficulty = "cauchemar"
	MatchSettings.pvp_roster = _players(ROSTER)
	await _start_arena()
	assert_str(str(MatchSettings.difficulty)).is_equal("normal")
	assert_str(str((arena.get_node("WaveManager").get("cfg") as Dictionary).get("difficulty", "normal"))).is_equal("normal")
	arena.queue_free()
	await get_tree().process_frame
	await get_tree().process_frame
	assert_str(str(MatchSettings.difficulty)).is_equal("cauchemar")


func test_replay_really_loads_a_second_arena_with_a_fresh_match() -> void:
	MatchSettings.pvp_roster = _players(ROSTER)
	MatchSettings.seed = 0
	# Vraie scène courante, comme en jeu : aucun remplaçant de `leave_match`
	get_tree().change_scene_to_file(ARENA)
	var first := await _current_arena(null)
	assert_object(first).is_not_null()
	var first_server: Node = first.get_node("MatchServer")
	var first_seed := int(first_server.get("master_seed"))
	first.get_node("DebordementDirector").get("stats").call("add_hero_damage", 1, int(HIT))
	assert_int(_hit_subscriptions()).is_equal(1)
	var screen := await _finish("rouge", "fanal", first)
	_unlock(screen)
	(screen.get("replay_button") as Button).pressed.emit()
	var second := await _current_arena(first)
	assert_object(second).is_not_null()
	assert_bool(second != first).is_true()
	assert_bool(is_instance_valid(first) and first.is_inside_tree()).is_false()
	var server: Node = second.get_node("MatchServer")
	assert_bool(await Fixture.wait_heroes(get_tree(), server, 4)).is_true()
	for slot: int in ROSTER:
		assert_str(str((server.call("hero_in_slot", slot) as Node).get("hero_id"))).is_equal(str(ROSTER[slot]))
	var director: Node = second.get_node("DebordementDirector")
	assert_bool(bool(director.get("finished"))).is_false()
	assert_bool(bool((director.get("stats") as RefCounted).call("is_blank"))).is_true()
	assert_int(_hit_subscriptions()).is_equal(1)
	assert_object(second.get_node("HUD").get("end_screen")).is_null()
	# Nouvelle partie, pas la même : la graine est tirée à chaque lancement
	assert_int(int(server.get("master_seed"))).is_not_equal(first_seed)
	assert_str(str(MatchSettings.team_mode)).is_equal("pvp")
	assert_array(MatchSettings.pvp_roster).is_equal(_players(ROSTER))


## Attend que la scène courante soit une arène démarrée autre que `previous` (au plus 600 images).
func _current_arena(previous: Node) -> Node:
	for i in 600:
		await get_tree().process_frame
		var scene := get_tree().current_scene
		if scene != null and scene != previous and scene.has_node("MatchServer") and scene.has_node("DebordementDirector"):
			await Fixture.wait_heroes(get_tree(), scene.get_node("MatchServer"), 4)
			await get_tree().physics_frame
			return scene
	return null


func test_replay_shows_the_mode_loading_info_not_the_solo_one() -> void:
	var info := LobbyModel.loading_info(_players(ROSTER))
	assert_str(str(info["map"])).is_equal("debordement")
	assert_int((info["players"] as Array).size()).is_equal(4)
	# Le HUD passe bien par son chemin PvP (et non par `_replay`, qui lit la carte du solo)
	MatchSettings.pvp_roster = _players(ROSTER)
	await _start_arena()
	var screen := await _finish("rouge", "fanal")
	var targets: Array = (screen.get_signal_connection_list("replay_requested") as Array).map(
		func(c: Dictionary) -> String: return str((c["callable"] as Callable).get_method()))
	assert_array(targets).is_equal(["_replay_pvp"])


# --- Bilan nourri par de vrais coups ---------------------------------------------------------------

func test_real_hits_sends_and_kills_feed_the_end_screen() -> void:
	MatchSettings.pvp_roster = _players(ROSTER)
	var server: Node = await _start_arena(BREACH_CLOCK_S)
	var director: Node = arena.get_node("DebordementDirector")
	for i in 3:
		await get_tree().physics_frame   # le directeur ouvre les Brèches
	assert_bool(bool(director.call("breach_open"))).is_true()
	var me: Node3D = server.call("hero_in_slot", 1)
	var foe: Node3D = server.call("hero_in_slot", 2)
	var stats: RefCounted = director.get("stats")
	# Coup de héros à héros : compté pour l'attaquant, à hauteur de ce que le coup a retiré
	var before := float(foe.get("health"))
	Combat.hit(foe, HIT, me.global_position, 0.0, {"source": me, "team": "hero"})
	var removed := before - float(foe.get("health"))
	assert_float(removed).is_greater(0.0)
	assert_int(int(stats.call("hero_damage", 1))).is_equal(roundi(removed))
	assert_int(int(stats.call("hero_damage", 2))).is_equal(0)
	# Fanal adverse sans défenseur : PV retirés crédités au joueur
	for h: Node3D in [foe, server.call("hero_in_slot", 4)]:
		h.global_position = Vector3(-20.0, 0.1, 20.0)
	await get_tree().physics_frame
	var f: Node = director.call("fanal", "bleu")
	var f_before := float(f.get("health"))
	Combat.hit(f, HIT, me.global_position, 0.0, {"source": me, "team": "hero"})
	var f_removed := f_before - float(f.get("health"))
	assert_float(f_removed).is_greater(0.0)
	assert_int(int((stats.call("player", 1) as Dictionary)["fanal_damage"])).is_equal(roundi(f_removed))
	# Envoi accepté : compté pour l'équipe, au prix payé
	(director.get("state") as RefCounted).get("rancune")["rouge"] = 500.0
	var bank := float(director.call("rancune", "rouge"))
	var sent := false
	for e: Dictionary in director.call("menu_entries", "rouge"):
		if bool(e["ok"]):
			sent = bool((director.call("request_send", "rouge", str(e["kind"])) as Dictionary).get("ok", false))
			break
	assert_bool(sent).is_true()
	var team: Dictionary = stats.call("team", "rouge")
	assert_int(int(team["sends"])).is_equal(1)
	assert_int(int(team["spent"])).is_equal(roundi(bank - float(director.call("rancune", "rouge"))))
	var screen := await _finish("rouge", "fanal")
	var mine: Control = (screen.get("team_panels") as Array)[0]
	assert_str((mine.find_child("hero_damage_1", true, false) as Label).text).is_equal(str(roundi(removed)))
	assert_str((mine.find_child("fanal_damage_1", true, false) as Label).text).is_equal(str(roundi(f_removed)))
	# Meilleure valeur de la colonne : marquée (or clair), le chiffre reste le même texte
	assert_bool(bool((mine.find_child("hero_damage_1", true, false) as Label).get_meta("best"))).is_true()
	assert_bool(bool((mine.find_child("hero_damage_3", true, false) as Label).get_meta("best"))).is_false()


func test_killing_blow_counts_a_downed_hero_and_only_the_life_left() -> void:
	MatchSettings.pvp_roster = _players(ROSTER)
	var server: Node = await _start_arena(BREACH_CLOCK_S)
	var director: Node = arena.get_node("DebordementDirector")
	for i in 3:
		await get_tree().physics_frame
	var me: Node3D = server.call("hero_in_slot", 1)
	var foe: Node3D = server.call("hero_in_slot", 2)
	var stats: RefCounted = director.get("stats")
	var life := float(foe.get("max_health"))
	var guard := 0
	while float(foe.get("health")) > 0.0 and guard < 400:
		Combat.hit(foe, OVERKILL, me.global_position, 0.0, {"source": me, "team": "hero"})
		await get_tree().physics_frame
		guard += 1
	assert_float(float(foe.get("health"))).is_less_equal(0.0)
	var mine: Dictionary = stats.call("player", 1)
	var theirs: Dictionary = stats.call("player", 2)
	assert_int(int(mine["kos"])).is_equal(1)
	assert_int(int(theirs["deaths"])).is_equal(1)
	assert_int(int(mine["deaths"])).is_equal(0)
	# Le total ne dépasse pas la vie que le héros avait (aucun soin pendant l'essai) : le coup fatal ne gonfle rien
	assert_int(int(mine["hero_damage"])).is_less_equal(ceili(life) + 1)
	assert_int(int(mine["hero_damage"])).is_greater(0)


# --- Écran de fin ---------------------------------------------------------------------------------

func test_lost_match_shows_the_team_end_screen_with_its_reason() -> void:
	MatchSettings.pvp_roster = _players(ROSTER)
	await _start_arena()
	var director: Node = arena.get_node("DebordementDirector")
	var screen := await _finish("bleu", "fanal")
	assert_object(screen).is_not_null()
	assert_bool(screen.get_script() == PvpEndScreen).is_true()
	assert_str((screen.get("title_label") as Label).text).is_equal("DÉFAITE")
	assert_str((screen.get("reason_label") as Label).text).is_equal("Votre Fanal est détruit.")
	var panels: Array = screen.get("team_panels")
	assert_int(panels.size()).is_equal(2)
	# Ma colonne d'abord, l'équipe adverse ensuite, marquée victorieuse
	var mine := _texts(panels[0])
	var theirs := _texts(panels[1])
	assert_bool(mine.has("VOTRE ÉQUIPE")).is_true()
	assert_bool(mine.has("Victorieuse")).is_false()
	assert_bool(theirs.has("ÉQUIPE ADVERSE")).is_true()
	assert_bool(theirs.has("Victorieuse")).is_true()
	assert_bool(mine.has("Vous")).is_true()
	# Le Fanal de chaque équipe : libellé et jauge
	for panel: Control in panels:
		assert_object(panel.find_child("FanalLabel", true, false)).is_not_null()
		assert_object(panel.find_child("FanalGauge", true, false)).is_not_null()
	# L'interface du mode, les noms 3D et les barres de vie s'effacent derrière l'écran
	for n: Node in arena.get_children():
		if n is CanvasLayer and n.get("director") == director:
			assert_bool((n as CanvasLayer).visible).is_false()
	for h: Node in arena.get_node("MatchServer").call("heroes"):
		for tag: Node in h.find_children("*", "Label3D", true, false):
			assert_int((tag as Label3D).layers).is_equal(0)


func test_won_match_by_timeout_reads_from_the_local_team() -> void:
	MatchSettings.pvp_roster = _players(ROSTER)
	await _start_arena()
	var screen := await _finish("rouge", "timeout")
	assert_str((screen.get("title_label") as Label).text).is_equal("VICTOIRE")
	assert_str((screen.get("reason_label") as Label).text).contains("Temps écoulé")
	assert_bool(_texts((screen.get("team_panels") as Array)[0]).has("Victorieuse")).is_true()


func test_draw_names_no_winner() -> void:
	await _start_arena()
	var screen := await _finish("", "fanal")
	assert_str((screen.get("title_label") as Label).text).is_equal("ÉGALITÉ")
	for panel: Control in screen.get("team_panels"):
		assert_bool(_texts(panel).has("Victorieuse")).is_false()


func test_sudden_death_is_named_in_the_reason() -> void:
	await _start_arena()
	arena.get_node("DebordementDirector").set("sudden", true)
	var screen := await _finish("rouge", "fanal")
	assert_str((screen.get("reason_label") as Label).text).is_equal("Mort subite. Le Fanal adverse est détruit.")


func test_buttons_are_locked_then_answer_only_once() -> void:
	MatchSettings.pvp_roster = _players(ROSTER)
	await _start_arena()
	var hud: Node = arena.get_node("HUD")
	var left: Array = []
	hud.set("leave_match", func(path: String) -> void: left.append(path))
	var screen := await _finish("rouge", "fanal")
	var replay := screen.get("replay_button") as Button
	assert_bool(replay.disabled).is_true()
	(screen.get("menu_button") as Button).pressed.emit()
	assert_bool(left.is_empty()).is_true()
	_unlock(screen)
	assert_bool(replay.disabled).is_false()
	assert_bool(replay.has_focus()).is_true()
	# « Retour à l'accueil » : la liste de la partie est oubliée, le salon ne se rouvre pas
	(screen.get("menu_button") as Button).pressed.emit()
	assert_array(left).is_equal([MENU])
	assert_bool((MatchSettings.pvp_roster as Array).is_empty()).is_true()
	assert_str(str(MatchSettings.menu_screen)).is_equal("")
	# Une seule demande par écran
	(screen.get("replay_button") as Button).pressed.emit()
	(screen.get("lobby_button") as Button).pressed.emit()
	assert_int(left.size()).is_equal(1)


func test_abandon_from_pause_ends_the_match_on_the_end_screen() -> void:
	MatchSettings.pvp_roster = _players(ROSTER)
	var server: Node = await _start_arena()
	var pause: Node = arena.find_child("PauseMenu", true, false)
	assert_object(pause).is_not_null()
	pause.call("_abandon_and_leave")
	await get_tree().process_frame
	await get_tree().process_frame
	assert_bool(bool(server.call("is_over"))).is_true()
	var screen := arena.get_node("HUD").get("end_screen") as Control
	assert_object(screen).is_not_null()
	assert_bool(screen.get_script() == PvpEndScreen).is_true()
	assert_str((screen.get("title_label") as Label).text).is_equal("DÉFAITE")
	assert_str((screen.get("reason_label") as Label).text).is_equal("Partie abandonnée.")
	# Rien à rejouer : le bouton n'est pas proposé et la liste de la partie est vidée
	assert_bool((screen.get("replay_button") as Button).visible).is_false()
	assert_bool((MatchSettings.pvp_roster as Array).is_empty()).is_true()
	_unlock(screen)
	assert_bool((screen.get("lobby_button") as Button).has_focus()).is_true()
