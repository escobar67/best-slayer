extends GdUnitTestSuite
## Story hud-006 (GDD HUD de combat R7, CA-08) : défaite par temps écoulé → l'écran de fin indique « Temps écoulé »,
## temps, kills, niveau, vague ; « Rejouer » a le focus (Entrée) et relance la partie, « Hub » ramène au hub.

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")

var arena: Node
var wm: Node
var hud: CanvasLayer
var _saved_dir := ""
var _saved_profile := {}
var _dir := ""


## Ces tests terminent des parties : chaque fin enregistre la méta-progression. Le profil réel n'est jamais touché
## (dossier de test injecté, profil neuf), sinon les points gagnés ici faussent les suites suivantes.
func before_test() -> void:
	Settings.gameplay["offer_reserve"] = false   # ce test couvre l'ouverture immédiate du solo (la réserve est testée à part)
	_saved_dir = ProfileService.dir
	_saved_profile = ProfileService.profile
	_dir = "user://test_end_screen_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))
	ProfileService.dir = _dir
	ProfileService.profile = ProfileService.new_profile()
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager")
	hud = arena.get_node("HUD") as CanvasLayer


func after_test() -> void:
	Rng.authority_override = -1
	Engine.time_scale = 1.0
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	ProfileService.dir = _saved_dir
	ProfileService.profile = _saved_profile
	for f in DirAccess.get_files_at(_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir))


func test_time_defeat_shows_cause_stats_and_focuses_replay() -> void:
	# Arrange
	wm.current_wave = 7
	# Act
	(wm.get("server") as Node).call("lose", "time")
	await get_tree().process_frame
	var screen: Control = hud.get("end_screen")
	assert_object(screen).is_not_null()
	screen.set("start_delay", 0.0)   # ni mise en scène de la défaite
	screen.set("lock", 0.0)   # verrou levé pour lire le focus sans attendre
	await get_tree().process_frame
	# Assert
	assert_bool(screen.visible).is_true()
	assert_str((screen.get("cause_label") as Label).text).is_equal("Temps écoulé")
	var lines := (screen.get("lines_label") as Label).text
	for part in ["Temps : ", "Éliminations : 0", "Niveau : 1", "Vague atteinte : 7", "Dégâts infligés : "]:
		assert_str(lines).contains(part)
	var replay: Button = screen.get("replay_button")
	assert_bool(replay.has_focus()).is_true()
	assert_bool(screen.is_connected("replay_requested", Callable(hud, "_replay"))).is_true()
	assert_bool(screen.is_connected("hub_requested", Callable(hud, "_go_hub"))).is_true()


func test_victory_shows_title_without_cause() -> void:
	(wm.get("server") as Node).call("win")
	await get_tree().process_frame
	var screen: Control = hud.get("end_screen")
	assert_str((screen.get("title_label") as Label).text).is_equal("VICTOIRE")
	assert_bool((screen.get("cause_label") as Label).visible).is_false()


# --- Verrou, réponse unique, une seule fin (report de la branche claude/2026-11-12-ecrans-de-fin) -------------

## Écran de fin détaché des changements de scène (un test ne doit ni recharger ni quitter l'arène), verrou posé.
func _detached_screen(lock: float, quiet := 0.0, max_lock := 120.0) -> Control:
	var screen: Control = hud.get("end_screen")
	screen.disconnect("replay_requested", Callable(hud, "_replay"))
	screen.disconnect("hub_requested", Callable(hud, "_go_hub"))
	screen.set("start_delay", 0.0)   # pas d'attente de la mise en scène de fin : ces tests portent sur le verrou
	screen.set("lock", lock)
	screen.set("lock_quiet", quiet)
	screen.set("lock_max", max_lock)
	return screen


func _count_requests(screen: Control) -> Dictionary:
	var counts := {"replay": 0, "hub": 0}
	screen.connect("replay_requested", func() -> void: counts["replay"] += 1)
	screen.connect("hub_requested", func() -> void: counts["hub"] += 1)
	return counts


## Appui puis relâchement d'une action, comme une vraie touche (un bouton valide au relâchement).
func _tap(action: String) -> void:
	for pressed: bool in [true, false]:
		var ev := InputEventAction.new()
		ev.action = action
		ev.pressed = pressed
		Input.parse_input_event(ev)
		Input.flush_buffered_events()
		await get_tree().process_frame


