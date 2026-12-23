extends Node
## Écrit les valeurs de référence du VRAI jeu Godot pour les boss (Private/Tests/Golden/BSBossGolden.h) :
## règles communes (boss_rules, boss_phases, boss_stagger, boss_attack_selector, boss_armor) sur les vrais bosses.json,
## et fonctions pures des boss (contremaitre, laser_lock, rouages_vivants, boss_zones).
## Lancer depuis la racine du dépôt :
##   godot --headless --path . unreal/tools/cloud-tests/modules/boss_golden.tscn -- <fichier de sortie>
## (scène et non « -s » : contremaitre.gd et rouages_vivants.gd ont besoin des autoloads du jeu, dont Audio).
##
## Repère : un point Godot (x, z) au sol devient (X = −z, Y = x) côté Unreal (devant −Z = +X, droite +X = +Y).
## Le script écrit directement les coordonnées Unreal.

const BossRules := preload("res://src/gameplay/bosses/boss_rules.gd")
const BossPhases := preload("res://src/gameplay/bosses/boss_phases.gd")
const BossStagger := preload("res://src/gameplay/bosses/boss_stagger.gd")
const BossSelector := preload("res://src/gameplay/bosses/boss_attack_selector.gd")
const BossArmor := preload("res://src/gameplay/bosses/boss_armor.gd")
const BossZones := preload("res://src/gameplay/bosses/boss_zones.gd")
const Contremaitre := preload("res://src/gameplay/bosses/contremaitre.gd")
const LaserLock := preload("res://src/gameplay/bosses/laser_lock.gd")
const Rouages := preload("res://src/gameplay/bosses/rouages_vivants.gd")

const BOSSES := ["astrarique", "contremaitre", "mere_crachat", "grand_recycleur"]

var data: Dictionary
var lines: PackedStringArray = []


func _ready() -> void:
	data = _json("res://assets/data/bosses.json")
	var out := "unreal/BestSlayer/Source/BestSlayer/Private/Tests/Golden/BSBossGolden.h"
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		out = args[0]
	lines.append("#pragma once")
	lines.append("")
	lines.append("// Généré par unreal/tools/cloud-tests/modules/boss_golden.golden.gd avec Godot %s : ne pas modifier à la main." % Engine.get_version_info()["string"])
	lines.append("// Coordonnées déjà passées dans le repère Unreal (X = −z Godot, Y = x Godot), en mètres.")
	lines.append("")
	lines.append("namespace BSBossGolden")
	lines.append("{")
	lines.append("struct FScalar { const char* Fn; double In[10]; int NOut; double Out[3]; };")
	lines.append("struct FPhaseStep { const char* Boss; double Damage; double Applied; double Health; int Phase; int Reached; double Next; };")
	lines.append("struct FStaggerStep { int Heroes; double PerExtra; const char* Op; double Arg; int bBack; int Ret; double Value; int bStunned; double Taken; };")
	lines.append("struct FSelectStep { const char* Boss; int Step; int Phase; double Dist; const char* Ready; double WeightSum; const char* Recorded; };")
	lines.append("struct FArmorStep { const char* Op; double Arg; int Tier; double Mult; };")
	lines.append("")
	_scalars()
	_phases()
	_stagger()
	_selector()
	_armor()
	lines.append("}")
	var f := FileAccess.open(out, FileAccess.WRITE)
	f.store_string("\n".join(lines) + "\n")
	f.close()
	print("BSBossGolden écrit : ", out)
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


## Point Godot (x, z) → Unreal (X, Y).
static func _u(v: Vector3) -> Array:
	return [-v.z, v.x]


static func _g(ux: float, uy: float) -> Vector3:
	return Vector3(uy, 0.0, -ux)


var _scalar_lines: PackedStringArray = []


func _s(fn: String, ins: Array, outs: Array) -> void:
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
	_scalar_lines.append("\t{\"%s\", {%s}, %d, {%s}}," % [fn, ", ".join(i), outs.size(), ", ".join(o)])


