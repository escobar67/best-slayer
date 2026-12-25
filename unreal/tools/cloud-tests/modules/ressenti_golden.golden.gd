extends Node
## Écrit les valeurs de référence du VRAI jeu Godot pour le ressenti des coups et les règles de partie
## (Private/Tests/Golden/BSRessentiGolden.h) : hitstop_model, shake_model, camera_kick_model, readability_model,
## haptics_model (feedback.json), match_server et match_math (délais de réapparition, rage, série, point sûr ;
## arena_waves.json), revive_rules, xp_math (progression.json), enemy_rules (enemies.json > ai > wall_slam) et les
## courbes d'entrance_rules.
## Lancer depuis la racine du dépôt :
##   godot --headless --path . unreal/tools/cloud-tests/modules/ressenti_golden.tscn -- <fichier de sortie>
##
## Repère : un point Godot (x, y, z) devient (X = −z, Y = x, Z = y) côté Unreal ; les positions des héros pour l'XP
## sont en centimètres côté Unreal (× 100).

const HitstopModel := preload("res://src/core/feedback/hitstop_model.gd")
const ShakeModel := preload("res://src/core/feedback/shake_model.gd")
const CameraKickModel := preload("res://src/core/feedback/camera_kick_model.gd")
const ReadabilityModel := preload("res://src/core/feedback/readability_model.gd")
const HapticsModel := preload("res://src/core/feedback/haptics_model.gd")
const MatchMath := preload("res://src/gameplay/match/match_math.gd")
const ReviveRules := preload("res://src/gameplay/match/revive_rules.gd")
const XpMath := preload("res://src/gameplay/progression/xp_math.gd")
const EnemyRules := preload("res://src/gameplay/enemies/enemy_rules.gd")
const EntranceRules := preload("res://src/gameplay/player/entrance_rules.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")

var lines: PackedStringArray = []
var _scalars: PackedStringArray = []
var _steps: PackedStringArray = []


func _ready() -> void:
	var out := "unreal/BestSlayer/Source/BestSlayer/Private/Tests/Golden/BSRessentiGolden.h"
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		out = args[0]
	lines.append("#pragma once")
	lines.append("")
	lines.append("// Généré par unreal/tools/cloud-tests/modules/ressenti_golden.golden.gd avec Godot %s : ne pas modifier à la main." % Engine.get_version_info()["string"])
	lines.append("// Coordonnées déjà passées dans le repère Unreal (X = −z, Y = x, Z = y de Godot).")
	lines.append("")
	lines.append("namespace BSRessentiGolden")
	lines.append("{")
	lines.append("/** Fonction pure : Fn(In) = Out. S : texte d'appoint (difficulté, mode, scène, courbe). */")
	lines.append("struct FScalar { const char* Fn; const char* S; double In[10]; int NOut; double Out[4]; };")
	lines.append("/** Pas d'un modèle à état, rejoué dans l'ordre ; Op « new » recrée le modèle. */")
	lines.append("struct FStep { const char* Model; const char* Op; double In[8]; int NOut; double Out[4]; };")
	lines.append("")
	_hitstop()
	_shake()
	_kick()
	_readability()
	_haptics()
	_revive_steps()
	_match()
	_xp()
	_enemies()
	_curves()
	lines.append("inline const FScalar Scalars[] = {")
	lines.append_array(_scalars)
	lines.append("};")
	lines.append("")
	lines.append("inline const FStep Steps[] = {")
	lines.append_array(_steps)
	lines.append("};")
	lines.append("}")
	var f := FileAccess.open(out, FileAccess.WRITE)
	f.store_string("\n".join(lines) + "\n")
	f.close()
	print("BSRessentiGolden écrit : ", out)
	get_tree().quit(0)


func _json(path: String) -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string(path))


static func _n(v: float) -> String:
	if is_inf(v):
		return "1e300" if v > 0.0 else "-1e300"
	var s := "%.10f" % v
	if s.find(".") >= 0:
		s = s.rstrip("0").rstrip(".")
	if s == "-0":
		s = "0"
	return s


