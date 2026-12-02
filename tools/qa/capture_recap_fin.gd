extends SceneTree
## Écran de fin avec le récapitulatif (2026-12-02) : dégâts par source et objets décisifs, depuis une vraie arène.
## Les objets sont de vrais objets de `loot_items.json` ajoutés au héros ; les coups passent par le vrai signal
## `hit_landed` écouté par le serveur de partie (étiquettes réelles du kit). LIMITE : la répartition des dégâts est
## posée par l'outil, ce n'est pas une partie jouée.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##   --audio-driver Dummy -s res://tools/qa/capture_recap_fin.gd -- <héros> <victoire|defaite> <suffixe>
## Fichier : production/qa/evidence/recap-fin-2026-12-02/<héros>-<issue>-<suffixe>.png

const OUT := "res://production/qa/evidence/recap-fin-2026-12-02/"
const Combat := preload("res://src/gameplay/combat/combat.gd")
const DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")
const GameData := preload("res://src/core/game_data.gd")

## Coups posés par héros : [étiquette, dégâts]. Objets : identifiants de `loot_items.json`.
const PLANS := {
	"fantassin": {"hits": [["combo", 2400], ["finisher", 1900], ["blade", 3100], ["blade_ult", 1300], ["plunge", 700],
		["rust_burst", 420], ["chain", 980], ["finisher_blast", 610]],
		"items": ["blade_count_epique", "gant_surcharge", "finisher_explosif", "lame_aiguisee", "lame_aiguisee",
			"cape_dernier_souffle"]},
	"severe": {"hits": [["combo", 1800], ["finisher", 1500], ["braise", 2600], ["detonation_braise", 900],
		["flammeche", 400], ["couronne", 2100], ["dash_echo", 350]],
		"items": ["ember_count_add_epique", "dague_phase", "crown_pyres", "lame_aiguisee"]},
}

var _started := false


func _initialize() -> void:
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _run() -> void:
	if _started:
		return
	_started = true
	var args := OS.get_cmdline_user_args()
	var hero := str(args[0]) if args.size() > 0 else "fantassin"
	var won := (str(args[1]) if args.size() > 1 else "victoire") == "victoire"
	var suffix := str(args[2]) if args.size() > 2 else "1080"
	root.get_node("MatchSettings").set("hero", hero)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(40)
	var player := get_first_node_in_group("player")
	player.set("_hurt_left", 9999.0)
	var catalog := {}
	for it: Dictionary in GameData.get_domain("loot_items").get("items", []):
		catalog[str(it["id"])] = it
	var plan: Dictionary = PLANS.get(hero, PLANS["fantassin"])
	for id: String in plan["items"]:
		if catalog.has(id):
			player.call("add_item", (catalog[id] as Dictionary).duplicate(true))
	await create_timer(5.0).timeout   # les textes de prise d'objet s'effacent avant la fin de partie
	var target := Node3D.new()
	target.add_to_group("enemy")
	current_scene.add_child(target)
	for hit: Array in plan["hits"]:
		var p: RefCounted = DamagePacket.make(float(hit[1]), Vector3.ZERO)
		p.set("team", "hero")
		p.set("source", player)
		p.set("tag", str(hit[0]))
		p.set("final_damage", int(hit[1]))
		Combat.events().hit_landed.emit(p, target)
	# Vraie fin de partie par le serveur : bilan de Maîtrise compris (profil de la machine de capture)
	var server: Node = current_scene.get_node("MatchServer")
	server.get("run_stats").call("note_wave", 9)
	if won:
		server.call("win")
	else:
		server.call("lose", "time")
	await _wait(60)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var img := root.get_viewport().get_texture().get_image()
	var path := ProjectSettings.globalize_path(OUT + "%s-%s-%s.png" % [hero, "victoire" if won else "defaite", suffix])
	print("SHOT ", path, " ", img.save_png(path))
	quit()