func _scalars() -> void:
	# Règles communes
	for s in [0.0, 0.004, 0.0083333, 0.0083334, 0.1, 0.25, 0.5, 0.75, 0.8, 1.0, 1.25, 1.6, 2.2, 3.0, 4.5, 75.0, -1.0]:
		_s("to_ticks", [s], [BossRules.to_ticks(s)])
	var min_tel := float(data.get("min_telegraph", 0.5))
	var sel: Dictionary = data.get("selection", {})
	var prm := float(sel.get("phase_recover_mult", 1.0))
	for boss_id in BOSSES:
		var attacks: Dictionary = data[boss_id]["attacks"]
		var ids := attacks.keys()
		ids.sort()
		for id in ids:
			if str(id).begins_with("_"):
				continue
			var a: Dictionary = attacks[id]
			var windup := float(a.get("windup", 0.0))
			var recover := float(a.get("recover", 0.0))
			_s("telegraph_ticks", [windup, min_tel], [BossRules.telegraph_ticks(windup, min_tel)])
			for p in [1, 2, 3]:
				_s("recover_ticks", [recover, p, prm], [BossRules.recover_ticks(recover, p, prm)])
			var dmg := float(a.get("damage", 0.0))
			var bm := float(data[boss_id].get("damage_mult", 1.0))
			for slot in [1.0, 1.4]:
				for rage in [1.0, 1.25]:
					_s("scaled_damage", [dmg, bm, slot, rage], [BossRules.scaled_damage(dmg, bm, slot, rage)])
	for fd in [0.0, 4.4, 4.5, 5.0, 5.5, 5.6, 9.0]:
		for hh in [0.0, 0.4, 0.6]:
			_s("ring_hits", [fd, 5.0, 0.5, hh, 0.5], [1 if BossRules.ring_hits(fd, 5.0, 0.5, hh, 0.5) else 0])
	var coop: Dictionary = data.get("coop", {})
	for pe in [0.5, float(coop.get("stagger_per_extra_hero", 0.5))]:
		for h in [0, 1, 2, 3, 4]:
			_s("threshold_for", [100.0, pe, h], [BossStagger.threshold_for(100.0, pe, h)])
	for ft in [0, 4499, 4500, 8999, 9000, 13500]:
		for cp in [1, 2, 3]:
			_s("time_due", [ft, cp, 4500, 3], [1 if BossPhases.time_due(ft, cp, 4500, 3) else 0])
	_s("time_due", [9000, 1, 0, 3], [1 if BossPhases.time_due(9000, 1, 0, 3) else 0])
	# Dos du boss (is_back_hit) : boss au centre, avant Godot −Z (Unreal +X)
	for ang in [0.0, 45.0, 90.0, 119.0, 121.0, 150.0, 180.0, 230.0, 300.0]:
		var r := deg_to_rad(ang)
		var hit := Vector3(sin(r), 0.0, -cos(r)) * 3.0
		var uh := _u(hit)
		_s("is_back_hit", [1.0, 0.0, uh[0], uh[1], 120.0], [1 if BossStagger.is_back_hit(Vector3(0, 0, -1), Vector3.ZERO, hit, 120.0) else 0])
	_s("is_back_hit", [1.0, 0.0, 0.0, 0.0, 120.0], [1 if BossStagger.is_back_hit(Vector3(0, 0, -1), Vector3.ZERO, Vector3.ZERO, 120.0) else 0])
	# Zones
	for p in [Vector3(0, 0, 0), Vector3(3, 0, 0), Vector3(0, 0, 4.9), Vector3(5.1, 0, 0), Vector3(-6, 0, 6), Vector3(2, 0, -2)]:
		var up := _u(p)
		_s("in_annulus", [up[0], up[1], 2.0, 5.0], [1 if BossZones.in_annulus(p, Vector3.ZERO, 2.0, 5.0) else 0])
	for p in [Vector3(0, 0, -1), Vector3(0, 0, -9.9), Vector3(1.9, 0, -5), Vector3(2.1, 0, -5), Vector3(0, 0, 1), Vector3(0, 0, -10.5), Vector3(-1, 0, -3)]:
		var up := _u(p)
		# Couloir depuis l'origine vers l'avant Godot (−Z) = +X Unreal, longueur 10, demi-largeur 2
		_s("in_corridor", [up[0], up[1], 10.0, 2.0], [1 if BossZones.in_corridor(p, Vector3.ZERO, Vector3(0, 0, -1), 10.0, 2.0) else 0])
	for pud in [0, 1, 2, 3, 5, 6, 9, 12, 20, 40]:
		_s("gulp_orbs", [pud, 3, 1, 6], [BossZones.gulp_orbs(pud, 3, 1, 6)])
	# Contremaître : charge du Bélier et saut
	var ram: Dictionary = data["contremaitre"]["attacks"]["ram"]
	var rmax := float(ram.get("max_length", 40.0))
	var rmin := float(ram.get("min_length", 10.0))
	var rmarg := float(ram.get("wall_margin", 2.5))
	for c in [[Vector3.ZERO, Vector3(1, 0, 0), -1.0], [Vector3.ZERO, Vector3(0, 0, -1), -1.0], [Vector3(10, 0, 5), Vector3(1, 0, 0), -1.0],
			[Vector3(20, 0, 0), Vector3(1, 0, 0), -1.0], [Vector3(0, 0, 0), Vector3(0.6, 0, -0.8), -1.0], [Vector3.ZERO, Vector3(1, 0, 0), 12.0],
			[Vector3(-5, 0, 3), Vector3(-0.8, 0, 0.6), 50.0], [Vector3(25, 0, 25), Vector3(0.7071068, 0, 0.7071068), -1.0]]:
		var from: Vector3 = c[0]
		var dir: Vector3 = c[1]
		var uf := _u(from)
		var ud := _u(dir)
		_s("ram_length", [uf[0], uf[1], ud[0], ud[1], c[2], 30.0, rmax, rmin, rmarg],
				[Contremaitre.ram_length(from, dir, c[2], 30.0, ram)])
	var leap: Dictionary = data["contremaitre"]["attacks"]["leap"]
	var rise := float(leap.get("rise_share", 0.4))
	var hold := float(leap.get("hold_share", 0.2))
	var height := float(leap.get("height", 7.0))
	for k in [-0.1, 0.0, 0.1, 0.2, 0.39, 0.4, 0.5, 0.6, 0.61, 0.75, 0.9, 1.0, 1.2]:
		_s("leap_height", [k, height, rise, hold], [Contremaitre.leap_height(k, height, rise, hold)])
		_s("leap_glide", [k, rise, hold], [Contremaitre.leap_glide(k, rise, hold)])
	for c in [[0.5, 0.95, 0.1], [0.3, 0.0, 0.95]]:
		_s("leap_height", [0.45, 7.0, c[0], c[1]], [Contremaitre.leap_height(0.45, 7.0, c[0], c[1])])
		_s("leap_glide", [c[2], c[0], c[1]], [Contremaitre.leap_glide(c[2], c[0], c[1])])
	# Mère-Crachat : laser verrouillé (jet)
	var jet: Dictionary = data["mere_crachat"]["attacks"]["jet"]
	var beam: Dictionary = jet.get("beam", {})
	for c in [[0, 0.5], [1, 0.0], [1, 0.99], [3, 0.0], [3, 0.333], [3, 0.334], [3, 0.6667], [3, 1.0], [4, 0.75], [4, -0.2], [2, 1.7]]:
		_s("pick_index", [c[0], c[1]], [LaserLock.pick_index(c[0], c[1])])
	var lock := float(jet.get("lock_time", 1.0))
	for e in [0.0, 1.0, lock - 0.01, lock, lock + 0.01, 5.0]:
		_s("is_locked", [e, lock], [1 if LaserLock.is_locked(e, jet) else 0])
	for w in [0.5, lock, float(jet.get("windup", 3.0)), 4.0]:
		_s("dodge_window", [w, lock], [LaserLock.dodge_window(w, jet)])
	var maxl := float(jet.get("max_length", 70.0))
	for wall in [-1.0, 0.0, 12.0, 34.0, 70.0, 90.0]:
		_s("beam_length", [wall, maxl], [LaserLock.beam_length(wall, jet)])
	var tick := float(jet.get("tick", 0.25))
	for c in [[-1.0, 0.0], [0.0, 0.1], [0.0, tick - 0.00005], [0.0, tick], [0.5, 0.75], [0.5, 0.74]]:
		_s("can_hit", [c[0], c[1], tick], [1 if LaserLock.can_hit(c[0], c[1], jet) else 0])
	var bt := float(jet.get("beam_time", 2.0))
	var fade := float(beam.get("fade", 0.25))
	for t in [-0.1, 0.0, 0.5, 1.5, bt - fade, bt - 0.1, bt, bt + 0.1]:
		_s("fire_envelope", [t, bt, fade], [LaserLock.fire_envelope(t, bt, beam)])
	var front := float(jet.get("front", 1.0))
	var width := float(jet.get("width", 4.5))
	for hp in [Vector3(0, 0, -0.5), Vector3(0, 0, -1.0), Vector3(0, 0, -20), Vector3(2.2, 0, -10), Vector3(2.3, 0, -10),
			Vector3(-2.2, 0, -10), Vector3(0, 0, -34.5), Vector3(0, 0, 5)]:
		var uh := _u(hp)
		_s("laser_hits", [uh[0], uh[1], 34.0, front, width], [1 if LaserLock.hits(Vector3.ZERO, Vector3(0, 0, -1), 34.0, hp, jet) else 0])
	for hp in [Vector3(1, 0, -5), Vector3(-1, 0, -5), Vector3(0, 0, -5)]:
		var uh := _u(hp)
		var pd := _u(LaserLock.push_dir(Vector3.ZERO, Vector3(0, 0, -1), hp))
		_s("push_dir", [uh[0], uh[1]], [pd[0], pd[1]])
	for pt in [Vector3(3, 0, -4), Vector3(0.001, 0, 0), Vector3(-6, 2, 8)]:
		var up := _u(pt)
		var ad := _u(LaserLock.aim_dir(Vector3.ZERO, pt, Vector3(0, 0, -1)))
		_s("aim_dir", [up[0], up[1]], [ad[0], ad[1]])
	var fs := float(jet.get("follow_speed", 12.0))
	for c in [[Vector3(0, 0, 0), Vector3(10, 0, 0), 0.1], [Vector3(0, 0, 0), Vector3(0.5, 3, 0.5), 0.1], [Vector3(2, 0, -3), Vector3(-4, 0, 5), 0.25]]:
		var uc := _u(c[0])
		var ut := _u(c[1])
		var f := _u(LaserLock.follow(c[0], c[1], c[2], jet))
		_s("follow", [uc[0], uc[1], ut[0], ut[1], c[2], fs], [f[0], f[1]])
	# Grand Recycleur : rouages vivants (model > rouages_vivants)
	var rv: Dictionary = data["grand_recycleur"].get("model", {}).get("rouages_vivants", {})
	for rpm in [0.0, 100.0, 200.0, 350.0, 600.0, 900.0, -400.0]:
		_s("spark_share", [rpm], [Rouages.spark_share(rpm, rv)])
		_s("blur_share", [rpm], [Rouages.blur_share(rpm, rv)])
		_s("stream_rate", [rpm], [Rouages.stream_rate(rpm, rv)])
	for c in [[0.0, 0.0], [60.0, 0.25], [600.0, 0.1], [600.0, 1.0], [-300.0, 0.3], [1234.0, 7.5]]:
		_s("angle_after", [c[0], c[1]], [Rouages.angle_after(c[0], c[1])])
	for i in [0, 1, 2, 3]:
		for n in [0, 1, 5, 17]:
			_s("spark_delay", [i, n], [Rouages.spark_delay(i, n, rv)])
	lines.append("inline const FScalar Scalars[] = {")
	lines.append_array(_scalar_lines)
	lines.append("};")
	lines.append("")


