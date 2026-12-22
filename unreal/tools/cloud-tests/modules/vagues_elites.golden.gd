extends SceneTree
## Écrit les valeurs de référence du VRAI jeu Godot pour les tests des vagues et des Élites (BSWaveGolden.h).
## Lancer depuis la racine du dépôt :
##   godot --headless --path . -s unreal/tools/cloud-tests/modules/vagues_elites.golden.gd -- <fichier de sortie>

const GameRng := preload("res://src/core/game_rng.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const Difficulty := preload("res://src/gameplay/waves/difficulty_rules.gd")
const Composer := preload("res://src/gameplay/waves/wave_composer.gd")
const Schedule := preload("res://src/gameplay/waves/wave_schedule.gd")
const Gates := preload("res://src/gameplay/waves/wave_gates.gd")
const Placer := preload("res://src/gameplay/waves/spawn_placer.gd")
const Rotating := preload("res://src/gameplay/waves/rotating_gates.gd")
const Rift := preload("res://src/gameplay/events/rift_rules.gd")
const Elite := preload("res://src/gameplay/enemies/elite_rules.gd")

const LETTERS := {"faucheur": "f", "tireur": "t", "tank": "k", "petard": "p", "fissureur": "x", "soigneur": "s", "volant": "v"}
const PORTED := ["faucheur", "tireur", "tank", "petard"]
const STEP := 1.0 / 60.0

var waves: Dictionary
var enemies: Dictionary
var maps: Dictionary
var lines: PackedStringArray = []


func _init() -> void:
	waves = _json("res://assets/data/arena_waves.json")
	enemies = _json("res://assets/data/enemies.json")
	maps = _json("res://assets/data/arena_maps.json")
	lines.append("#pragma once")
	lines.append("")
	lines.append("// Généré par unreal/tools/cloud-tests/modules/vagues_elites.golden.gd avec Godot %s : ne pas modifier à la main." % Engine.get_version_info()["string"])
	lines.append("// Ennemi : f faucheur, t tireur, k tank, p petard, x fissureur, s soigneur, v volant ; majuscule = Élite, suivi de")
	lines.append("// l'initiale de ses affixes (r rapide, b blinde, n instable, i incendiaire) entre parenthèses.")
	lines.append("")
	lines.append("namespace BSWaveGolden")
	lines.append("{")
	_compose()
	_numbers()
	_specials()
	_gates()
	_places()
	_portals()
	_affixes()
	lines.append("}")
	var f := FileAccess.open(OS.get_cmdline_user_args()[0], FileAccess.WRITE)
	f.store_string("\n".join(lines) + "\n")
	f.close()
	quit()


func _json(path: String) -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string(path))


func _cfg(difficulty: String, map: String) -> Dictionary:
	return MapCatalog.arena_cfg(Difficulty.apply(waves, difficulty), maps, map)


func _ported() -> Dictionary:
	var out := enemies.duplicate(true)
	for id: String in (out["types"] as Dictionary).keys():
		if not PORTED.has(id):
			(out["types"] as Dictionary).erase(id)
	return out


func _affix_letter(a: String) -> String:
	return "n" if a == "instable" else a.left(1)


func _encode(queue: Array) -> String:
	var s := ""
	for e: Dictionary in queue:
		var c: String = LETTERS[e["type"]]
		if bool(e.get("elite", false)):
			s += c.to_upper() + "(" + _affix_letter(str(e["affix"]))
			var second := str(e.get("affix2", ""))
			s += (_affix_letter(second) if second != "" else "") + ")"
		else:
			s += c
	return s


