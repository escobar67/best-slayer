extends SceneTree
## Références Godot du déroulé PvP pour les tests Unreal : cerveau des bots (pvp_bot_brain.gd), aspect du Fanal
## (fanal_look.gd) et compteurs de partie (pvp_match_state.gd), sur les vrais JSON et des entrées tirées d'une graine
## fixe. Écrit BSPvpGodotGoldenIa.h ; le test BestSlayer.PvP.GodotGoldenIa refait chaque cas en C++.
##   godot --headless --path . -s unreal/tools/pvp_golden_ia.gd

const Brain := preload("res://src/gameplay/pvp/pvp_bot_brain.gd")
const Look := preload("res://src/gameplay/pvp/fanal_look.gd")
const State := preload("res://src/gameplay/pvp/pvp_match_state.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const OUT := "res://unreal/BestSlayer/Source/BestSlayer/Private/PvP/Tests/BSPvpGodotGoldenIa.h"
const GOALS: Array[String] = ["defend", "invade", "boss", "retreat"]
const TYPES: Array[String] = ["faucheur", "tireur", "tank", "petard", "hero"]
const KINDS: Array[String] = ["pack", "barrage", "petards", "wall", "champion", "gift", "curse_fog", "curse_heavy", "miniboss"]
const REASONS: Array[String] = ["", "locked", "cap", "full", "funds"]

var _rows: PackedStringArray = []
var _rng := RandomNumberGenerator.new()


func _init() -> void:
	_rng.seed = 20261222
	var pvp: Dictionary = _json("res://assets/data/pvp.json")
	var arena: Dictionary = _json("res://assets/data/arena_debordement.json")
	var waves: Dictionary = _json("res://assets/data/arena_waves.json")
	var deb: Dictionary = pvp["modes"]["debordement"]
	var layout: Dictionary = arena["layout"]
	_brain(deb["bots"], layout)
	_paths(deb["bots"], arena)
	_fanal(deb.get("fanal_look", {}))
	_state(deb, waves)
	var f := FileAccess.open(OUT, FileAccess.WRITE)
	f.store_string("// Généré par unreal/tools/pvp_golden_ia.gd (règles Godot sur les JSON du jeu) : ne pas modifier.\n")
	f.store_string("#pragma once\n\nnamespace BSPvpGodotGoldenIa\n{\n")
	f.store_string("\tstruct FCase { const char* Fn; double In[40]; int NOut; double Out[8]; };\n\tinline const FCase Cases[] = {\n")
	for r in _rows:
		f.store_string("\t\t" + r + ",\n")
	f.store_string("\t};\n\tconstexpr int Count = %d;\n}\n" % _rows.size())
	f.close()
	print("pvp_golden_ia : %d cas" % _rows.size())
	quit(0)


func _json(path: String) -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string(path))


func _n(v: float) -> String:
	if is_inf(v):
		return "1.0e9" if v > 0.0 else "-1.0e9"
	var t := ("%.7f" % v).rstrip("0")
	return t + "0" if t.ends_with(".") else t


func _add(fn: String, inp: Array, out: Array) -> void:
	var a: PackedStringArray = []
	for x: Variant in inp:
		a.append(_n(float(x)))
	var b: PackedStringArray = []
	for x: Variant in out:
		b.append(_n(float(x)))
	_rows.append("{\"%s\", {%s}, %d, {%s}}" % [fn, ", ".join(a), out.size(), ", ".join(b)])


func _f(a: float, b: float) -> float:
	return snappedf(_rng.randf_range(a, b), 0.01)


func _b(p := 0.5) -> bool:
	return _rng.randf() < p


func _pt(r := 36.0) -> Vector3:
	return Vector3(_f(-r, r), 0.0, _f(-r, r))


