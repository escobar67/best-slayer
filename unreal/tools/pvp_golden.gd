extends SceneTree
## Valeurs de référence du PvP Débordement pour les tests Unreal : fait tourner les règles GODOT
## (debordement_rules.gd, pvp_economy.gd, pvp_combat_rules.gd) sur les vrais JSON du jeu et écrit
## unreal/BestSlayer/Source/BestSlayer/Private/PvP/Tests/BSPvpGodotGolden.h. Le test BestSlayer.PvP.GodotGolden
## refait chaque cas en C++ et compare. À relancer après tout changement de ces règles ou de ces JSON :
##   godot --headless --path . -s unreal/tools/pvp_golden.gd

const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const Eco := preload("res://src/gameplay/pvp/pvp_economy.gd")
const Combat := preload("res://src/gameplay/pvp/pvp_combat_rules.gd")
const OUT := "res://unreal/BestSlayer/Source/BestSlayer/Private/PvP/Tests/BSPvpGodotGolden.h"

var _rows: PackedStringArray = []


func _init() -> void:
	var pvp: Dictionary = _json("res://assets/data/pvp.json")
	var arena: Dictionary = _json("res://assets/data/arena_debordement.json")
	var waves: Dictionary = _json("res://assets/data/arena_waves.json")
	var deb: Dictionary = pvp["modes"]["debordement"]
	var layout: Dictionary = arena["layout"]
	var cmb: Dictionary = pvp["combat"]
	var half := float(arena.get("half", 40.0))
	_rules(deb, layout, half)
	_sends(deb, layout, half)
	_economy(deb, waves)
	_combat(cmb)
	var f := FileAccess.open(OUT, FileAccess.WRITE)
	f.store_string("// Généré par unreal/tools/pvp_golden.gd (règles Godot sur les JSON du jeu) : ne pas modifier.\n")
	f.store_string("#pragma once\n\nnamespace BSPvpGodotGolden\n{\n\tconstexpr float Half = %s;\n" % _n(half))
	f.store_string("\tstruct FCase { const char* Fn; const char* S1; const char* S2; double In[6]; int NOut; double Out[6]; };\n")
	f.store_string("\tinline const FCase Cases[] = {\n")
	for r in _rows:
		f.store_string("\t\t" + r + ",\n")
	f.store_string("\t};\n\tconstexpr int Count = %d;\n}\n" % _rows.size())
	f.close()
	print("pvp_golden : %d cas écrits dans %s" % [_rows.size(), OUT])
	quit(0)


func _json(path: String) -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string(path))


func _n(v: float) -> String:
	if is_inf(v):
		return "1.0e30" if v > 0.0 else "-1.0e30"
	var t := "%.10f" % v
	t = t.rstrip("0")
	return t + "0" if t.ends_with(".") else t


func _s(v: String) -> String:
	return "\"" + v + "\""


func _add(fn: String, s1: String, s2: String, inp: Array, out: Array) -> void:
	var a: PackedStringArray = []
	for x in inp:
		a.append(_n(float(x)))
	while a.size() < 6:
		a.append("0")
	var b: PackedStringArray = []
	for x in out:
		b.append(_n(float(x)))
	var nout := b.size()
	while b.size() < 6:
		b.append("0")
	_rows.append("{%s, %s, %s, {%s}, %d, {%s}}" % [_s(fn), _s(s1), _s(s2), ", ".join(a), nout, ", ".join(b)])


func _team(i: int) -> String:
	return "rouge" if i == 0 else "bleu"


func _winner(w: String) -> int:
	return 0 if w == "" else (1 if w == "rouge" else 2)