static func _q(s: String) -> String:
	return "\"" + s.replace("\\", "\\\\").replace("\"", "\\\"") + "\""


static func _list(xs: Array, size: int) -> String:
	var o := PackedStringArray()
	for x in xs:
		o.append(_n(float(x)))
	while o.size() < size:
		o.append("0")
	return ", ".join(o)


func _s(fn: String, ins: Array, outs: Array, s := "") -> void:
	_scalars.append("\t{%s, %s, {%s}, %d, {%s}}," % [_q(fn), _q(s), _list(ins, 10), outs.size(), _list(outs, 4)])


func _step(model: String, op: String, ins: Array, outs: Array) -> void:
	_steps.append("\t{%s, %s, {%s}, %d, {%s}}," % [_q(model), _q(op), _list(ins, 8), outs.size(), _list(outs, 4)])


## Godot (x, y, z) → Unreal [X, Y, Z]
static func _u(v: Vector3) -> Array:
	return [-v.z, v.x, v.y]


# --- Ressenti -------------------------------------------------------------------------------

func _hitstop() -> void:
	var fb := _json("res://assets/data/feedback.json")
	for budget in [int(fb.get("hitstop_budget_ms_per_s", 120)), 120]:
		var m: RefCounted = HitstopModel.new(budget, 1000)
		_step("hitstop", "new", [budget, 1000], [])
		# Coups rapprochés, prolongation, budget épuisé, fenêtre glissante qui se libère
		for r in [[0, 40], [10, 40], [20, 90], [50, 30], [60, 80], [200, 60], [260, 60], [400, 0], [999, 50], [1001, 50],
				[1030, 120], [1200, 200], [2500, 45], [2520, 70], [2600, -5]]:
			var now: int = r[0]
			var got: int = m.request(now, r[1])
			_step("hitstop", "req", [now, r[1]], [got, m.end_ms, m.used_in_window(now), 1 if m.is_frozen(now + 5) else 0])
		m.reset()
		_step("hitstop", "reset", [], [])
		var got2: int = m.request(3000, 50)
		_step("hitstop", "req", [3000, 50], [got2, m.end_ms, m.used_in_window(3000), 1 if m.is_frozen(3005) else 0])


func _shake() -> void:
	var fb := _json("res://assets/data/feedback.json")
	var off := float(fb.get("shake_max_offset", 0.35))
	var roll := float(fb.get("shake_max_roll_deg", 2.0))
	var decay := float(fb.get("shake_decay_per_s", 2.5))
	var m: RefCounted = ShakeModel.new(off, roll, decay)
	_step("shake", "new", [off, roll, decay], [])
	var shake: Dictionary = fb.get("shake", {})
	var t := 0.0
	for kind in ["hit", "crit", "finisher", "hurt", "ultimate", "save"]:
		m.add(float(shake.get(kind, 0.3)))
		_step("shake", "add", [float(shake.get(kind, 0.3))], [m.trauma])
		for setting in [1.0, 0.5, 0.0, 1.5]:
			var o: Vector3 = m.offset(t, setting)
			_step("shake", "off", [t, setting], [o.x, o.y, o.z, m.trauma])
		m.step(0.05)
		t += 0.05
		_step("shake", "step", [0.05], [m.trauma])
		var o2: Vector3 = m.offset(t + 0.013, 1.0)
		_step("shake", "off", [t + 0.013, 1.0], [o2.x, o2.y, o2.z, m.trauma])
	for i in 10:
		m.step(0.1)
		t += 0.1
		var o3: Vector3 = m.offset(t, 0.8)
		_step("shake", "step", [0.1], [m.trauma])
		_step("shake", "off", [t, 0.8], [o3.x, o3.y, o3.z, m.trauma])
	for x in [0.0, 0.37, 1.2, 5.5, 13.0]:
		for ph in [0.0, 7.3, 13.1]:
			_s("shake_noise", [x, ph], [ShakeModel._noise(x, ph)])


