extends SceneTree
## Écran de victoire refait (2026-12-10) : captures pendant l'entrée animée et une fois posé, depuis une vraie arène et
## une vraie fin de partie (`MatchServer.win()` → `WaveManager.victory` → HUD). Des Faucheurs vivants sont posés au
## contact du héros : la vie du héros doit rester la même après la victoire (combat figé, PR 344).
## Objets réels de `loot_items.json`, coups passés par le vrai signal `hit_landed` (étiquettes du kit). LIMITE : la
## répartition des dégâts et le boss final (nom seul) sont posés par l'outil, ce n'est pas une partie jouée.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_ecran_victoire.gd -- <suffixe> [defaite]
## Fichiers : production/qa/evidence/ecran-victoire-2026-12-10/victoire-<instant>-<suffixe>.png
## Avec « defaite » (2026-12-11) : le héros meurt sans vie restante (vraie mort, clip et mise en scène de défaite),
## fichiers defaite-<instant>-<suffixe>.png.

const OUT := "res://production/qa/evidence/ecran-victoire-2026-12-10/"
const Combat := preload("res://src/gameplay/combat/combat.gd")
const DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")
const GameData := preload("res://src/core/game_data.gd")
const PROFILE_DIR := "user://capture_ecran_victoire"

const HITS := [["blade", 205000], ["blade_ult", 26500], ["combo", 20600], ["kill_shards", 14700], ["chain", 11800],
	["finisher", 9000], ["plunge", 6671]]
const ITEMS := ["blade_count_epique", "boomerang_jumeau", "gant_surcharge", "lame_aiguisee"]

var _started := false
var _suffix := "1080"
var _kind := "victoire"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		_suffix = args[0]
	if args.size() > 1:
		_kind = args[1]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(label: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	var path := ProjectSettings.globalize_path(OUT + "%s-%s-%s.png" % [_kind, label, _suffix])
	print("SHOT ", path, " ", img.save_png(path))


func _run() -> void:
	if _started:
		return
	_started = true
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(PROFILE_DIR))
	var ps: Node = root.get_node("ProfileService")
	ps.set("dir", PROFILE_DIR)
	ps.set("profile", ps.call("new_profile"))
	var profile: Dictionary = ps.get("profile")
	profile["meta"] = {"pm": 1335}   # rang en cours de route : la barre montre la part gagnée
	var settings: Node = root.get_node("Settings")
	if settings.get("gameplay") is Dictionary:
		(settings.get("gameplay") as Dictionary)["colorblind_mode"] = "none"   # la VM est réglée en tritanopie
	TranslationServer.set_locale("fr")
	root.get_node("MatchSettings").set("hero", "fantassin")
	root.get_node("MatchSettings").set("map", "cour")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(40)
	var player := get_first_node_in_group("player")
	var catalog := {}
	for it: Dictionary in GameData.get_domain("loot_items").get("items", []):
		catalog[str(it["id"])] = it
	for id: String in ITEMS:
		if catalog.has(id):
			player.call("add_item", (catalog[id] as Dictionary).duplicate(true))
	await create_timer(5.0).timeout   # les textes de prise d'objet s'effacent avant la fin de partie
	var target := Node3D.new()
	target.add_to_group("enemy")
	current_scene.add_child(target)
	for hit: Array in HITS:
		var p: RefCounted = DamagePacket.make(float(hit[1]), Vector3.ZERO)
		p.set("team", "hero")
		p.set("source", player)
		p.set("tag", str(hit[0]))
		p.set("final_damage", int(hit[1]))
		Combat.events().hit_landed.emit(p, target)
	target.queue_free()
	# Faucheurs au contact : sans le gel, ils frapperaient le héros derrière l'écran de fin
	var reaper := load("res://src/gameplay/enemies/enemy.tscn") as PackedScene
	var pos := (player as Node3D).global_position
	for i in 4:
		var e := reaper.instantiate() as Node3D
		e.position = pos + Vector3(cos(i * 1.57) * 1.8, 0.3, sin(i * 1.57) * 1.8)
		current_scene.add_child(e)
	await create_timer(0.6).timeout
	var wm: Node = current_scene.get_node("WaveManager")
	var server: Node = current_scene.get_node("MatchServer")
	wm.set("current_wave", 20)
	server.set("kills", 494)
	server.get("run_stats").call("note_wave", 20)
	server.get("run_stats").set("bosses_killed", 1)
	var fake := Node3D.new()
	var s := GDScript.new()
	s.source_code = "extends Node3D\nvar boss := {\"name\": \"Le Contremaître\"}\n"
	s.reload()
	fake.set_script(s)
	current_scene.add_child(fake)
	wm.set("boss", fake)
	var hp_before := float(player.get("health"))
	server.call("register_kill", true)
	if _kind == "defaite":
		server.set("respawns_used", int(server.call("respawns_total")))
		player.set("health", 0.0)
		player.call("_die")
	else:
		server.call("win")
	var t0 := Time.get_ticks_msec()
	for label: String in ["0-temps-fort", "1-camera", "2-entree", "3-pose"]:
		var at: float = {"0-temps-fort": 0.6, "1-camera": 1.8, "2-entree": 3.2, "3-pose": 8.0}[label]
		# Temps du plan quand il existe (rendu logiciel lent : quelques images par seconde), sinon l'horloge
		while true:
			var stage: Node = current_scene.get_node("HUD").get("victory_stage")
			var now := float(stage.get("_t")) if stage != null else float(Time.get_ticks_msec() - t0) / 1000.0
			if now >= at or Time.get_ticks_msec() - t0 > 240000:
				break
			await process_frame
		_shot(label)
		var st: Node = current_scene.get_node("HUD").get("victory_stage")
		if st != null:
			print("plan ", label, " t=", st.get("_t"), " cam=", (st.get("cam") as Camera3D).global_position if st.get("cam") != null else Vector3.ZERO)
	var hud_node: Node = current_scene.get_node("HUD")
	var screen: Node = hud_node.get("end_screen")
	if screen != null and str(screen.get("layout")) == "hero":
		screen.call("toggle_details")
		for i in 6:
			await process_frame
		_shot("4-details")
	print("PV du héros avant la victoire : ", hp_before, ", après : ", float(player.get("health")))
	quit()