func _phases() -> void:
	lines.append("inline const FPhaseStep Phases[] = {")
	for boss_id in BOSSES:
		var b: Dictionary = data[boss_id]
		var fr: Array = b["phases"] if b.has("phases") else [float(b.get("phase2_at", 0.5))]
		var ph: RefCounted = BossPhases.new(fr)
		var max_h := float(b.get("health", 4000.0))
		var h := max_h
		var hits := [max_h * 0.1, max_h * 0.3, max_h * 0.05, 1.0, max_h * 0.2, max_h * 0.2, max_h * 0.5, max_h * 0.4, 50.0, max_h]
		for d in hits:
			var applied: float = ph.clamp_damage(h, max_h, d)
			h -= applied
			var reached: bool = ph.reached(h, max_h)
			if reached:
				ph.advance()
			lines.append("\t{\"%s\", %s, %s, %s, %d, %d, %s}," % [boss_id, _n(d), _n(applied), _n(h), int(ph.get("phase")),
					1 if reached else 0, _n(ph.next_threshold_hp(max_h))])
	lines.append("};")
	lines.append("")


func _stagger() -> void:
	lines.append("inline const FStaggerStep Stagger[] = {")
	var cfg: Dictionary = data.get("stagger", {})
	var coop := float((data.get("coop", {}) as Dictionary).get("stagger_per_extra_hero", 0.5))
	var script := [["hit", "normal", 0], ["hit", "finisher", 0], ["hit", "blade", 0], ["hit", "blade", 1], ["hit", "blade_ult", 1],
		["tick", "", 30], ["tick", "", 40], ["hit", "remparts", 0], ["hit", "braise", 0], ["hit", "inconnu", 0],
		["amount", "12.5", 0], ["amount", "-3", 0], ["tick_nodecay", "", 90], ["tick", "", 200],
		["hit", "reflect", 0], ["hit", "giant_reflect", 0], ["hit", "reflect_giant", 0], ["hit", "retour_marque", 0], ["hit", "detonation_braise", 0],
		["hit", "finisher", 0], ["tick", "", 1], ["hit", "finisher", 0], ["tick", "", 179], ["tick", "", 1], ["tick", "", 1], ["hit", "reflect_giant", 0]]
	for setup in [[1, 0.5], [2, coop], [4, coop]]:
		var g: RefCounted = BossStagger.new(cfg, setup[0], setup[1])
		for s in script:
			var op: String = s[0]
			var ret := 0
			var arg := 0.0
			var label := op
			if op == "hit":
				label = "hit:" + str(s[1])
				ret = 1 if g.add_hit(str(s[1]), s[2] == 1) else 0
			elif op == "amount":
				arg = float(s[1])
				ret = 1 if g.add_amount(arg) else 0
			else:
				arg = float(s[2])
				for i in int(s[2]):
					if g.tick(op == "tick"):
						ret += 1
			lines.append("\t{%d, %s, \"%s\", %s, %d, %d, %s, %d, %s}," % [setup[0], _n(setup[1]), label, _n(arg), s[2] if op == "hit" else 0,
					ret, _n(float(g.get("value"))), 1 if g.is_stunned() else 0, _n(g.taken_mult())])
	lines.append("};")
	lines.append("")


