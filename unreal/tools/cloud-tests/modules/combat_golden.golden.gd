extends Node
## Écrit les valeurs de référence du VRAI jeu Godot pour le combat, les héros, la visée, les événements et les boss
## adaptatifs (Private/Tests/Golden/BSCombatGolden.h) : combat_math, stat_formulas, ultimate_gauge (réglages de chaque
## héros), aim_rules, aim_assist_rules, event_rules (events.json, tirages par GameRng), boss_adaptive (bosses.json).
## Lancer depuis la racine du dépôt :
##   godot --headless --path . unreal/tools/cloud-tests/modules/combat_golden.tscn -- <fichier de sortie>
##
## Repère : un point Godot (x, y, z) devient (X = −z, Y = x, Z = y) côté Unreal ; lacet Unreal = − lacet Godot,
## en degrés (Godot : radians, lacet 0 = −Z, positif vers la gauche ; Unreal : lacet 0 = +X, positif vers la droite).

const CombatMath := preload("res://src/gameplay/combat/combat_math.gd")
const StatFormulas := preload("res://src/gameplay/stats/stat_formulas.gd")
const UltimateGauge := preload("res://src/gameplay/player/ultimate_gauge.gd")
const AimRules := preload("res://src/gameplay/player/aim_rules.gd")
const AimAssist := preload("res://src/gameplay/player/aim_assist_rules.gd")
const EventRules := preload("res://src/gameplay/events/event_rules.gd")
const BossAdaptive := preload("res://src/gameplay/bosses/boss_adaptive.gd")
const GameRng := preload("res://src/core/game_rng.gd")

const HEROES := ["fantassin", "severe", "demain_9", "breche"]

var lines: PackedStringArray = []
var _scalar_lines: PackedStringArray = []


func _ready() -> void:
	var out := "unreal/BestSlayer/Source/BestSlayer/Private/Tests/Golden/BSCombatGolden.h"
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		out = args[0]
	lines.append("#pragma once")
	lines.append("")
	lines.append("// Généré par unreal/tools/cloud-tests/modules/combat_golden.golden.gd avec Godot %s : ne pas modifier à la main." % Engine.get_version_info()["string"])
	lines.append("// Coordonnées déjà passées dans le repère Unreal (X = −z, Y = x, Z = y de Godot), angles en degrés côté Unreal.")
	lines.append("")
	lines.append("namespace BSCombatGolden")
	lines.append("{")
	lines.append("struct FScalar { const char* Fn; const char* S; double In[10]; int NOut; double Out[3]; };")
	lines.append("struct FGaugeStep { const char* Hero; const char* Op; const char* Arg; double Num; double Ret; double Charge; int bFull; };")
	lines.append("struct FHeroUltimate { const char* Hero; double ChargeMax; double Hit; double Kill; double Burst; double Interrupt; double Per5; const char* Tags; };")
	lines.append("struct FAdaptStep { const char* Op; int Slot; double X; double Y; const char* Habit; double Total; const char* Profile; };")
	lines.append("struct FEventDraw { unsigned long long Seed; int Wave; int bSolo; const char* Ids; };")
	lines.append("")
	_combat()
	_aim()
	_events_scalars()
	lines.append("inline const FScalar Scalars[] = {")
	lines.append_array(_scalar_lines)
	lines.append("};")
	lines.append("")
	_gauges()
	_adaptive()
	_event_draws()
	lines.append("}")
	var f := FileAccess.open(out, FileAccess.WRITE)
	f.store_string("\n".join(lines) + "\n")
	f.close()
	print("BSCombatGolden écrit : ", out)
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


## Godot (x, y, z) → Unreal [X, Y, Z]
static func _u(v: Vector3) -> Array:
	return [-v.z, v.x, v.y]


func _s(fn: String, ins: Array, outs: Array, s := "") -> void:
	var i := PackedStringArray()
	for x in ins:
		i.append(_n(float(x)))
	while i.size() < 10:
		i.append("0")
	var o := PackedStringArray()
	for x in outs:
		o.append(_n(float(x)))
	while o.size() < 3:
		o.append("0")
	_scalar_lines.append("\t{%s, %s, {%s}, %d, {%s}}," % [_q(fn), _q(s), ", ".join(i), outs.size(), ", ".join(o)])