func _kick() -> void:
	var fb := _json("res://assets/data/feedback.json")
	var kc: Dictionary = (fb.get("shake", {}) as Dictionary).get("kick", {})
	var rise := float(kc.get("in_s", 0.03))
	var fall := float(kc.get("out_s", 0.12))
	for pair in [[rise, fall], [0.0, 0.2], [0.05, 0.0]]:
		var k: RefCounted = CameraKickModel.new(pair[0], pair[1])
		_step("kick", "new", pair, [])
		for tt in [-0.01, 0.0, 0.01, 0.03, 0.05, 0.1, 0.15, 0.2, 0.3]:
			_step("kick", "env", [tt], [k.envelope(tt)])
		var light := float(kc.get("light_m", 0.03))
		var crit := float(kc.get("crit_m", 0.06))
		var fin := float(kc.get("finisher_m", 0.09))
		for r in [[1.0, light, 1.0, 0.0], [1.02, crit, -1.0, -0.5], [1.031, light, 0.0, 1.0], [1.2, fin, 0.6, -0.3],
				[1.21, 0.0, 1.0, 0.0], [1.22, light, 0.0, 0.0], [1.5, crit, 0.0, -1.0]]:
			k.kick(r[0], r[1], Vector2(r[2], r[3]))
			_step("kick", "kick", r, [])
			for dt in [0.0, 0.015, 0.03, 0.08, 0.2]:
				var o: Vector2 = k.offset(float(r[0]) + dt, 1.0)
				var o2: Vector2 = k.offset(float(r[0]) + dt, 0.5)
				_step("kick", "off", [float(r[0]) + dt, 1.0], [o.x, o.y, 1 if k.active(float(r[0]) + dt) else 0])
				_step("kick", "off", [float(r[0]) + dt, 0.5], [o2.x, o2.y, 1 if k.active(float(r[0]) + dt) else 0])


func _readability() -> void:
	var fb := _json("res://assets/data/feedback.json")
	var m: RefCounted = ReadabilityModel.new(fb.get("readability", {}))
	_step("read", "new", [], [])
	var now := 0.0
	# Montée de charge par vagues d'effets, puis retombée (hystérésis)
	for i in 170:
		var p: int = [2, 3, 4, 3, 2, 4, 1][i % 7]
		var life := 0.6 if i < 40 else 1.5
		var s: float = m.register(p, now, life)
		_step("read", "reg", [p, now, life], [s, m.level, m.load_at(now)])
		# Pas qui ne tombe jamais pile sur la fin d'un effet (0,6 s) : une égalité exacte se joue au dernier bit
		# (durée en float côté Unreal, en double côté Godot) et ne dit rien du jeu
		now += 0.0113
	for dt in [0.1, 0.2, 0.3, 0.45, 0.6, 0.8, 1.0, 1.2, 1.35, 1.6]:
		var lv: int = m.update(now + dt)
		_step("read", "upd", [now + dt], [lv, m.load_at(now + dt)])
		for p2 in [1, 2, 3, 4]:
			_step("read", "scale", [p2], [m.scale_for(p2)])
	var s2: float = m.register(4, now + 2.0, -1.0)
	_step("read", "reg", [4, now + 2.0, -1.0], [s2, m.level, m.load_at(now + 2.0)])


func _haptics() -> void:
	var fb := _json("res://assets/data/feedback.json")
	var cfg: Dictionary = fb.get("haptics", {})
	for tr in [0.0, 0.1, 0.12, 0.25, 0.35, 0.4, 0.55, 0.7, 1.0, 1.4]:
		for sc in [1.0, 0.5, 0.0]:
			var p: Dictionary = HapticsModel.pulse(tr, sc, cfg)
			_s("haptic_pulse", [tr, sc], [float(p.get("weak", 0.0)), float(p.get("strong", 0.0)), float(p.get("duration_s", 0.0))])
	var m: RefCounted = HapticsModel.new(cfg)
	_step("haptic", "new", [], [])
	for r in [[0.0, 0.25, 1.0], [0.01, 0.25, 1.0], [0.02, 0.55, 1.0], [0.05, 0.3, 1.0], [0.1, 0.85, 0.7], [0.12, 0.85, 0.7],
			[0.5, 0.05, 1.0], [0.6, 0.4, 1.0], [0.61, 0.7, 0.0], [0.62, 1.0, 1.0], [1.5, 0.2, 1.0]]:
		var p2: Dictionary = m.request(r[0], r[1], r[2])
		_step("haptic", "req", r, [float(p2.get("weak", 0.0)), float(p2.get("strong", 0.0)), float(p2.get("duration_s", 0.0))])
	m.reset()
	_step("haptic", "reset", [], [])
	var p3: Dictionary = m.request(2.0, 0.3, 1.0)
	_step("haptic", "req", [2.0, 0.3, 1.0], [float(p3.get("weak", 0.0)), float(p3.get("strong", 0.0)), float(p3.get("duration_s", 0.0))])


