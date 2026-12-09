extends SceneTree
## Vérifie en jeu la musique de combat (audit AAA 2026-12-09, constat 1) : lance l'arène, laisse tourner la
## préparation puis la vague, et relève toutes les secondes le thème demandé, le thème joué et le fichier.
## Le dossier local (musique sous droits, éditeur seulement) est ignoré si absent : c'est le cas du .exe et de la CI.
## xvfb-run -a <godot> --path . --audio-driver Dummy -s res://tools/qa/verif_musique_combat.gd
## Sortie : lignes « MUSIQUE t=… phase=… theme=… joue=… fichier=… » puis « VERDICT ok|echec ».

const SEED := 20261209
const SECONDS := 14


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var settings := root.get_node("MatchSettings")
	settings.set("hero", "fantassin")
	settings.set("seed", SEED)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	for i in 40:
		await process_frame
	var player := get_first_node_in_group("player")
	player.set("_hurt_left", 9999.0)
	player.set("_hurt_ticks", 100000)
	var music := root.get_node("Music")
	var server := current_scene.get_node_or_null("MatchServer")
	var names: Array = server.get_script().get_script_constant_map()["Phase"].keys()
	var arena_heard := false
	for s in SECONDS:
		await create_timer(1.0).timeout
		var theme: String = music.call("current_theme")
		var file := ""
		var data: Dictionary = music.get("_themes").get(music.get("_applied_theme"), {})
		for p: AudioStreamPlayer in data.get("players", []):
			if p.playing and p.volume_db > -40.0:
				file = p.stream.resource_path if p.stream.resource_path != "" else "(copie en boucle)"
		var phase: String = names[int(server.get("phase"))]
		print("MUSIQUE t=%ds phase=%s theme=%s joue=%s mode=%s fichier=%s" % [s + 1, phase, theme,
			music.get("_applied_theme"), music.call("mode_of", theme), file])
		if phase == "WAVE" and theme == "arena":
			arena_heard = true
	print("VERDICT ", "ok" if arena_heard else "echec")
	quit(0 if arena_heard else 1)