func _brain(cfg: Dictionary, layout: Dictionary) -> void:
	for i in 160:
		var c := {"hp_ratio": _f(0.0, 1.0), "in_home": _b(), "home_dist": _f(0.0, 60.0), "pressure": _f(0.0, 1.2),
			"breach_open": _b(0.7), "breach_left_s": _f(0.0, 45.0), "boss_active": _b(0.4), "anchor": _b(0.3),
			"ally_home": _b(), "solo": _b(0.4), "escort_boss": _b(0.3), "enemy_hp_ratio": _f(0.0, 1.0),
			"prev_goal": GOALS[_rng.randi() % 4]}
		var u: Dictionary = Brain.utilities(c, cfg)
		_add("Decide", [c["hp_ratio"], int(c["in_home"]), c["home_dist"], c["pressure"], int(c["breach_open"]),
			c["breach_left_s"], int(c["boss_active"]), int(c["anchor"]), int(c["ally_home"]), int(c["solo"]),
			int(c["escort_boss"]), c["enemy_hp_ratio"], GOALS.find(c["prev_goal"])],
			[GOALS.find(Brain.decide(c, cfg)), u["defend"], u["invade"], u["boss"], u["retreat"]])
	for i in 80:
		var list: Array = []
		var inp: Array = []
		var team := _rng.randi() % 2
		var me := _pt()
		var prev := _rng.randi_range(-1, 5)
		var ally := _rng.randi_range(-1, 5)
		inp.append_array([team, me.x, me.z, prev, ally])
		for k in 6:
			var p := _pt()
			var ty := _rng.randi() % 5
			var w: float = [1.0, 2.0, 4.0][_rng.randi() % 3]
			list.append({"id": k, "pos": p, "type": TYPES[ty], "weight": w})
			inp.append_array([p.x, p.z, ty, w])
		_add("Pick", inp, [Brain.pick_monster(list, Rules.fanal_pos(Rules.TEAMS[team], layout), me, prev, cfg, ally)])
	for i in 200:
		var menu: Array = []
		var s := {"rancune": _f(0.0, 140.0), "enemy_pressure": _f(0.0, 1.2), "duel": _b(0.3), "heavy_used": _b(0.3),
			"send_index": _rng.randi() % 14, "now": 500.0, "last_send": 500.0 - _f(0.0, 60.0)}
		var inp: Array = [s["rancune"], s["enemy_pressure"], int(s["duel"]), int(s["heavy_used"]), s["send_index"], s["now"], s["last_send"]]
		for k in KINDS.size():
			var price := _f(4.0, 90.0)
			var ok := _b(0.6)
			var funds := not ok and _b(0.7)
			menu.append({"kind": KINDS[k], "price": price, "ok": ok, "reason": "" if ok else ("funds" if funds else "locked")})
			inp.append_array([price, int(ok), int(funds)])
		s["menu"] = menu
		_add("PlanSend", inp, [KINDS.find(Brain.plan_send(s, cfg))])


func _paths(cfg: Dictionary, arena: Dictionary) -> void:
	var obs: Array = Brain.obstacles(arena)
	for i in 240:
		var a := _pt(38.0) if i % 3 else _pt(12.0)
		var b := _pt(38.0) if i % 4 else _pt(8.0)
		var w: Vector3 = Brain.next_waypoint(a, b, arena["layout"], cfg)
		var d: Vector2 = Brain.steer(a, w, obs, float((cfg.get("move", {}) as Dictionary).get("avoid_margin", 1.0)))
		_add("Path", [a.x, a.z, b.x, b.z], [w.x, w.z, d.x, d.y, Brain.yaw_to(a, b)])


func _fanal(c: Dictionary) -> void:
	for i in 60:
		var p := _f(0.0, 1.3)
		var cur := _rng.randi_range(0, 10)
		var h := _f(0.0, 1.0)
		var notch: int = Look.notch_for(p, cur, c)
		var y: float = Look.notch_height(notch, c)
		_add("Rift", [p, cur], [notch, y, Look.gauge_lit(y, c), Look.faille_energy(p, c)])
		_add("Tower", [h], [Look.flame_height(h, c), Look.flame_size(h, c), Look.gutter(h, c), Look.wear(h, c),
			Look.torn_panes(h, 16, c), Look.smoke_level(h, c), Look.silhouette_stage(h, c)])


## Une partie de 240 opérations : chaque ligne porte l'opération et l'état des compteurs juste après.
func _state(cfg: Dictionary, waves: Dictionary) -> void:
	var eco: Dictionary = cfg
	var m: RefCounted = State.new(eco, waves)
	var now := 0.0
	for i in 240:
		now += _f(0.5, 9.0)
		m.call("advance_clock", now)
		var op := _rng.randi() % 6
		var team := _rng.randi() % 2
		var t: String = Rules.TEAMS[team]
		var inp: Array = [op, team, now]
		var extra := 0.0
		match op:
			0, 1:
				var xp := _f(1.0, 8.0)
				var elite := _b(0.2)
				var age := _f(0.0, 30.0)
				inp.append_array([xp, int(elite), age])
				m.call("add_kill", t, xp, elite, age)
			2:
				var total := _f(5.0, 60.0)
				var age := _f(5.0, 80.0)
				inp.append_array([total, age])
				m.call("add_clean_wave", t, total, age)
			3:
				var k := _rng.randi() % KINDS.size()
				var w := _rng.randi_range(1, 14)
				var room := _rng.randi_range(-1, 20)
				inp.append_array([k, w, room])
				var r: Dictionary = m.call("try_send", t, KINDS[k], now, w, room)
				extra = float(r["price"]) if r["ok"] else -float(REASONS.find(r["reason"]))
			4:
				var share := _f(1.0, 12.0)
				var tier := _rng.randi() % 3
				inp.append_array([share, tier])
				m.call("on_sent_killed", t, share, tier)
			5:
				var v: Array = [_f(10.0, 100.0), _f(10.0, 100.0), _f(1.0, 12.0), _f(1.0, 12.0)]
				inp.append_array(v)
				m.call("update_tiers", v[0], v[1], v[2], v[3])
		var ra: Dictionary = m.get("rancune")
		var sa: Dictionary = m.get("sent_alive")
		var ti: Dictionary = m.get("tier")
		_add("State", inp, [ra["rouge"], ra["bleu"], sa["rouge"], sa["bleu"], ti["rouge"], ti["bleu"], extra])