func _rules(deb: Dictionary, layout: Dictionary, half: float) -> void:
	for p in [Vector3(-5, 0, 12), Vector3(5, 0, 12), Vector3(3, 0, 4), Vector3(0, 0, 10.9), Vector3(0, 0, 11.1), Vector3(-30, 0, -2)]:
		_add("ZoneOf", "", "", [p.x, p.z], [["rouge", "bleu", "centre"].find(Rules.zone_of(p, layout))])
	for t in 2:
		for p in [Vector3(0, 0, 0), Vector3(-1, 0, 5), Vector3(50, 0, -60), Vector3(2, 0, -3), Vector3(-20, 0, 30), Vector3(12, 0, 0.5)]:
			var f: Vector3 = Rules.fold(p, _team(t), layout, half)
			_add("Fold", _team(t), "", [p.x, p.z], [f.x, f.z])
		var fp: Vector3 = Rules.fanal_pos(_team(t), layout)
		_add("FanalPos", _team(t), "", [], [fp.x, fp.z])
		_add("FacingWallYaw", _team(t), "", [], [Rules.facing_wall_yaw(_team(t))])
		for c in [1, 2, 3]:
			var pts: Array[Vector3] = Rules.spawn_points(_team(t), c, layout)
			var flat: Array = []
			for q in pts:
				flat.append_array([q.x, q.z])
			_add("SpawnPoints", _team(t), "", [c], flat)
	_add("FanalReach", "", "", [], [Rules.fanal_reach(layout)])
	for t in [0.0, 139.0, 140.0, 149.9, 150.0, 155.0, 194.9, 195.0, 300.0, 319.0, 330.0, 690.0, 734.9, 870.0, 900.0, 1000.0, 1020.0, 1100.0, 1199.0]:
		var b: Dictionary = Rules.breach_state(t, deb)
		_add("BreachState", "", "", [t], [1.0 if b["open"] else 0.0, b["index"], b["opens_at"], b["closes_at"], b["next_open"], 1.0 if b["warn"] else 0.0])
	for e in [0.0, 60.0, 120.0, 200.0, 400.0]:
		_add("OverflowThreshold", "", "", [e], [Rules.overflow_threshold(e, deb)])
	for sudden in [false, true]:
		_add("OverflowCapPerS", "", "", [1.0 if sudden else 0.0], [Rules.overflow_cap_per_s(sudden, deb)])
		_add("SuddenDrainPerS", "", "", [1.0 if sudden else 0.0], [Rules.sudden_drain_per_s(sudden, deb)])
		for n in [0.0, 10.0, 22.0, 24.0, 40.0, 80.0, 200.0]:
			for e in [0.0, 150.0]:
				_add("OverflowLossPerS", "", "", [n, 1.0 if sudden else 0.0, e], [Rules.overflow_loss_per_s(n, sudden, deb, e)])
	for pr in [[11.0, 22.0], [33.0, 22.0], [0.0, 0.0], [3.0, 0.0], [-2.0, 22.0]]:
		_add("Pressure", "", "", pr, [Rules.pressure(pr[0], pr[1])])
	for el in 2:
		for mb in 2:
			_add("OverflowWeight", "", "", [el, mb], [Rules.overflow_weight(el == 1, mb == 1, deb)])
	for d in 2:
		_add("HeroHitLoss", "", "", [d], [Rules.hero_hit_loss(d == 1, deb)])
	for c in [[1200.0, 100.0, 1200.0, 30.0], [620.0, 100.0, 1200.0, 30.0], [500.0, 50.0, 1200.0, 30.0], [620.0, 100.0, 1200.0, 400.0], [10.0, 50.0, 1200.0, 500.0]]:
		_add("ApplyLoss", "", "", c, [Rules.apply_loss(c[0], c[1], c[2], c[3], deb)])
	for c in [[0.5, 0.4], [0.4, 0.5], [0.5, 0.5], [0.3, 0.300001]]:
		_add("WinnerOnTimeout", "", "", c, [_winner(Rules.winner_on_timeout(c[0], c[1]))])
	for c in [[0, 0], [1, 0], [0, 1], [1, 1]]:
		var fallen: Array = []
		if c[0] == 1:
			fallen.append("rouge")
		if c[1] == 1:
			fallen.append("bleu")
		_add("WinnerOnFall", "", "", c, [_winner(Rules.winner_on_fall(fallen))])
	for c in [[-1.0, -1.0, 900.0], [900.0, -1.0, 900.5], [900.0, -1.0, 901.0], [900.0, 900.6, 901.0], [900.0, 901.5, 902.0], [-1.0, 905.0, 910.0], [902.0, 900.0, 903.0]]:
		var at := {}
		if c[0] >= 0.0:
			at["rouge"] = c[0]
		if c[1] >= 0.0:
			at["bleu"] = c[1]
		var v: Dictionary = Rules.fall_verdict(at, c[2], deb)
		_add("FallVerdict", "", "", c, [1.0 if v["decided"] else 0.0, _winner(v["winner"])])
	for s in 2:
		for b in 2:
			_add("RespawnMult", "", "", [s, b], [Rules.respawn_mult(s == 1, b == 1, deb)])
	for c in [[15.0, 22.0], [25.0, 22.0], [14.0, 12.0], [0.4, 22.0], [22.5, 22.0], [30.0, 0.0], [-3.0, 22.0]]:
		var n: Dictionary = Rules.pressure_notches(c[0], c[1], deb)
		_add("PressureNotches", "", "", c, [n["total"], n["limit"], n["filled"], n["over"], 1.0 if n["overflowing"] else 0.0, n["count"]])
	for t in [150.0, 689.5, 690.0, 1050.0, 1051.5, 330.0]:
		_add("CentreBossSlot", "", "", [t], [Rules.centre_boss_slot(t, deb)])
	for h in [0.5, 1.0, 6.5]:
		_add("CentreBossHp", "", "", [h], [Rules.centre_boss_hp(h, deb)])
	for c in [[6000.0, 5800.0, 2], [6000.0, 5800.0, 0], [6000.0, 4000.0, 2], [0.0, 0.0, 1], [0.0, 10.0, 0], [5000.0, 5000.0, 0]]:
		var dmg := {"rouge": c[0], "bleu": c[1]}
		_add("CentreBossWinner", "", "", c, [_winner(Rules.centre_boss_winner(dmg, ["", "rouge", "bleu"][int(c[2])], deb))])
	for c in [[2.0, 0, 0.0], [2.0, 2, 30.0], [1.5, 1, -12.0], [1.5, 0, -10.0], [1.5, 0, -9.0]]:
		var r: Dictionary = Rules.centre_boss_reward(c[0], int(c[1]), c[2], deb)
		_add("CentreBossReward", "", "", c, [r["rancune"], r["repair"]])
	for c in [[5000.0, 10000.0, 2.0], [2000.0, 10000.0, 2.0], [20000.0, 10000.0, 1.0], [10.0, 0.0, 1.0]]:
		var part: Dictionary = Rules.centre_boss_partial({"rouge": c[0]}, c[1], c[2], deb)
		_add("CentreBossPartial", "", "", c, [part["rouge"]])
	var lim := Rules.HitLimiter.new()
	var seq := [[1, 0.0], [1, 0.1], [1, 0.2], [1, 0.3], [2, 0.3], [1, 0.95], [1, 1.05], [1, 1.25], [2, 1.2]]
	for c in seq:
		_add("HitLimiter", "", "", [c[0], c[1], 3], [1.0 if lim.admit(int(c[0]), float(c[1]), 3) else 0.0])