## Le verrou vient de `hud.json` (réglable sans toucher au code).
func test_end_screen_lock_values_come_from_hud_data() -> void:
	# Act
	(wm.get("server") as Node).call("lose", "time")
	await get_tree().process_frame
	# Assert
	var screen: Control = hud.get("end_screen")
	var data: Dictionary = GameData.get_domain("hud")
	assert_float(float(screen.get("lock"))).is_equal(float(data["end_screen_lock"]))
	assert_float(float(screen.get("lock_quiet"))).is_equal(float(data["end_screen_lock_quiet"]))
	assert_float(float(screen.get("lock_max"))).is_equal(float(data["end_screen_lock_max"]))
	assert_bool((screen.get("replay_button") as Button).disabled).is_true()


## Saut (= valider) et Échap pendant le verrou : aucune relance, aucun retour au hub.
func test_presses_during_the_lock_do_nothing() -> void:
	# Arrange
	(wm.get("server") as Node).call("lose", "no_lives")
	await get_tree().process_frame
	var screen := _detached_screen(60.0)
	var counts := _count_requests(screen)
	# Act
	await _tap("ui_accept")
	await _tap("ui_cancel")
	# Assert
	assert_bool(bool(screen.get("unlocked"))).is_false()
	assert_int(counts["replay"]).is_equal(0)
	assert_int(counts["hub"]).is_equal(0)


## Un joueur qui martèle une touche garde le verrou fermé jusqu'au calme, sans rien déclencher.
func test_repeated_presses_keep_the_lock_closed_until_quiet() -> void:
	# Arrange : durée minimale nulle, calme exigé très long
	(wm.get("server") as Node).call("lose", "time")
	await get_tree().process_frame
	var screen := _detached_screen(0.0, 60.0)
	var counts := _count_requests(screen)
	# Act
	await _tap("ui_accept")
	await get_tree().process_frame
	# Assert
	assert_bool(bool(screen.get("unlocked"))).is_false()
	# Act : calme atteint
	screen.set("lock_quiet", 0.0)
	await get_tree().process_frame
	await get_tree().process_frame
	# Assert
	assert_bool(bool(screen.get("unlocked"))).is_true()
	assert_bool((screen.get("replay_button") as Button).has_focus()).is_true()
	assert_int(counts["replay"]).is_equal(0)


## Après le verrou : Entrée sur « Rejouer » = une seule demande, même si on insiste ; droite puis Entrée = Hub.
func test_accept_requests_one_replay_and_right_then_accept_requests_hub() -> void:
	# Arrange
	(wm.get("server") as Node).call("lose", "time")
	await get_tree().process_frame
	var screen := _detached_screen(0.0)
	var counts := _count_requests(screen)
	await get_tree().process_frame
	# Act
	await _tap("ui_accept")
	await _tap("ui_accept")
	# Assert
	assert_int(counts["replay"]).is_equal(1)
	assert_int(counts["hub"]).is_equal(0)


func test_right_then_accept_requests_hub() -> void:
	# Arrange
	(wm.get("server") as Node).call("lose", "time")
	await get_tree().process_frame
	var screen := _detached_screen(0.0)
	var counts := _count_requests(screen)
	await get_tree().process_frame
	# Act
	await _tap("ui_right")
	await _tap("ui_accept")
	# Assert
	assert_bool((screen.get("hub_button") as Button).has_focus()).is_true()
	assert_int(counts["hub"]).is_equal(1)
	assert_int(counts["replay"]).is_equal(0)


## Une seule fin par partie : une défaite signalée après la victoire ne crée pas un second écran.
func test_first_result_stays_on_screen() -> void:
	# Arrange
	(wm.get("server") as Node).call("win")
	await get_tree().process_frame
	var first: Control = hud.get("end_screen")
	# Act
	hud.call("_on_defeat", 1, 0)
	await get_tree().process_frame
	# Assert
	assert_object(hud.get("end_screen")).is_same(first)
	var screens := hud.get_children().filter(func(c: Node) -> bool: return c.has_method("show_summary"))
	assert_int(screens.size()).is_equal(1)
	# Victoire avec le héros vivant : moment héros 3D, pas d'illustration ; la défaite qui suit n'en ajoute aucune
	assert_object(hud.get("victory_stage")).is_not_null()
	assert_int(hud.find_children("EndBackdrop*", "", true, false).size()).is_equal(0)


