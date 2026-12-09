extends SceneTree
## Vérifie en jeu les sons du constat 15 de l'audit AAA (2026-12-09) : pour chaque arène, l'ambiance part en boucle
## sur le bus Ambiance ; pendant la vague, relève les sons joués sur les ennemis (impacts, préparations,
## vocalisations, morts) et vérifie qu'aucun n'utilise un fichier de son du héros.
## xvfb-run -a <godot> --path . --audio-driver Dummy -s res://tools/qa/verif_sons_ennemis.gd
## Sortie : lignes « AMBIANCE … », « SONS … » puis « VERDICT ok|echec ».

const SEED := 20261209
const MAPS := {"cour": "res://src/levels/arena/arena.tscn", "radome": "res://src/levels/radome/radome_arena.tscn",
	"fonderie": "res://src/levels/fonderie/fonderie_arena.tscn"}
const WAVE_SECONDS := 30


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var ok := true
	var audio := root.get_node("Audio")
	var settings := root.get_node("MatchSettings")
	var heard := {}
	for map_id: String in MAPS:
		settings.set("hero", "fantassin")
		settings.set("seed", SEED)
		change_scene_to_file(MAPS[map_id])
		for i in 60:
			await process_frame
		var amb: AudioStreamPlayer = audio.get("_ambience")
		var line := "AMBIANCE carte=%s evenement=%s" % [map_id, audio.call("ambience_event")]
		if amb == null:
			print(line, " lecteur=absent")
			ok = false
			continue
		await create_timer(3.0).timeout
		print(line, " bus=%s joue=%s boucle=%s volume=%.1f dB duree=%.1f s" % [amb.bus, amb.playing,
			amb.stream.get("loop"), amb.volume_db, amb.stream.get_length()])
		ok = ok and amb.playing and amb.bus == "Ambiance" and bool(amb.stream.get("loop")) \
			and str(audio.call("ambience_event")) == "amb_" + map_id
	# Une vague à la Fonderie (dernière carte chargée) : relève les sons des ennemis par les lecteurs actifs
	var player := get_first_node_in_group("player")
	if player:
		player.set("_hurt_left", 9999.0)
		player.set("_hurt_ticks", 100000)
	var combat: GDScript = load("res://src/gameplay/combat/combat.gd")
	var start := Time.get_ticks_msec()
	var next_hit := 0
	while Time.get_ticks_msec() - start < WAVE_SECONDS * 1000:
		await process_frame
		# des coups de héros sur un ennemi au hasard (graine fixe) toutes les 0,2 s : impacts puis morts
		if Time.get_ticks_msec() >= next_hit:
			next_hit = Time.get_ticks_msec() + 200
			var foes := get_nodes_in_group("enemy")
			if not foes.is_empty() and player:
				var foe: Node3D = foes[(next_hit / 200) % foes.size()]
				combat.call("hit", foe, 9.0, player.global_position, 0.0, {"team": "hero", "source": player})
		for id: int in audio.get("_players"):
			var p: Node = audio.get("_players")[id]
			if is_instance_valid(p) and p.get("stream") != null:
				var path: String = p.get("stream").resource_path.get_file()
				if path.begins_with("enemy_") or path.begins_with("telegraph_") or path.begins_with("fuse_"):
					heard[path] = int(heard.get(path, 0)) + 1
	var cfg: Dictionary = audio.get("cfg")
	var hero_files := {}
	for id: String in cfg["events"]:
		if not (id.begins_with("imp_") or id.begins_with("enemy_") or id.begins_with("telegraph_") or id == "fuse_beep"):
			for f: Variant in (cfg["events"][id] as Dictionary).get("files", []):
				hero_files[str(f)] = id
	var borrowed: Array = heard.keys().filter(func(f: String) -> bool: return hero_files.has(f))
	print("SONS entendus sur les ennemis (%d fichiers) : %s" % [heard.size(), str(heard.keys())])
	print("SONS empruntés au héros : %s" % str(borrowed))
	ok = ok and borrowed.is_empty()
	audio.call("stop_ambience")
	print("VERDICT ", "ok" if ok else "echec")
	quit(0 if ok else 1)