func _sends(deb: Dictionary, layout: Dictionary, half: float) -> void:
	var kinds: Array = (deb.get("menu", []) as Array).duplicate()
	kinds.append("inconnu")
	for k: String in kinds:
		_add("SendIsMiniboss", k, "", [], [1.0 if Rules.send_is_miniboss(k, deb) else 0.0])
		_add("SendArriveDelay", k, "", [], [Rules.send_arrive_delay(k, deb)])
		_add("SendCooldownS", k, "", [], [Rules.send_cooldown_s(k, deb)])
		_add("SendNature", k, "", [], [["", "monsters", "curse", "gift"].find(Rules.send_nature(k, deb))])
		_add("CurseDuration", k, "", [], [Rules.curse_duration(k, deb)])
		_add("SendAffixCount", k, "", [], [Rules.send_affixes(k, deb).size()])
		for a in ["blinde", "pas_un_affixe", ""]:
			var allowed := Rules.send_affixes(k, deb)
			var chosen := Rules.send_affix(k, a, deb)
			_add("SendAffix", k, a, [], [allowed.find(chosen) if chosen != "" else -1])
		for units in [0, 3]:
			var entries: Array = Rules.send_entries(k, units, deb, "incendiaire")
			var first: Dictionary = entries[0] if not entries.is_empty() else {}
			_add("SendEntries", k, str(first.get("type", "")), [units], [entries.size(), 1.0 if bool(first.get("elite", false)) else 0.0,
				1.0 if first.has("_miniboss") else 0.0, float(first.get("_miniboss_hp", 1.0)), float(first.get("_miniboss_scale", 1.0)),
				float(first.get("_marker_time", -1.0))])
		for t in 2:
			for i in [0, 1, 2, 3, 4, 7]:
				var p: Vector3 = Rules.send_arrival_for(k, _team(t), i, layout, half, deb)
				_add("SendArrivalFor", k, _team(t), [i], [p.x, p.z])
	for c in [["pack", 503.0, 500.0, 400.0], ["miniboss", 503.0, 500.0, 400.0], ["miniboss", 503.0, 500.0, -INF], ["pack", 520.0, 500.0, -INF]]:
		_add("SendReadyIn", c[0], "", [c[1], c[2], c[3]], [Rules.send_ready_in(c[0], c[1], c[2], c[3], deb)])
	for c in [[30.0, 2], [31.0, 2], [80.0, 1]]:
		_add("SendNeedsConfirm", "", "", c, [1.0 if Rules.send_needs_confirm(c[0], c[1], deb) else 0.0])
	for c in [[100.0, 107.9], [100.0, 108.0]]:
		_add("ConfirmOpen", "", "", c, [1.0 if Rules.confirm_open(c[0], c[1], deb) else 0.0])
	for c in [[0.1, 4.0], [0.59, 0.2], [0.6, 4.0], [0.99, 7.3]]:
		var g: Dictionary = Rules.gift_outcome(c[0], c[1], deb)
		_add("GiftOutcome", "", "", c, [1.0 if g.has("gold") else 0.0, g.get("gold", 0), g.get("petards", 0)])
	for t in 2:
		for i in [0, 1, 2, 3, -1]:
			var p: Vector3 = Rules.gift_drop(_team(t), i, deb, layout, half)
			_add("GiftDrop", _team(t), "", [i], [p.x, p.z])
		for p in [Vector3(26, 0, 0), Vector3(26, 0, 10.4), Vector3(-29, 0, 3), Vector3(30, 0, -6)]:
			var src: Vector3 = p * Vector3(Rules.side(_team(t)) * signf(p.x), 1, 1)
			var q: Vector3 = Rules.clear_of_fanal(src, _team(t), layout, half, deb)
			_add("ClearOfFanal", _team(t), "", [src.x, src.z], [q.x, q.z])