func _compose() -> void:
	lines.append("\tstruct FCompose { const char* Difficulty; const char* Special; int Wave; int Heroes; int Seed; bool bAllTypes; bool bRift; const char* Queue; double WavesAfter; double SpawnsAfter; };")
	lines.append("\tinline const FCompose Compose[] = {")
	var ported := _ported()
	var cases: Array = []
	for w in [1, 2, 3, 4, 5, 6, 8, 12, 16, 20]:
		cases.append(["normal", "", w, 1, 100 + w, true, false])
		cases.append(["normal", "", w, 1, 100 + w, false, false])
	for w in [6, 13, 20]:
		cases.append(["difficile", "", w, 1, 200 + w, false, false])
		cases.append(["cauchemar", "", w, 1, 300 + w, false, false])
		cases.append(["normal", "", w, 2, 400 + w, false, false])
		cases.append(["normal", "", w, 4, 500 + w, false, false])
		cases.append(["normal", "", w, 3, 550 + w, true, false])
		cases.append(["normal", "", w, 1, 600 + w, false, true])
		for sp: String in ["horde", "feu_artifice", "garde", "chasse"]:
			cases.append(["normal", sp, w, 1, 700 + w, false, false])
			cases.append(["cauchemar", sp, w, 4, 800 + w, true, false])
	for c: Array in cases:
		var cfg := _cfg(c[0], "fonderie")
		if c[6]:
			cfg = Rift.wave_cfg(cfg, cfg["rift"])
		var a := GameRng.new(c[4])
		var b := GameRng.new(c[4] + 7)
		var q := Composer.compose(c[2], c[1], c[3], cfg, enemies if c[5] else ported, a, b)
		lines.append('\t\t{"%s", "%s", %d, %d, %d, %s, %s, "%s", %s, %s},' % [c[0], c[1], c[2], c[3], c[4], c[5], c[6], _encode(q), _d(a.float01()), _d(b.float01())])
	lines.append("\t};")


func _d(v: float) -> String:
	var s := String.num(v, 12)
	return s if s.contains(".") else s + ".0"


func _numbers() -> void:
	lines.append("\tstruct FNumbers { const char* Difficulty; const char* Map; int Wave; int Heroes; double Minutes; double Health; double Damage; double Elites; int MaxAlive; int MaxAliveHorde; double Xp; int GateCount; int RiftGateCount; };")
	lines.append("\tinline const FNumbers Numbers[] = {")
	for d: String in ["normal", "difficile", "cauchemar"]:
		for w in [1, 5, 6, 7, 8, 12, 20]:
			for h in [1, 2, 4]:
				var map := "radome" if h == 2 else "fonderie"
				var cfg := _cfg(d, map)
				var m := float(w) * 1.35
				lines.append('\t\t{"%s", "%s", %d, %d, %s, %s, %s, %s, %d, %d, %s, %d, %d},' % [d, map, w, h, _d(m),
					_d(Composer.health_multiplier(w, cfg, h)), _d(Composer.damage_multiplier(w, cfg)), _d(Composer.elite_expectation(w, h, cfg)),
					Schedule.max_alive(m, h, 1.0, cfg), Schedule.max_alive(m, h, 1.5, cfg), _d(Schedule.xp_scale(1.5, h, cfg)),
					Gates.count(w, h, cfg), Gates.count(w, h, cfg, true)])
	lines.append("\t};")


func _specials() -> void:
	lines.append("\t/** Vagues 1 à 20, boss après les vagues 8 et 16 ; tous les types. « - » : vague normale, sinon l'initiale. */")
	lines.append("\tstruct FSpecials { int Seed; const char* Letters; };")
	lines.append("\tinline const FSpecials Specials[] = {")
	var cfg := _cfg("normal", "fonderie")
	for s in 24:
		var rng := GameRng.new(s)
		var state := Schedule.new_special_state()
		var out := ""
		for w in range(1, 21):
			var id := Schedule.pick_special(w, state, w == 9 or w == 17, cfg, rng)
			out += "-" if id == "" else id.left(1)
		lines.append('\t\t{%d, "%s"},' % [s, out])
	lines.append("\t};")


func _ids(a: Array) -> String:
	return ",".join(a.map(func(i: int) -> String: return str(i)))


func _gates() -> void:
	lines.append("\t/** Portes tirées vague après vague (héros en (3 ; -14)), puis complétées à 4 portes ; écart le plus large (°). */")
	lines.append("\tstruct FGates { const char* Map; int Seed; int Count; const char* Ids; const char* More; double Gap; };")
	lines.append("\tinline const FGates Gates[] = {")
	var heroes := [Vector3(3.0, 0.0, -14.0)]
	for map: String in ["fonderie", "radome"]:
		var cfg := _cfg("normal", map)
		var pts := Gates.points(cfg)
		var usable := func(p: Vector3) -> bool: return Gates.clear_of_heroes(p, heroes, cfg)
		for s in 8:
			var rng := GameRng.new(40 + s)
			var previous: Array = []
			for w in 6:
				var n: int = [3, 3, 4, 2, 1, 3][w]
				var ids := Gates.pick(pts, n, previous, cfg, rng, usable)
				var more := Gates.pick_more(pts, ids, 4, previous, cfg, rng, usable)
				lines.append('\t\t{"%s", %d, %d, "%s", "%s", %s},' % [map, 40 + s, n, _ids(ids), _ids(more), _d(Gates.widest_gap_deg(pts, ids))])
				previous = ids
	lines.append("\t};")


