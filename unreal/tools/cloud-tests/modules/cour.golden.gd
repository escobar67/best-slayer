extends SceneTree
## Écrit les valeurs de référence du VRAI jeu Godot pour la Cour des Astres Morts (BSCourGolden.h) : relief tiré au sort
## et portes des vagues.
## Lancer depuis la racine du dépôt :
##   godot --headless --path . -s unreal/tools/cloud-tests/modules/cour.golden.gd -- <fichier de sortie>

const ArenaLayout := preload("res://src/levels/arena/arena_layout.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const Difficulty := preload("res://src/gameplay/waves/difficulty_rules.gd")
const Gates := preload("res://src/gameplay/waves/wave_gates.gd")

const KINDS := {"dais": 0, "pit": 1, "plinth": 2, "stump": 3, "terrace": 4}

var lines: PackedStringArray = []


func _init() -> void:
	lines.append("#pragma once")
	lines.append("")
	lines.append("// Généré par unreal/tools/cloud-tests/modules/cour.golden.gd avec Godot %s : ne pas modifier à la main." % Engine.get_version_info()["string"])
	lines.append("")
	lines.append("namespace BSCourGolden")
	lines.append("{")
	_relief()
	_gates()
	lines.append("}")
	var f := FileAccess.open(OS.get_cmdline_user_args()[0], FileAccess.WRITE)
	f.store_string("\n".join(lines) + "\n")
	f.close()
	quit()


func _json(path: String) -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string(path))


func _d(v: float) -> String:
	var s := String.num(v, 12)
	return s if s.contains(".") else s + ".0"


## Un élément par ligne : graine de la partie, graine du relief, type (ordre d'EBSCourFeature), x, z, rotation, puis
## quatre mesures : dais (demi-plateau, hauteur, rampe, octogone), bassin (rayon, profondeur, bord, 0),
## socle (largeur, hauteur, épaisseur, 0), fût (rayon, hauteur, 0, 0), terrasse (côté, bord, hauteur, rampe).
func _relief() -> void:
	var cfg := _json("res://assets/data/arena_layout.json")
	var masters: Array[int] = [0, 1, 12, -1, 4294967295, 2147483648]
	for i in 54:
		masters.append(i * 7919 + 3)
	lines.append("\tstruct FRelief { long long Master; unsigned long long Seed; int Kind; double X; double Z; double Rot; double A; double B; double C; double D; };")
	lines.append("\tinline const FRelief Relief[] = {")
	var probes: PackedStringArray = []
	for m in masters:
		var s := ArenaLayout.arena_seed(m)
		var layout := ArenaLayout.generate(s, cfg)
		var tag := "%d, 0x%sULL" % [m, _hex(s)]
		for f: Dictionary in layout["features"]:
			var p: Vector2 = f.get("pos", Vector2.ZERO)
			var v: Array = []
			match f["kind"]:
				"dais": v = [f["top_half"], f["height"], f["run"], 1.0 if f["shape"] == "octo" else 0.0]
				"pit": v = [f["radius"], f["depth"], f["rim"], 0.0]
				"plinth": v = [f["size"].x, f["size"].y, f["size"].z, 0.0]
				"stump": v = [f["radius"], f["height"], 0.0, 0.0]
				"terrace": v = [f["side"], f["inner_edge"], f["height"], f["run"]]
			lines.append("\t\t{%s, %d, %s, %s, %s, %s, %s, %s, %s}," % [tag, KINDS[f["kind"]], _d(p.x), _d(p.y),
				_d(float(f.get("rot", 0.0))), _d(v[0]), _d(v[1]), _d(v[2]), _d(v[3])])
			if f["kind"] == "pit":
				var q := p + Vector2(float(f["radius"]) + float(f["rim"]) * 0.4, 0.0)
				probes.append("\t\t{%d, %s, %s, %s}," % [m, _d(q.x), _d(q.y), _d(ArenaLayout.ground_height(layout, q))])
	lines.append("\t};")
	lines.append("\t/** Hauteur du sol sur le bord d'un bassin. */")
	lines.append("\tstruct FGround { long long Master; double X; double Z; double Height; };")
	lines.append("\tinline const FGround Ground[] = {")
	lines.append_array(probes)
	lines.append("\t};")


func _hex(v: int) -> String:
	var s := ""
	for i in 16:
		s = "0123456789abcdef"[(v >> (i * 4)) & 15] + s
	return s


func _ids(a: Array) -> String:
	return ",".join(PackedStringArray(a.map(func(v: Variant) -> String: return str(v))))


func _gates() -> void:
	lines.append("\t/** Portes tirées vague après vague sur les 16 points de la Cour, héros en (3 ; -14), complétées à 4 ; écart (°). */")
	lines.append("\tstruct FGates { const char* Map; int Seed; int Count; const char* Ids; const char* More; double Gap; };")
	lines.append("\tinline const FGates Gates[] = {")
	var waves := _json("res://assets/data/arena_waves.json")
	var maps := _json("res://assets/data/arena_maps.json")
	var heroes := [Vector3(3.0, 0.0, -14.0)]
	for map: String in ["cour", "cour_jour"]:
		var cfg := MapCatalog.arena_cfg(Difficulty.apply(waves, "normal"), maps, map)
		var pts := Gates.points(cfg)
		var usable := func(p: Vector3) -> bool: return Gates.clear_of_heroes(p, heroes, cfg)
		for s in (16 if map == "cour" else 4):
			var rng := GameRng.new(40 + s)
			var previous: Array = []
			for w in 6:
				var n: int = [3, 3, 4, 2, 1, 3][w]
				var ids := Gates.pick(pts, n, previous, cfg, rng, usable)
				var more := Gates.pick_more(pts, ids, 4, previous, cfg, rng, usable)
				lines.append('\t\t{"%s", %d, %d, "%s", "%s", %s},' % [map, 40 + s, n, _ids(ids), _ids(more), _d(Gates.widest_gap_deg(pts, ids))])
				previous = ids
	lines.append("\t};")