func _economy(deb: Dictionary, waves: Dictionary) -> void:
	for w in [0, 1, 2, 5, 6, 7, 9, 12, 15]:
		_add("Scale", "", "", [w], [Eco.scale(w, waves)])
	for k: String in ((deb.get("troll_costs", {}) as Dictionary).keys() + ["inconnu"]):
		for w in [1, 5, 9, 14]:
			_add("SendPrice", k, "", [w], [Eco.send_price(k, w, deb, waves)])
			_add("SendUnits", k, "", [w], [Eco.send_units(k, w, deb, waves)])
		for t in [0.0, 89.9, 90.0, 180.0, 360.0]:
			_add("SendUnlocked", k, "", [t], [1.0 if Eco.send_unlocked(k, t, deb) else 0.0])
	for c in [[10.0, 0, 0.0], [10.0, 0, 3.0], [10.0, 0, 9.0], [10.0, 1, 0.0], [10.0, 1, 6.0], [10.0, 1, 20.0]]:
		_add("KillRancune", "", "", c, [Eco.kill_rancune(c[0], c[1] == 1, c[2], deb)])
	for c in [[40.0, 20.0], [40.0, 25.0], [40.0, 25.1]]:
		_add("CleanWaveBonus", "", "", c, [Eco.clean_wave_bonus(c[0], c[1], deb)])
	var recent := [10.0, 20.0, 30.0, 40.0, 50.0, 55.0, 58.0]
	for c in [[60.0, 5], [60.0, 21], [69.0, 3], [5.0, 0]]:
		var times := recent.duplicate()
		if c[0] == 69.0:
			times.append(65.0)
		_add("SendAllowed", "", "", [c[0], c[1]], [1.0 if Eco.send_allowed(times, c[0], c[1], deb) else 0.0])
	for c in [[0.8, 0.6, 5.0, 5.0], [0.5, 0.7, 6.0, 4.5]]:
		_add("LeadIndex", "", "", c, [Eco.lead_index(c[0] * 100.0, c[1] * 100.0, c[2], c[3], deb)])
	for c in [[0.0, 0], [9.9, 0], [10.0, 0], [25.0, 0], [24.0, 2], [19.9, 2], [6.0, 1], [5.9, 1], [30.0, 1], [3.0, 2]]:
		_add("LeadTier", "", "", c, [Eco.lead_tier(c[0], int(c[1]), deb)])
	for c in [[0, 20.0, 0.0, 100.0], [1, 20.0, 0.0, 100.0], [2, 20.0, 0.0, 100.0], [2, 40.0, 10.0, 100.0], [2, 40.0, 40.0, 100.0], [5, 10.0, 0.0, 100.0]]:
		_add("Bounty", "", "", c, [Eco.bounty(int(c[0]), c[1], c[2], c[3], deb)])