# --- Partie ---------------------------------------------------------------------------------

func _revive_steps() -> void:
	var waves := _json("res://assets/data/arena_waves.json")
	var rcfg: Dictionary = ReviveRules.config(waves)
	for r in [0, 1, 2, 3, 6]:
		_s("revive_duration", [r], [ReviveRules.duration_seconds(rcfg, r)])
	for sec in [0.0, 0.5, 1.5, 3.0, 4.501, 6.0, -1.0]:
		_s("revive_ticks", [sec], [ReviveRules.to_ticks(sec)])
	var pause := ReviveRules.to_ticks(float(rcfg["hit_pause"]))
	var st: Dictionary = ReviveRules.new_state(12)
	_step("revive", "new", [12], [])
	# Masque des emplacements 1 à 4 dans le rayon, coups par emplacement, verrou
	var script := [[0b0010, [0, 0, 0, 0], false], [0b0010, [0, 0, 0, 0], false], [0b0110, [0, 0, 0, 0], false],
		[0b0110, [0, 1, 0, 0], false], [0b0110, [0, 0, 0, 0], false], [0b0100, [0, 0, 0, 0], false],
		[0b0101, [0, 0, 2, 0], false], [0b0101, [0, 0, 0, 0], true], [0b0101, [0, 0, 0, 0], true], [0b0000, [0, 0, 0, 0], false],
		[0b1000, [0, 0, 0, 0], false]]
	for i in 14:
		script.append([0b1000, [0, 0, 0, 0], false])
	for s in script:
		var mask: int = s[0]
		var in_radius: Array = []
		var hits := {}
		for slot in range(1, 5):
			if mask & (1 << (slot - 1)):
				in_radius.append(slot)
			hits[slot] = s[1][slot - 1]
		st = ReviveRules.step(st, in_radius, hits, pause, s[2])
		_step("revive", "step", [mask, s[1][0], s[1][1], s[1][2], s[1][3], pause, 1 if s[2] else 0],
			[st["progress"], st["pause"], st["rescuer"], 1 if st["done"] else 0])
		_step("revive", "ratio", [], [ReviveRules.ratio(st)])