## Victoire, héros vivant (retour du 2026-12-11 « pas digne d'un jeu AAA ») : la caméra de victoire prend l'image,
## l'écran passe en mise en page « hero » et les ennemis restants se dissolvent puis sont cachés.
func test_victory_plays_the_hero_moment() -> void:
	# Arrange
	var enemy := Node3D.new()
	enemy.add_to_group("enemy")
	var mesh := MeshInstance3D.new()
	mesh.mesh = BoxMesh.new()
	enemy.add_child(mesh)
	arena.add_child(enemy)
	# Act
	(wm.get("server") as Node).call("win")
	await get_tree().process_frame
	var stage: Node = hud.get("victory_stage")
	for i in 3:
		stage.call("_update", 1.0)
	# Assert
	var screen: Control = hud.get("end_screen")
	assert_str(str(screen.get("layout"))).is_equal("hero")
	assert_bool((stage.get("cam") as Camera3D).is_current()).is_true()
	assert_bool(enemy.visible).is_false()
	assert_object(mesh.get_surface_override_material(0)).is_instanceof(ShaderMaterial)
	enemy.queue_free()




## Défaite (retour du 2026-12-11 « trop brutal, je ne vois même pas mon personnage mourir ») : même moment 3D que
## la victoire, réglages `defeat_stage` ; les ennemis restent visibles (pas de dissolution) et l'écran attend la mort.
func test_defeat_plays_the_hero_moment_without_dissolving_enemies() -> void:
	# Arrange
	var enemy := Node3D.new()
	enemy.add_to_group("enemy")
	var mesh := MeshInstance3D.new()
	mesh.mesh = BoxMesh.new()
	enemy.add_child(mesh)
	arena.add_child(enemy)
	# Act
	(wm.get("server") as Node).call("lose", "no_lives")
	await get_tree().process_frame
	var stage: Node = hud.get("victory_stage")
	for i in 3:
		stage.call("_update", 1.0)
	# Assert
	var screen: Control = hud.get("end_screen")
	assert_str(str(screen.get("layout"))).is_equal("hero")
	assert_float(float(screen.get("start_delay"))).is_greater(0.0)
	assert_bool((stage.get("cam") as Camera3D).is_current()).is_true()
	assert_bool(enemy.visible).is_true()
	assert_object(mesh.get_surface_override_material(0)).is_null()
	assert_int(hud.find_children("EndBackdrop*", "", true, false).size()).is_equal(0)
	enemy.queue_free()

## Disposition « héros » : la colonne de gauche (bilan, Maîtrise, rang) ne descend jamais sur les boutons, même
## quand la ligne « Encore … avant le Rang » s'affiche (elle chevauchait « Rejouer » avec Barlow, 2026-12-11).
func test_hero_layout_left_column_stays_above_the_buttons() -> void:
	# Arrange : bilan le plus haut, 3 objectifs + victoire et ligne « Encore … avant le Rang »
	var report := {"pm_gained": 80, "victory_bonus": 30, "rank_before": 5, "rank_after": 5, "pm_total": 1415,
		"progress": {"floor": 1200, "next": 1470, "ratio": 0.8},
		"accomplished": [{"label": "A", "pm": 30}, {"label": "B", "pm": 20}]}
	# Act
	(wm.get("server") as Node).call("win")
	await get_tree().process_frame
	var screen: Control = hud.get("end_screen")
	screen.call("show_meta", report)
	screen.call("_animate", 30.0)
	screen.call("_animate", 30.0)
	# Assert
	var left: Control = screen.get("_left")
	var buttons: Control = screen.get("_buttons")
	assert_str(str(screen.get("layout"))).is_equal("hero")
	assert_float(left.position.y + left.size.y).override_failure_message(
		"bas de la colonne %.0f, haut des boutons %.0f" % [left.position.y + left.size.y, buttons.position.y]
	).is_less_equal(buttons.position.y - 8.0)
	var head: Control = screen.get("_head")
	assert_float(left.position.y).override_failure_message("la colonne remonte sur le titre (haut %.0f, hauteur %.0f, titre %.0f)" % [left.position.y, left.size.y, head.position.y]).is_greater_equal(
		head.position.y + 250.0)

