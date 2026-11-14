extends SceneTree
## Affiche en texte des plans d'arène générés (contrôle rapide du générateur, sans rendu).
## <godot> --headless --path . -s res://tools/qa/dump_arenes.gd -- [nombre] [graine] [univers,contour,gabarit]
## Légende : « . » sol, « # » contour plein, lettre = obstacle (S socle, E estrade, P pilier, M muret, B bloc),
## « c » coffre, « i » point d'intérêt, « @ » départ du héros.

const ArenaGenerator := preload("res://src/gameplay/arena/arena_generator.gd")
const ArenaLayout := preload("res://src/gameplay/arena/arena_layout.gd")
const GameData := preload("res://src/core/game_data.gd")


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	var count := int(args[0]) if args.size() > 0 else 4
	var first := int(args[1]) if args.size() > 1 else 1
	var forced := {}
	if args.size() > 2:
		var parts := str(args[2]).split(",")
		for k in mini(parts.size(), 3):
			if parts[k] != "":
				forced[["biome", "shape", "template"][k]] = parts[k]
	var cfg := GameData.load_json("res://assets/data/arena_gen.json")
	var stats := {}
	var total_ms := 0.0
	for s in count:
		var t0 := Time.get_ticks_usec()
		var layout := ArenaGenerator.generate(first + s, cfg, forced)
		total_ms += (Time.get_ticks_usec() - t0) / 1000.0
		var key := "%s/%s%s" % [layout.shape, layout.template, " (secours)" if layout.fallback else ""]
		stats[key] = int(stats.get(key, 0)) + 1
		stats["essai %d" % layout.attempt] = int(stats.get("essai %d" % layout.attempt, 0)) + 1
		if count <= 12:
			print("graine %d : %s, %s, %s, %.0f m², %d obstacles, essai %d" % [first + s, layout.biome, layout.shape,
				layout.template, layout.floor_area(), layout.obstacles.size(), layout.attempt])
			print(_ascii(layout))
	if count > 12:
		var keys := stats.keys()
		keys.sort()
		for k: String in keys:
			print("%5d  %s" % [stats[k], k])
	print("moyenne %.2f ms par plan" % (total_ms / count))
	quit()


func _ascii(layout: ArenaLayout) -> String:
	var rows: Array[String] = []
	var letters := {}
	for o in layout.obstacles:
		for b in range(int(o["j"]), int(o["j"]) + int(o["h"])):
			for a in range(int(o["i"]), int(o["i"]) + int(o["w"])):
				letters[Vector2i(a, b)] = str(o["kind"]).substr(0, 1).to_upper()
	var marks := {}
	for p: Vector2 in layout.markers["chests"]:
		marks[layout.cell_of(Vector3(p.x, 0, p.y))] = "c"
	for p: Vector2 in layout.markers["poi"]:
		marks[layout.cell_of(Vector3(p.x, 0, p.y))] = "i"
	marks[Vector2i(layout.cells / 2, layout.cells / 2)] = "@"
	for j in layout.cells:
		var row := ""
		for i in layout.cells:
			var c := Vector2i(i, j)
			if layout.at(i, j) == ArenaLayout.WALL:
				row += "# "
			elif letters.has(c):
				row += letters[c] + " "
			else:
				row += str(marks.get(c, ".")) + " "
		rows.append(row)
	return "\n".join(rows)