func _match() -> void:
	var waves := _json("res://assets/data/arena_waves.json")
	var ms: Node = MatchServerScript.new()
	for diff in (waves.get("difficulties", {}) as Dictionary).keys():
		if str(diff).begins_with("_"):
			continue
		var cfg := waves.duplicate(true)
		cfg["difficulty"] = diff
		ms.cfg = cfg
		for team in ["solo", "coop"]:
			ms.team_mode = team
			for minutes in [0.0, 1.0, 7.5, 20.0, 31.0, 45.0]:
				ms.tick = int(round(minutes * 60.0 * 60.0))
				ms.break_bonus_ticks = 0
				_s("respawn_seconds", [minutes], [ms.respawn_seconds(null)], "%s|%s" % [diff, team])
	for mode in (waves.get("modes", {}) as Dictionary).keys():
		if str(mode).begins_with("_"):
			continue
		ms.mode_cfg = (waves["modes"] as Dictionary)[mode]
		for clock in [0.0, 600.0, 1799.0, 1800.0, 1830.0, 2100.0, 2400.0, 3600.0, 9000.0]:
			ms.tick = int(round(clock * 60.0))
			_s("enrage", [clock], [ms.enrage_mult()], str(mode))
	ms.free()
	for c in [[0, 0.0, 1.0], [1, 0.0, 3.9], [1, 0.0, 4.0], [1, 0.0, 4.01], [5, 10.0, 13.5], [9, 10.0, 15.0], [0, 5.0, 5.0]]:
		_s("next_streak", c, [MatchMath.next_streak(c[0], c[1], c[2])])
		_s("streak_expired", [c[1], c[2]], [1 if MatchMath.streak_expired(c[1], c[2]) else 0])
	for st in [0, 1, 9, 10, 19, 25, 99, 100, 140]:
		_s("streak_bonus", [st], [MatchMath.streak_damage_bonus(st)])
	for r in [[5, false], [5, true], [0, false], [1, false]]:
		_s("advance_respawn", [r[0], 1 if r[1] else 0], [MatchMath.advance_respawn(r[0], r[1])])
	# Point sûr : scènes codées « candidats|ennemis|dangers|alliés », points « x,z » séparés par « ; » (repère Unreal)
	var grid: Array = []
	for gx in [-12.0, -6.0, 0.0, 6.0, 12.0]:
		for gz in [-12.0, -6.0, 0.0, 6.0, 12.0]:
			grid.append(Vector3(gx, 0.0, gz))
	var scenes := [
		[[], [], []],
		[[Vector3(0, 0, 0)], [], []],
		[[Vector3(0, 0, 0), Vector3(12, 0, 12)], [Vector3(-6, 0, -6)], []],
		[[Vector3(3, 0, 3)], [], [Vector3(-12, 0, 12)]],
		[[Vector3(0, 0, 0), Vector3(-12, 0, 0), Vector3(12, 0, 0), Vector3(0, 0, -12), Vector3(0, 0, 12)], [], []],
		[[Vector3(-12, 0, -12), Vector3(12, 0, 12), Vector3(-12, 0, 12), Vector3(12, 0, -12), Vector3(0, 0, 0)], [], [Vector3(6, 0, 6)]],
		[[Vector3(6, 0, 0), Vector3(-6, 0, 0)], [Vector3(0, 0, 6), Vector3(0, 0, -6)], [Vector3(12, 0, 12), Vector3(-12, 0, -12)]],
	]
	for sc in scenes:
		var cands: Array = []
		for i in grid.size():
			cands.append({"index": i, "pos": grid[i]})
		var best := MatchMath.choose_safe_point(cands, sc[0], sc[1], sc[2], Vector3.ZERO)
		_s("safe_point", [], [best], "%s|%s|%s|%s" % [_pts(grid), _pts(sc[0]), _pts(sc[1]), _pts(sc[2])])


static func _pts(ps: Array) -> String:
	var o := PackedStringArray()
	for p: Vector3 in ps:
		var u := _u(p)
		o.append("%s,%s" % [_n(u[0]), _n(u[1])])
	return ";".join(o)


func _xp() -> void:
	var prog := _json("res://assets/data/progression.json")
	for l in range(1, 32):
		_s("xp_cost", [l], [XpMath.cost(l, prog)])
		_s("xp_cumulative", [l], [XpMath.cumulative(l, prog)])
	for m in [0.0, 4.9, 5.0, 9.99, 10.0, 15.0, 20.0, 30.0, 60.0]:
		_s("xp_tier", [m], [XpMath.value_tier(m, prog)])
	for a in [[1, 0, 3], [1, 0, 4], [1, 3, 40], [4, 2, 9], [9, 0, 500], [29, 0, 9999], [30, 0, 50], [12, 7, 0]]:
		var r: Dictionary = XpMath.add_xp(a[0], a[1], a[2], prog)
		_s("xp_add", a, [r["level"], r["xp"], r["levels_gained"]])
	var dist := float(prog.get("xp_share_distance", 15.0))
	var spots := [Vector3(0, 0, 0), Vector3(10, 2, 0), Vector3(0, 0, -16), Vector3(-9, 0, 12), Vector3(14.9, 0, 0.5)]
	for alive_mask in [0b11111, 0b11011, 0b00001]:
		var alive: Array = []
		for i in spots.size():
			alive.append((alive_mask >> i) & 1 == 1)
		for picker in [0, 1, 3]:
			if not alive[picker]:
				continue
			var got: Array = XpMath.share_recipients(picker, spots, alive, dist)
			var mask := 0
			for g in got:
				mask |= 1 << int(g)
			_s("xp_share", [picker, alive_mask], [mask], _pts_cm(spots))