## Après la fin, une montée de niveau n'ouvre plus d'offre (elle mettait le jeu en pause par-dessus le bilan).
func test_level_up_after_the_end_opens_no_offer() -> void:
	# Arrange
	(wm.get("server") as Node).call("win")
	await get_tree().process_frame
	var player := get_tree().get_first_node_in_group("player")
	# Act
	player.emit_signal("leveled_up", 2)
	await get_tree().process_frame
	# Assert
	var offers: Node = arena.get_node("LevelUpUI")
	assert_bool(bool(offers.get("_open"))).is_false()
	assert_int(int(offers.call("pending_count"))).is_equal(0)
	assert_bool(get_tree().paused).is_false()


## Style d'interface nouveau (2026-11-23) : la légende « Éliminations » disparaît avec le reste du HUD sous le bilan.
func test_end_screen_hides_kills_caption() -> void:
	# Arrange
	var caption := hud.get_node_or_null("KillsCaption") as CanvasItem
	if caption == null or not caption.visible:   # style classique, ou HUD v3 (série à la place des éliminations)
		return
	assert_bool(caption.visible).is_true()
	# Act
	(wm.get("server") as Node).call("win")
	await get_tree().process_frame
	# Assert
	assert_bool(caption.visible).is_false()


# --- Sortie par les vrais boutons (audit 2026-11-30, chantier 5) -------------------------------------------------

## Écran de fin déverrouillé, sorties suivies : `leave_match` reçoit la scène visée au lieu de quitter l'arène.
func _unlocked_screen_with_exits(exits: Array) -> Control:
	hud.set("leave_match", func(path: String) -> void: exits.append(path))
	var screen: Control = hud.get("end_screen")
	screen.set("start_delay", 0.0)   # sans le temps fort de la victoire (mort du boss), réglé par hud.json
	screen.set("lock", 0.0)
	screen.set("lock_quiet", 0.0)
	await get_tree().process_frame
	await get_tree().process_frame
	return screen


## « Hub » au clavier (droite puis Entrée) : une seule sortie, vers le hub, partie dépausée, aucun ralenti laissé.
func test_hub_button_leaves_for_the_hub_unpaused() -> void:
	# Arrange
	(wm.get("server") as Node).call("lose", "time")
	await get_tree().process_frame
	var exits: Array = []
	await _unlocked_screen_with_exits(exits)
	# Act
	await _tap("ui_right")
	await _tap("ui_accept")
	await _tap("ui_accept")
	# Assert
	assert_array(exits).is_equal(["res://src/levels/hub/hub.tscn"])
	assert_bool(get_tree().paused).is_false()
	assert_float(Engine.time_scale).is_equal(1.0)


## « Rejouer » (Entrée) : relance la scène de la partie (par l'écran de chargement), une seule fois, partie dépausée.
func test_replay_button_relaunches_the_match_scene_once() -> void:
	# Arrange
	(wm.get("server") as Node).call("win")
	await get_tree().process_frame
	var exits: Array = []
	await _unlocked_screen_with_exits(exits)
	# Act
	await _tap("ui_accept")
	await _tap("ui_accept")
	# Assert
	assert_array(exits).is_equal(["res://src/levels/arena/arena.tscn"])
	assert_bool(get_tree().paused).is_false()


## Une carte qui instancie l'arène (Radôme) : « Rejouer » relance la carte, pas l'arène qu'elle contient.
func test_match_scene_path_is_the_outermost_scene() -> void:
	# Arrange
	var outer := Node.new()
	outer.scene_file_path = "res://src/levels/radome/radome_arena.tscn"
	var inner := Node.new()
	inner.scene_file_path = "res://src/levels/arena/arena.tscn"
	var probe: CanvasLayer = (load("res://src/ui/hud.gd") as GDScript).new()
	outer.add_child(inner)
	inner.add_child(probe)
	# Act
	var path := str(probe.call("match_scene_path"))
	# Assert
	assert_str(path).is_equal("res://src/levels/radome/radome_arena.tscn")
	outer.free()