func _combat() -> void:
	for base in [0.0, 1.0, 7.0, 12.5, 40.0]:
		for stat in [1.0, 1.35]:
			for crit in [false, true]:
				for res in [0.0, 0.25]:
					for armor in [0.0, 50.0, 400.0]:
						for phys in [false, true]:
							var ins := [base, stat, 1 if crit else 0, 1.8, res, armor, 1 if phys else 0]
							_s("resolve_damage", ins, [CombatMath.resolve_damage(base, stat, crit, 1.8, res, armor, phys)])
							_s("resolve_damage_exact", ins, [CombatMath.resolve_damage_exact(base, stat, crit, 1.8, res, armor, phys)])
	for c in [[1.0, 4.0, 3.0], [2.0, 4.0, 3.0], [4.0, 4.0, 3.0], [5.0, 4.0, 3.0], [8.0, 4.0, 3.0], [20.0, 4.0, 3.0], [8.0, 0.0, 3.0], [8.0, 4.0, 0.0]]:
		_s("chain_factor", c, [CombatMath.chain_factor(c[0], c[1], c[2])])
	for bt in [1, 3, 8, 14, 22]:
		for sp in [0.1, 0.3, 0.75, 1.0, 1.25, 2.0, 3.3]:
			_s("phase_ticks", [bt, sp], [CombatMath.phase_ticks(bt, sp)])
	for fin in [false, true]:
		for sp in [0.5, 1.0, 1.6]:
			var ph: Array[int] = CombatMath.attack_phases(fin, sp)
			_s("attack_phases", [1 if fin else 0, sp], [ph[0], ph[1], ph[2]])
	for kb in [0.0, 5.0, 10.0, 12.0, 20.0]:
		for rs in [-0.5, 0.0, 0.2, 0.5, 0.9]:
			_s("knockback_distance", [kb, rs], [CombatMath.knockback_distance(kb, rs)])
			for el in [false, true]:
				_s("interrupts", [kb, rs, 1 if el else 0], [1 if CombatMath.interrupts(kb, rs, el) else 0])
	for c in [[0, 10, 5], [20, 10, 5], [15, 10, 5], [0, 0, 0]]:
		_s("hitstop_end", c, [CombatMath.hitstop_end(c[0], c[1], c[2])])
	for a in [-10.0, 0.0, 25.0, 100.0, 150.0, 1000.0]:
		_s("armor_reduction", [a], [StatFormulas.armor_reduction(a)])
		_s("effective_health", [200.0, a], [StatFormulas.effective_health(200.0, a)])
	for c in [[10.0, 0.0, 2.0], [10.0, 0.25, 1.5], [33.0, 1.0, 2.2]]:
		_s("expected_damage", c, [StatFormulas.expected_damage(c[0], c[1], c[2])])
	for c in [[50.0, 100.0, 120.0], [90.0, 100.0, 80.0], [1.0, 100.0, 40.0], [0.5, 100.0, 100.0], [30.0, 100.0, 0.5]]:
		var r: Dictionary = StatFormulas.apply_max_health_change(c[0], c[1], c[2])
		_s("max_health_change", c, [r["current"], r["max"]])


