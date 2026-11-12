extends SceneTree
## Captures des événements aléatoires (GDD Événements aléatoires) : Autel du Pacte vu de loin avec son bandeau,
## invite au contact, bandeau d'une Anomalie, puis étal du Marchand Louche.
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 -s res://tools/qa/capture_events.gd
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_events.gd

const OUT := "res://production/qa/evidence/"
const ARENA := "res://src/levels/arena/arena.tscn"
const DATE := "2026-11-12"


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", name, " ", img.save_png(ProjectSettings.globalize_path(OUT + name)), " ", img.get_size())


## Attend `seconds` secondes réelles (le rendu logiciel peut tomber à quelques images par seconde).
func _wait_s(seconds: float) -> void:
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	while Time.get_ticks_msec() < end:
		await process_frame


## Attend que le bandeau du HUD affiche `title` (temps de jeu, quelle que soit la vitesse du rendu).
func _wait_banner(title: String) -> void:
	var banner := current_scene.get_node("HUD").get("banner") as Label
	for i in 2000:
		if banner.text == title and banner.modulate.a > 0.95:
			return
		await process_frame


## Fige la partie pour la capture : pas de vague, héros invulnérable.
func _freeze_match() -> void:
	current_scene.get_node("WaveManager").set_physics_process(false)
	(get_first_node_in_group("player") as Node).set("_hurt_left", 9999.0)


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	change_scene_to_file(ARENA)
	await _wait(10)
	_freeze_match()
	var director: Node = current_scene.get_node("WaveManager").get("events")
	var player := get_first_node_in_group("player") as Node3D
	var p := player.global_position
	# 1. L'autel apparaît plus loin dans l'arène : colonne de lumière dorée et bandeau d'annonce
	director.call("start_event", "autel_pacte")
	(director.call("altar") as Node3D).position = p + Vector3(2.5, 0.0, -9.0)
	await _wait_banner("Autel du Pacte")
	await _shot("evenement-autel-loin-%s.png" % DATE)
	# 2. Au contact : invite avec le coût du pacte
	(director.call("altar") as Node3D).position = p + Vector3(0.0, 0.0, -1.2)
	var hud := current_scene.get_node("HUD")
	(hud.get("banner") as CanvasItem).modulate.a = 0.0
	(hud.get("subtitle") as CanvasItem).modulate.a = 0.0
	await _wait_s(1.0)
	(director.call("altar") as Node).call("refresh_prompt")
	await _shot("evenement-autel-invite-%s.png" % DATE)
	# 3. Anomalie : bandeau de la règle temporaire
	director.call("start_event", "anomalie_rage")
	await _wait_banner("Anomalie : Rage du Sang")
	await _shot("evenement-anomalie-%s.png" % DATE)
	# 4. Marchand Louche : étal ouvert, avec un article maudit (forcé pour la capture) et son inconvénient affiché
	director.call("start_event", "marchand_louche")
	(current_scene.get_node("WaveManager").get("server") as Node).call("grant", 1, {"gold": 60})
	var stock: Array = director.get("stock")
	var merchant: Dictionary = (director.get("cfg") as Dictionary)["events"]["marchand_louche"]
	var curse: Dictionary = (merchant["curses"] as Array)[0]
	stock[1]["item"] = preload("res://src/gameplay/events/event_rules.gd").cursed(stock[1]["item"], curse)
	stock[1]["cursed"] = true
	stock[1]["curse"] = str(curse["label"])
	director.call("open_merchant", player)
	await _wait_s(1.0)
	await _shot("evenement-marchand-etal-%s.png" % DATE)
	quit()