func _selector() -> void:
	lines.append("inline const FSelectStep Select[] = {")
	var sel_cfg: Dictionary = data.get("selection", {})
	for boss_id in BOSSES:
		var b: Dictionary = data[boss_id]
		var attacks := {}
		for k in (b["attacks"] as Dictionary).keys():
			if not str(k).begins_with("_"):
				attacks[k] = b["attacks"][k]
		var phase_count := (b["phases"] as Array).size() + 1 if b.has("phases") else 2
		var s: RefCounted = BossSelector.new(attacks, sel_cfg)
		for step in 420:
			s.tick()
			var phase := mini(1 + step / 140, phase_count)
			var dist := float((step * 37) % 260) / 10.0
			var ready: Array = s.ready_attacks(phase, dist)
			var wsum := 0.0
			for id in ready:
				wsum += float(s.weight_of(id))
			var rec := ""
			if not ready.is_empty() and step % 5 == 0:
				rec = str(ready[(step / 5) % ready.size()])
				s.record(rec)
			if step % 3 == 0 or rec != "":
				lines.append("\t{\"%s\", %d, %d, %s, \"%s\", %s, \"%s\"}," % [boss_id, step, phase, _n(dist), ",".join(ready), _n(wsum), rec])
	lines.append("};")
	lines.append("")


func _armor() -> void:
	lines.append("inline const FArmorStep Armor[] = {")
	var cfg: Dictionary = data["contremaitre"].get("armor", {})
	var max_h := float(data["contremaitre"].get("health", 6000.0))
	var a: RefCounted = BossArmor.new(cfg)
	var script := [["dmg", 100.0], ["tick", 10], ["dmg", 300.0], ["dmg", 400.0], ["tick", 1], ["dmg", 720.0], ["tick", 100],
		["dmg", 500.0], ["tick", 250], ["dmg", 300.0], ["tick", 60], ["dmg", 800.0], ["dmg", 900.0], ["dmg", 1000.0], ["dmg", 1000.0],
		["tick", 179], ["tick", 1], ["tick", 180], ["tick", 400], ["dmg", 0.0], ["dmg", -5.0]]
	for s in script:
		if s[0] == "dmg":
			a.record(float(s[1]), max_h)
		else:
			for i in int(s[1]):
				a.tick()
		lines.append("\t{\"%s\", %s, %d, %s}," % [s[0], _n(float(s[1])), int(a.get("tier")), _n(a.damage_mult())])
	lines.append("};")
	lines.append("inline constexpr double ArmorMaxHealth = %s;" % _n(max_h))