func _aim() -> void:
	# aim_from : origine poitrine, points autour
	var origin := Vector3(0, 1.2, 0)
	for p in [Vector3(0, 1.2, -10), Vector3(5, 1.2, -5), Vector3(-3, 4, 2), Vector3(0, -2, 6), Vector3(0.5, 1.2, -0.5),
			Vector3(10, 0, 0), Vector3(0, 1.2, 0)]:
		for fb in [Vector3(0, 0, -1), Vector3(1, 0, 1).normalized()]:
			var a: Vector2 = AimRules.aim_from(origin, p, fb, 2.0)
			var uo := _u(origin)
			var up := _u(p)
			var uf := _u(fb)
			_s("aim_from", [uo[0], uo[1], uo[2], up[0], up[1], up[2], uf[0], uf[1], uf[2], 2.0], [-rad_to_deg(a.x), rad_to_deg(a.y)])
	for yp in [[0.0, 0.0], [45.0, 0.0], [-90.0, 10.0], [170.0, -30.0], [0.0, 80.0]]:
		var v := AimRules.vector(deg_to_rad(yp[0]), deg_to_rad(yp[1]))
		var uv := _u(v)
		_s("aim_vector", [-yp[0], yp[1]], [uv[0], uv[1], uv[2]])
	# Aide à la visée
	var cam := Vector3(0, 1.6, 4)
	var dir := Vector3(0, 0, -1)
	var pts := [Vector3(0, 1.0, -10), Vector3(1.5, 1.0, -12), Vector3(-0.4, 1.2, -6), Vector3(0, 1.0, -40), Vector3(8, 1, -2)]
	for set in [[0, 1], [1, 2], [0, 2, 3], [3, 4], [4], [1], [2, 1, 0]]:
		var chosen: Array = []
		var flat: Array = []
		for k in set:
			chosen.append(pts[k])
			flat.append_array(_u(pts[k]))
		var uc := _u(cam)
		var ud := _u(dir)
		var ins := [uc[0], uc[1], uc[2], ud[0], ud[1], ud[2], 6.0, 30.0]
		var idx: int = AimAssist.pick(cam, dir, chosen, 6.0, 30.0)
		# Indices des points dans S (« 0,1 »)
		var s := ",".join(PackedStringArray(set.map(func(x: int) -> String: return str(x))))
		_s("assist_pick", ins, [idx], s)
	for c in [[0.0, 6.0, 0.55], [3.0, 6.0, 0.55], [6.0, 6.0, 0.55], [9.0, 6.0, 0.55], [2.0, 0.0, 0.55]]:
		_s("assist_slowdown", c, [AimAssist.slowdown(c[0], c[1], c[2])])
	for c in [[Vector2(0.1, 0.02), 1.0, 14.0, 1.0 / 60.0], [Vector2(0.001, 0.0), 1.0, 14.0, 1.0 / 60.0], [Vector2(-0.2, 0.05), 0.5, 14.0, 0.1],
			[Vector2(0.3, -0.1), 0.0, 14.0, 0.1], [Vector2(0.0, 0.0), 1.0, 14.0, 0.1]]:
		var e: Vector2 = c[0]
		var r: Vector2 = AimAssist.pull(e, c[1], c[2], c[3])
		_s("assist_pull", [-rad_to_deg(e.x), rad_to_deg(e.y), c[1], c[2], c[3]], [-rad_to_deg(r.x), rad_to_deg(r.y)])
	for p in pts:
		var e: Vector2 = AimAssist.error_to(cam, Vector3(0, -0.2, -1).normalized(), p)
		var uc := _u(cam)
		var ud := _u(Vector3(0, -0.2, -1).normalized())
		var up := _u(p)
		_s("assist_error", [uc[0], uc[1], uc[2], ud[0], ud[1], ud[2], up[0], up[1], up[2]], [-rad_to_deg(e.x), rad_to_deg(e.y)])