## Sol des essais : un bloc de 8 m de côté au centre et un pilier en (12 ; 5) sont occupés.
func _free(p: Vector3) -> bool:
	return maxf(absf(p.x), absf(p.z)) > 4.0 and Vector2(p.x - 12.0, p.z - 5.0).length() > 2.0


func _places() -> void:
	lines.append("\t/** Enchaînement dans un même flux : anneau, membre du groupe, porte (bGate : un essai valable), renfort écarté, ramené dans l'arène. */")
	lines.append("\tstruct FPlaces { const char* Map; int Seed; double V[11]; };")
	lines.append("\tinline const FPlaces Places[] = {")
	for map: String in ["fonderie", "radome"]:
		var cfg := _cfg("normal", map)
		var pts := Gates.points(cfg)
		for s in 25:
			var rng := GameRng.new(900 + s)
			var h := Vector3(rng.range_f(-20.0, 20.0), 0.0, rng.range_f(-20.0, 20.0))
			var h2 := Vector3(rng.range_f(-20.0, 20.0), 0.0, rng.range_f(-20.0, 20.0))
			var heroes := [h, h2]
			var hazards := [Vector3(rng.range_f(-15.0, 15.0), 0.0, rng.range_f(-15.0, 15.0))]
			var ring := Placer.pick(h, heroes, hazards, cfg, rng, _free)
			var member := Placer.group_member(ring, heroes, hazards, cfg, rng, _free)
			var gate := Gates.spawn_at(pts[s % pts.size()], heroes, hazards, cfg, rng, _free)
			var ok := gate != Vector3.INF
			var away := Placer.keep_away(h + Vector3(1.0, 0.0, 0.5), heroes, 4.0, cfg)
			var inside := Placer.clamp_to_arena(h * 2.0, cfg)
			var v: Array = [ring.x, ring.z, member.x, member.z, 1.0 if ok else 0.0, gate.x if ok else 0.0, gate.z if ok else 0.0, away.x, away.z, inside.x, inside.z]
			lines.append('\t\t{"%s", %d, {%s}},' % [map, 900 + s, ", ".join(v.map(_d))])
	lines.append("\t};")


func _portals() -> void:
	lines.append("\t/** Trois vagues de 30 s de portails tournants, un groupe toutes les 0,7 s au plus : portails des sorties. */")
	lines.append("\tstruct FPortals { int Seed; int Wave; bool bEndless; const char* Exits; };")
	lines.append("\tinline const FPortals Portals[] = {")
	var cfg := _cfg("normal", "proto_portails")
	var interval := float(cfg["group_interval"])
	for endless: bool in [false, true]:
		for s in 4:
			for first in [1, 8, 20]:
				var rot := Rotating.new(cfg, endless)
				var rng := GameRng.new(60 + s)
				var exits: Array = []
				for w in 3:
					var heroes := [Vector3(18.0 - 12.0 * w, 0.0, 4.0 * w)]
					rot.begin_wave(heroes, rng, Callable(), first + w)
					var timer := 0.0
					for i in 1800:
						rot.tick(STEP, heroes, rng)
						timer -= STEP
						if timer <= 0.0:
							var g := rot.ready_gate(heroes)
							if g >= 0:
								exits.append(g)
								rot.note_group(g)
								timer = interval
					rot.stop()
				lines.append('\t\t{%d, %d, %s, "%s"},' % [60 + s, first, endless, _ids(exits)])
	lines.append("\t};")


func _affixes() -> void:
	lines.append("\t/** Affixe tiré quand les vagues n'en donnent pas (graines 0 à 11). */")
	var known: Dictionary = enemies["elite"]["affixes"]
	var out := ""
	for s in 12:
		out += _affix_letter(Elite.ensure_affix(true, "", known, GameRng.new(s)))
	lines.append('\tinline const char* const DrawnAffixes = "%s";' % out)