func _combat(cmb: Dictionary) -> void:
	for a in [0.0, 10.0, 150.0, 1000.0, -5.0]:
		_add("ArmorReduction", "", "", [a], [Combat.armor_reduction(a, cmb)])
	var heroes := ["fantassin", "severe", "demain_9", "breche", "inconnu"]
	for att: String in heroes:
		for vic: String in heroes:
			for armor in [0.0, 10.0]:
				_add("ScaleDamage", att, vic, [55.0, armor], [Combat.scale_damage(55.0, att, vic, armor, cmb)])
	for b in [-2.0, -0.5, 0.0, 1.0, 3.0, 7.0, 50.0]:
		_add("Power", "", "", [b], [Combat.power(b, cmb)])
	for c in [[10.0, 200.0, 0], [40.0, 200.0, 0], [60.0, 200.0, 0], [200.0, 200.0, 0], [200.0, 200.0, 1]]:
		_add("Soften", "", "", c, [Combat.soften(c[0], c[1], c[2] == 1, cmb)])
	for ult in 2:
		var salvo = Combat.SalvoTracker.new()
		for p in [15.0, 15.0, 30.0, 40.0, 5.0]:
			_add("Salvo", "", "", [p, 200.0, ult], [salvo.add(p, 200.0, ult == 1, cmb)])
	var burst = Combat.BurstWindow.new()
	for c in [[30.0, 0], [30.0, 10], [30.0, 20], [10.0, 59], [25.0, 60], [25.0, 70], [100.0, 200]]:
		_add("Burst", "", "", [c[0], c[1], 200.0], [burst.admit(c[0], int(c[1]), 200.0, cmb)])
	var ctl: Array = Combat.controls_in_window([0, 100, 170, 250], 200, cmb, 60)
	_add("ControlsInWindow", "", "", [200, 60], [ctl.size()] + ctl)
	for k in [-1, 0, 1, 2, 3]:
		_add("TenacityFactor", "", "", [k], [Combat.tenacity_factor(k, cmb)])
		_add("TenacityTicks", "", "", [15, k], [Combat.tenacity_ticks(15, k, cmb)])
	for c in [[8.0, 200.0], [7.9, 200.0]]:
		_add("IsHeavy", "", "", c, [1.0 if Combat.is_heavy(c[0], c[1], cmb) else 0.0])
	for k in [-3.0, 14.0, 40.0]:
		_add("Knockback", "", "", [k], [Combat.knockback(k, cmb)])
	for t in [0, 5, 6]:
		_add("DashInvulnerable", "", "", [t], [1.0 if Combat.dash_invulnerable(t, cmb) else 0.0])
	for c in [[0.3, 0.5], [0.6, 1.4], [0.1, 0.2], [0.0, 1.0], [0.2, 0.25]]:
		var u: Array = Combat.ult_invuln_ticks(c[0], c[1], cmb, 60)
		_add("UltInvulnTicks", "", "", [c[0], c[1], 60], u)
	for c in [[1.0, 1.0], [2.0, 0.0], [0.0, -1.0], [-0.5, 0.5]]:
		_add("PowerFactor", "", "", c, [Combat.power_factor(c[0], c[1], cmb)])
	for e in 2:
		for u in 2:
			_add("ExecutionFactor", "", "", [e, u], [Combat.execution_factor(e == 1, u == 1, cmb)])
	for c in [0.75, 0.3, 0.5, 0.0]:
		_add("CritKeepChance", "", "", [c], [Combat.crit_keep_chance(c, cmb)])
	for c in [[80.0, 200.0, 0.04], [200.0, 200.0, 0.04], [0.0, 200.0, 0.04], [10.0, 0.0, 0.04]]:
		_add("UltPoints", "", "", c, [Combat.ult_points(c[0], c[1], c[2])])