func _events_scalars() -> void:
	var cfg := _json("res://assets/data/events.json")
	var ev: Dictionary = cfg["events"]
	for wave in [0, 2, 3, 4, 6, 9, 18, 21]:
		for mode in ["complete", "tranche", "pvp"]:
			_s("is_window", [wave], [1 if EventRules.is_window(wave, cfg, mode) else 0], mode)
	var altar: Dictionary = ev["autel_pacte"]
	for done in [-1, 0, 1, 2, 3, 6]:
		_s("pact_cost", [done], [EventRules.pact_cost(done, altar)])
	for c in [[100.0, 100.0, 0.1], [60.0, 100.0, 0.2], [55.0, 100.0, 0.1], [50.0, 100.0, 0.0], [70.0, 100.0, 0.3]]:
		_s("pact_allowed_hp", c, [1 if EventRules.pact_allowed_hp(c[0], c[1], c[2], altar) else 0])
	var merchant: Dictionary = ev["marchand_louche"]
	for rarity in (merchant.get("base_price", {}) as Dictionary).keys() + ["inconnu"]:
		for disc in [-0.2, 0.0, 0.3, 0.45, 0.6, 1.0, 1.5]:
			_s("merchant_price", [disc], [EventRules.merchant_price(str(rarity), disc, merchant)], str(rarity))
	var convoy: Dictionary = ev["convoi_ecrase"]
	var breach: Dictionary = ev["faille_instable"]
	for wave in [-2, 0, 1, 3, 5, 6, 9, 12, 15, 30, 60]:
		_s("convoy_loot_gold", [wave], [EventRules.convoy_loot_gold(wave, convoy)])
		_s("convoy_escort_gold", [wave], [EventRules.convoy_escort_gold(wave, convoy)])
		_s("convoy_ambush_count", [wave], [EventRules.convoy_ambush_count(wave, convoy)])
		_s("breach_chest_count", [wave], [EventRules.breach_chest_count(wave, breach)])


func _gauges() -> void:
	lines.append("inline const FHeroUltimate Ultimates[] = {")
	var script := [["hit", "", 1], ["hit_tag", "normal", 0], ["kill", "", 3], ["burst", "", 1], ["interrupt", "", 2], ["damage", "", 3.0],
		["damage", "", 2.5], ["damage", "", 17.0], ["scaled", "kill", 0.5], ["scaled", "hit", -1.0], ["add", "", -4.0], ["add", "", 12.25],
		["consume", "", 0], ["add", "", 200.0], ["hit_tag", "", 0], ["consume", "", 0], ["set", "", 150.0], ["set", "", -3.0], ["set", "", 42.0],
		["reset", "", 0], ["damage", "", 4.9], ["damage", "", 0.1], ["damage", "", -8.0]]
	var steps: PackedStringArray = []
	for hero in HEROES:
		var ult: Dictionary = _json("res://assets/data/heroes/%s.json" % hero).get("ultimate", {})
		var tags: Array = ult.get("tags", [])
		lines.append("\t{%s, %s, %s, %s, %s, %s, %s, %s}," % [_q(hero), _n(float(ult.get("charge_max", 100.0))), _n(float(ult.get("gain_hit", 0.0))),
				_n(float(ult.get("gain_kill", 0.0))), _n(float(ult.get("gain_burst", 0.0))), _n(float(ult.get("gain_interrupt", 0.0))),
				_n(float(ult.get("gain_per_5_damage_taken", 0.0))), _q("|".join(PackedStringArray(tags)))])
		var g: RefCounted = UltimateGauge.new()
		g.configure(ult)
		for s in script:
			var op: String = s[0]
			var arg: String = s[1]
			var num := float(s[2])
			if op == "hit_tag" and arg == "":
				arg = str(tags[0]) if not tags.is_empty() else "aucune"
			var ret := 0.0
			match op:
				"hit", "kill", "burst", "interrupt":
					ret = g.gain(op, int(num))
				"hit_tag":
					ret = g.gain_hit(arg)
				"damage":
					ret = g.take_damage(num)
				"scaled":
					ret = g.gain_scaled(arg, num)
				"add":
					ret = g.add(num)
				"consume":
					ret = 1.0 if g.consume() else 0.0
				"set":
					g.set_charge(num)
				"reset":
					g.reset()
			steps.append("\t{%s, %s, %s, %s, %s, %s, %d}," % [_q(hero), _q(op), _q(arg), _n(num), _n(ret), _n(float(g.get("charge"))), 1 if g.is_full() else 0])
	lines.append("};")
	lines.append("inline const FGaugeStep Gauge[] = {")
	lines.append_array(steps)
	lines.append("};")
	lines.append("")


func _profile_str(prof: Array) -> String:
	var parts := PackedStringArray()
	for h: Dictionary in prof:
		parts.append("%s:%s:%s" % [h["habit"], _n(float(h["share"])), _n(float(h["force"]))])
	return ";".join(parts)