static func _pts_cm(ps: Array) -> String:
	var o := PackedStringArray()
	for p: Vector3 in ps:
		var u := _u(p)
		o.append("%s,%s" % [_n(u[0] * 100.0), _n(u[1] * 100.0)])
	return ";".join(o)


func _enemies() -> void:
	var en := _json("res://assets/data/enemies.json")
	var slam: Dictionary = (en.get("ai", {}) as Dictionary).get("wall_slam", {})
	# Avant à 42° de l'axe : aucun cas ne tombe pile sur le demi-angle (égalité jouée au dernier bit)
	for f in [Vector3(0, 0, -1), Vector3(0.9, 0, 1)]:
		for t in [Vector3(0, 0, -5), Vector3(3, 0, -5), Vector3(5, 0, 0), Vector3(0, 0, 5), Vector3(0, 4, -0.01), Vector3(0.01, 0, 0.01)]:
			for flags in [[false, false], [true, false], [false, true]]:
				for half in [45.0, 70.0]:
					var uf := _u(f)
					var ut := _u(t)
					_s("shield", [uf[0], uf[1], uf[2], ut[0], ut[1], ut[2], 1 if flags[0] else 0, 1 if flags[1] else 0, half, 0.6],
						[EnemyRules.shield_multiplier(f, t, flags[0], flags[1], half, 0.6)])
	for a in [[false, false], [true, false], [false, true], [true, true]]:
		_s("petard", [1 if a[0] else 0, 1 if a[1] else 0], [1 if EnemyRules.petard_explodes_on_death(a[0], a[1]) else 0])
	var hero_a := RefCounted.new()
	var hero_b := RefCounted.new()
	for c in [[true, true, true, 1.0, 2.0], [true, false, true, 1.0, 2.0], [true, false, true, 0.0, 2.0], [false, true, true, 1.5, 2.0],
			[false, true, false, 1.5, 2.0], [false, false, false, 0.0, 1.0], [true, false, false, 0.0, 1.0]]:
		var got: Object = EnemyRules.blast_credit(hero_a if c[0] else null, c[1], hero_b if c[2] else null, c[3], c[4], 1.5)
		var code := 0 if got == null else (1 if got == hero_a else 2)
		_s("blast_credit", [1 if c[0] else 0, 1 if c[1] else 0, 1 if c[2] else 0, c[3], c[4], 1.5], [code])
	for kb in [0.0, 9.0, 9.5, 14.0]:
		for hero in [true, false]:
			_s("wall_arms", [kb, 1 if hero else 0], [1 if EnemyRules.wall_slam_arms(slam, kb, hero) else 0])
	var max_ny := float(slam.get("max_normal_y", 0.5))
	for k in [Vector3(-8, 0, 0), Vector3(-8, 3, -2), Vector3(8, 0, 0), Vector3(0, -6, 0), Vector3(-2, 0, -2)]:
		for n in [Vector3(1, 0, 0), Vector3(0, 1, 0), Vector3(0.7, 0.6, 0), Vector3(1, 0.4, 1), Vector3(0, 0, 0)]:
			var uk := _u(k)
			var un := _u(n)
			_s("wall_impact", [uk[0], uk[1], uk[2], un[0], un[1], un[2], max_ny], [EnemyRules.wall_impact_speed(k, n, max_ny)])
	for sp in [0.0, 2.99, 3.0, 8.0]:
		for el in [false, true]:
			_s("wall_stun", [sp, 1 if el else 0], [EnemyRules.wall_slam_stun(slam, sp, el)])


func _curves() -> void:
	for name in ["linear", "in", "out", "inout", "snap", "inconnue"]:
		for u in [-0.5, 0.0, 0.1, 0.25, 0.5, 0.75, 0.9, 1.0, 1.3]:
			_s("curve", [u], [EntranceRules.curve(name, u)], name)
