extends SceneTree
## Captures des offres en coop (plan multijoueur E05b-c) dans la scène « coop locale », depuis la caméra du héros local,
## en 1920×1080 : indicateur « ★ OFFRES ×N [C] » au HUD, puis bande de cartes ouverte au clavier (C), puis la même
## bande après un appui manette (aide « Stick D ←/→ · LB… »), puis l'indicateur à la manette (« [LB] »). Le jeu tourne
## pendant toute la capture (pas de pause) ; les bots combattent autour du héros.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_coop_offres.gd -- [secondes de jeu avant la 1re capture]
## Fichiers : production/qa/evidence/coop-offre-{indicateur-clavier,bande-clavier,bande-manette,indicateur-manette}-2026-11-21.png

const OUT := "res://production/qa/evidence/coop-offre-%s-2026-11-21.png"
const SCENE := "res://src/levels/arena/coop_local_test.tscn"
const SEED := 20261121

var _seconds := 7.0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_seconds = float(args[0])
	_run.call_deferred()


func _run() -> void:
	var settings := root.get_node("MatchSettings")
	settings.set("hero", "fantassin")
	settings.set("seed", SEED)
	settings.set("mutators", "off")
	change_scene_to_file(SCENE)
	for i in 5:
		await process_frame
	var local := current_scene.get_node("Player")
	local.set("hub_mode", true)   # invulnérable pour la capture
	var arm := local.get("spring_arm") as Node3D
	arm.rotation.x = deg_to_rad(-26.0)
	for i in int(_seconds * 60.0):
		await physics_frame
	var server := current_scene.get_node("MatchServer")
	var ui := current_scene.get_node("LevelUpUI")
	# Trois montées de niveau et une récompense d'Autel pour le joueur local : réserve de 4 dont 1 de boss
	for i in 3:
		local.call("add_xp", int(local.call("xp_needed")))
	current_scene.get_node("WaveManager").call("_on_pact_made", int(local.get("slot")), 1)
	await _frames(8)
	_shot("indicateur-clavier", server, ui)
	# Bande ouverte à la touche C, deuxième carte sélectionnée (molette)
	_tap_key(KEY_C)
	await _frames(3)   # les appuis simulés sont traités à l'image suivante : la bande s'ouvre (verrou armé) ici
	for i in 200:   # verrou anti-clic (0,5 s sans appui, temps réel) : le rendu logiciel est lent, on attend sa levée
		if bool(ui.call("_unlocked")):
			break
		await process_frame
	_wheel(MOUSE_BUTTON_WHEEL_DOWN)
	await _frames(8)
	_shot("bande-clavier", server, ui)
	# Un appui manette (croix →) : l'aide passe aux boutons de la manette, la carte suivante est choisie
	_pad_button(JOY_BUTTON_DPAD_RIGHT)
	await _frames(8)
	_shot("bande-manette", server, ui)
	# B (Échap) : la bande se ferme, l'indicateur montre LB
	var esc := InputEventKey.new()
	esc.physical_keycode = KEY_ESCAPE
	esc.keycode = KEY_ESCAPE
	esc.pressed = true
	ui.call("_input", esc)   # Échap direct à l'écran (le menu pause de la scène ne doit pas s'ouvrir pour la capture)
	_pad_button(JOY_BUTTON_A, false)
	await _frames(8)
	_shot("indicateur-manette", server, ui)
	quit()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _tap_key(code: Key) -> void:
	for pressed in [true, false]:
		var ev := InputEventKey.new()
		ev.physical_keycode = code
		ev.keycode = code
		ev.pressed = pressed
		Input.parse_input_event(ev)


func _wheel(button: MouseButton) -> void:
	for pressed in [true, false]:
		var ev := InputEventMouseButton.new()
		ev.button_index = button
		ev.pressed = pressed
		Input.parse_input_event(ev)


## Appui de manette envoyé à l'écran et à l'indicateur seulement (`to_screen` faux : seul le HUD l'entend).
func _pad_button(button: JoyButton, to_screen := true) -> void:
	var ev := InputEventJoypadButton.new()
	ev.button_index = button
	ev.pressed = true
	var indicator := current_scene.find_child("OfferIndicator", true, false)
	if indicator != null:
		indicator.call("_input", ev)
	if to_screen:
		current_scene.get_node("LevelUpUI").call("_input", ev)
	else:
		current_scene.get_node("LevelUpUI").call("_note_device", ev)


func _shot(tag: String, server: Node, ui: Node) -> void:
	var img := root.get_viewport().get_texture().get_image()
	var path := OUT % tag
	var err := img.save_png(ProjectSettings.globalize_path(path))
	var indicator := current_scene.find_child("OfferIndicator", true, false)
	print("SHOT ", tag, " ", img.get_size(), " err=", err, " pause=", paused, " tick=", server.get("tick"),
		" bande=", ui.get("_open"), " réserve=", server.call("pending_offers", int(current_scene.get_node("Player").get("slot"))),
		" indicateur=« ", indicator.call("shown_text") if indicator else "?", " » titre=« ",
		(ui.get("_title") as Label).text, " » aide=« ", (ui.get("_hint") as Label).text, " »")