func _adaptive() -> void:
	var bosses := _json("res://assets/data/bosses.json")
	var cfg: Dictionary = bosses.get("adaptive", {})
	var a: RefCounted = BossAdaptive.new(cfg)
	var moves := [Vector2(-1, 0), Vector2(-0.8, 0.3), Vector2(1, 0), Vector2(0, 1), Vector2(0, -1), Vector2(0.1, 0.1), Vector2(0.5, 0.5),
		Vector2(-0.31, 0.0), Vector2(0.29, 0.0)]
	lines.append("inline const FAdaptStep Adapt[] = {")
	for m in moves:
		lines.append("\t{\"classify\", 0, %s, %s, %s, 0, \"\"}," % [_n(m.x), _n(m.y), _q(BossAdaptive.classify(m, float(cfg.get("dead_zone", 0.3))))])
	var script := []
	for i in 10:
		script.append(["dodge", 1, Vector2(-1, 0)])
	script.append(["profile", 1, Vector2.ZERO])
	for i in 4:
		script.append(["dodge", 1, Vector2(0, 1)])
	script.append(["profile", 1, Vector2.ZERO])
	for i in 6:
		script.append(["dodge", 2, Vector2(1, 0)])
		script.append(["dodge", 2, Vector2(0, -1)])
	script.append(["profile", 2, Vector2.ZERO])
	script.append(["advance", 0, Vector2(100.0, 0)])
	script.append(["profile", 1, Vector2.ZERO])
	script.append(["advance", 0, Vector2(100.0, 0)])
	script.append(["profile", 1, Vector2.ZERO])
	script.append(["profile", 2, Vector2.ZERO])
	for i in 8:
		script.append(["dodge", 1, Vector2(0, 1)])
	script.append(["profile", 1, Vector2.ZERO])
	script.append(["advance", 0, Vector2(400.0, 0)])
	script.append(["profile", 1, Vector2.ZERO])
	for s in script:
		var op: String = s[0]
		var slot: int = s[1]
		var v: Vector2 = s[2]
		var habit := ""
		var prof := ""
		match op:
			"dodge":
				habit = a.record_dodge(slot, v)
			"advance":
				a.advance(v.x)
			"profile":
				prof = _profile_str(a.profile(slot))
		lines.append("\t{%s, %d, %s, %s, %s, %s, %s}," % [_q(op), slot, _n(v.x), _n(v.y), _q(habit), _n(a.total(maxi(slot, 1))), _q(prof)])
	lines.append("};")
	# Multiplicateurs de poids du Contremaître pour quelques profils
	var counters: Dictionary = (bosses["contremaitre"].get("adaptive", {}) as Dictionary).get("counters", {})
	lines.append("inline const FScalar WeightMults[] = {")
	var profs := [
		[{"habit": "dodge_left", "share": 0.8, "force": 0.55}],
		[{"habit": "dodge_left", "share": 0.6, "force": 0.11}, {"habit": "dodge_right", "share": 0.4, "force": 0.3}],
		[{"habit": "dodge_back", "share": 0.9, "force": 0.77}, {"habit": "dodge_forward", "share": 0.6, "force": 0.066}],
		[]]
	for i in profs.size():
		var wm: Dictionary = BossAdaptive.weight_mults(profs[i], counters)
		for att in ["chain", "hook", "pilon", "ram"]:
			lines.append("\t{\"weight_mult\", %s, {%d}, 1, {%s}}," % [_q(att), i, _n(float(wm.get(att, 1.0)))])
	lines.append("};")
	lines.append("")


func _event_draws() -> void:
	var cfg := _json("res://assets/data/events.json")
	lines.append("inline const FEventDraw EventDraws[] = {")
	for seed in [1, 7, 42, 2026, 99991]:
		for wave in [3, 6, 12]:
			for solo in [true, false]:
				var rng: RefCounted = GameRng.new(seed)
				var ids := PackedStringArray()
				for i in 12:
					ids.append(EventRules.draw(cfg, wave, rng, solo))
				lines.append("\t{%dull, %d, %d, %s}," % [seed, wave, 1 if solo else 0, _q(",".join(ids))])
	lines.append("};")
