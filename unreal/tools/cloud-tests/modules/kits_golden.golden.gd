extends Node
## Écrit les valeurs de référence du VRAI jeu Godot pour les règles pures des kits des héros et des effets d'objets
## (Private/Tests/Golden/BSKitsGolden.h) : hero_kit.gd (Acier résonant, Blindage réactif, Parade parfaite, Mesure
## d'avance, Second souffle, éventail des lames du Fantassin), hero_moves.gd (charge, garde frontale, Éventail de
## Sévère), kit_bolts.gd (éventails de tirs), hero_flinch.gd (recul du héros touché) et item_behaviors.gd (onde
## tranchante, onde vitale, carapace, Égide, éventail de lames).
## Exprès hors comparaison : ItemBehaviors.is_effect_tag. Unreal nourrit les effets d'objets par étiquette de coup
## (BSItemFeed), Godot ne les appelle que depuis la mêlée : les deux listes diffèrent sans que le jeu diffère.
## Lancer depuis la racine du dépôt :
##   godot --headless --path . unreal/tools/cloud-tests/modules/kits_golden.tscn -- <fichier de sortie>
##
## Les vecteurs sont écrits dans les axes d'Unreal : Godot (x, y, z) → Unreal (−z, x, y).

const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")
const HeroMoves := preload("res://src/gameplay/player/hero_moves.gd")
const KitBolts := preload("res://src/gameplay/player/kit_bolts.gd")
const HeroFlinch := preload("res://src/gameplay/player/hero_flinch.gd")
const ItemBehaviors := preload("res://src/gameplay/items/item_behaviors.gd")

var lines: PackedStringArray = []
var _cases: PackedStringArray = []
var _rng := 4242


func _ready() -> void:
	var out := "unreal/BestSlayer/Source/BestSlayer/Private/Tests/Golden/BSKitsGolden.h"
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		out = args[0]
	lines.append("#pragma once")
	lines.append("")
	lines.append("// Généré par unreal/tools/cloud-tests/modules/kits_golden.golden.gd avec Godot %s : ne pas modifier à la main." % Engine.get_version_info()["string"])
	lines.append("")
	lines.append("namespace BSKitsGolden")
	lines.append("{")
	lines.append("/** Fn(In, S) = Out[0..NOut) et SOut. Vecteurs dans les axes d'Unreal. */")
	lines.append("struct FCase { const char* Fn; const char* S; double In[12]; int NOut; double Out[24]; const char* SOut; };")
	lines.append("")
	_hero_kit()
	_moves()
	_bolts()
	_flinch()
	_items()
	lines.append("inline const FCase Cases[] = {")
	lines.append_array(_cases)
	lines.append("};")
	lines.append("}")
	var f := FileAccess.open(out, FileAccess.WRITE)
	f.store_string("\n".join(lines) + "\n")
	f.close()
	print("BSKitsGolden écrit : ", out, " (", _cases.size(), " cas)")
	get_tree().quit(0)


# --- Cas --------------------------------------------------------------------------------------------------------------

func _hero_kit() -> void:
	for i in 120:
		var b := _r(-20.0, 200.0)
		var per := _r(0.0, 0.01)
		var cap := _r(0.1, 0.6)
		var scale: float = [0.5, 1.0, 1.0, 1.3, 2.0][i % 5]
		_add("armor_power", [b, per, cap, scale], [HeroKit.armor_power(b, per, cap, scale)])
	for i in 120:
		var cur := _r(0.0, 45.0)
		var step := _r(0.0, 6.0)
		var cap := _r(5.0, 30.0)
		var level: float = [0.0, 0.5, 1.0, 2.0, -1.0, 1.5][i % 6]
		_add("guard_armor_after", [cur, step, cap, level], [HeroKit.guard_armor_after(cur, step, cap, level)])
	for i in 80:
		var el := _r(-0.1, 0.4)
		var win: float = [0.0, 0.17, 0.25, -0.1][i % 4]
		var soft := i % 3 == 0
		_add("is_perfect_guard", [el, win, 1.0 if soft else 0.0], [_b(HeroKit.is_perfect_guard(el, win, soft))])
	for i in 120:
		var left := _r(0.0, 8.0)
		var cut := _r(-1.0, 3.0)
		var fl := _r(-0.5, 2.0)
		_add("cooldown_after_cut", [left, cut, fl], [HeroKit.cooldown_after_cut(left, cut, fl)])
	for i in 120:
		var dmg := _r(-10.0, 120.0)
		var ratio := _r(0.0, 1.0)
		var cap_left := _r(-5.0, 60.0)
		var missing := _r(-5.0, 150.0)
		_add("riposte_heal", [dmg, ratio, cap_left, missing], [HeroKit.riposte_heal(dmg, ratio, cap_left, missing)])
	for total in range(0, 14):
		for sm in [[22.0, 75.0], [30.0, 40.0], [12.5, 90.0], [45.0, 60.0]]:
			_add("blade_fan_step", [total, sm[0], sm[1]], [rad_to_deg(HeroKit.blade_fan_step(total, sm[0], sm[1]))])
	for index in range(-1, 12):
		for step in [0.0, 15.0, 22.0]:
			# Godot prend l'écart en radians ; Unreal en degrés : même calcul, unité différente.
			_add("blade_fan_offset", [index, step], [rad_to_deg(HeroKit.blade_fan_offset(index, deg_to_rad(step)))])


func _moves() -> void:
	for i in 150:
		var mn: int = [0, 18, 12, 30, 24][i % 5]
		var full: int = mn + [36, 0, -4, 20, 1][(i / 5) % 5]
		var ticks := _int(-5, 90)
		_add("charge_ratio", [ticks, mn, full], [HeroMoves.charge_ratio(ticks, mn, full)])
	var done := 0
	while done < 200:
		var hero := Vector3(_r(-10, 10), _r(0, 2), _r(-10, 10))
		var yaw := _r(-PI, PI)
		var facing := Vector3(sin(yaw), _r(-0.5, 0.5), cos(yaw)) * _r(0.2, 2.0)
		var from := hero + Vector3(_r(-8, 8), _r(-2, 3), _r(-8, 8))
		if done % 25 == 0:
			from = hero + Vector3(0.0, 1.0, 0.0)  # source sur le héros : rien de bloqué
		var half: float = [30.0, 60.0, 75.0, 90.0][done % 4]
		var block := _r(-0.2, 1.2)
		var to_src := Vector3(from.x - hero.x, 0.0, from.z - hero.z)
		var flat := Vector3(facing.x, 0.0, facing.z)
		if to_src.length() > 0.01 and flat.length() > 0.01:
			var ang := rad_to_deg(flat.normalized().angle_to(to_src.normalized()))
			if absf(ang - half) < 0.05:
				continue  # pas de cas pile sur le bord de la garde (float contre double)
		var u_h := _u(hero)
		var u_f := _u(facing)
		var u_s := _u(from)
		_add("front_block", u_h + u_f + u_s + [half, block],
				[HeroMoves.front_block_multiplier(hero, facing, from, half, block)])
		done += 1
	for base in [1, 2, 3]:
		for per in [-1, 0, 1, 2, 3]:
			for mx in [-1, 2, 5, 7]:
				for bonus in [-2, 0, 1, 3, 6, 11]:
					var c := {"base_projectiles": base}
					if per >= 0:
						c["bonus_per_projectile"] = per
					if mx > 0:
						c["max_projectiles"] = mx
					_add("fan_count", [base, per, mx, bonus], [HeroMoves.fan_count(c, bonus)])


func _bolts() -> void:
	for count in range(-1, 10):
		for sm in [[12.0, 50.0], [20.0, 35.0], [8.0, 100.0]]:
			_add("fan_spread", [count, sm[0], sm[1]], [KitBolts.fan_spread(count, sm[0], sm[1])])
	var fwds := [Vector3(0, 0, -1), Vector3(1, 0.4, 0), Vector3(-0.3, -0.2, 0.8), Vector3(0, 1, 0), Vector3(2, 0, 2)]
	for fwd: Vector3 in fwds:
		for count in [0, 1, 2, 3, 5, 7]:
			for spread in [0.0, 24.0, 60.0, 135.0]:
				var dirs := KitBolts.fan(fwd, count, spread)
				var flat: Array = []
				for d: Vector3 in dirs:
					flat.append_array(_u(d))
				_add("bolts_fan", _u(fwd) + [count, spread], flat)


func _flinch() -> void:
	for i in 160:
		var rise := _r(0.01, 0.12)
		var decay := _r(0.05, 0.5)
		var t := _r(-0.05, 0.7)
		if absf(t - rise) < 0.001 or absf(t - rise - decay) < 0.001:
			continue
		_add("flinch_envelope", [t, rise, decay], [HeroFlinch.envelope(t, rise, decay)])


func _items() -> void:
	for i in 150:
		var counter := _int(0, 8)
		var hits := _int(-3, 20)
		var needed: int = [0, 1, 3, 5, 8, -2][i % 6]
		var r: Array = ItemBehaviors.wave_step(counter, hits, needed)
		_add("wave_step", [counter, hits, needed], [r[0], r[1]])
	for i in 200:
		var mx: float = [0.0, 100.0, 250.0, 80.0][i % 4]
		var thr := _r(0.1, 0.6)
		var before := _r(-10.0, 260.0)
		var after := before - _r(-5.0, 120.0)
		var line := mx * thr
		if absf(before - line) < 0.01 or absf(after - line) < 0.01:
			continue
		var tick := _int(0, 100)
		var ready := _int(0, 100)
		_add("nova_triggers", [before, after, mx, thr, tick, ready],
				[_b(ItemBehaviors.nova_triggers(before, after, mx, thr, tick, ready))])
	for i in 100:
		var rec := _r(-20.0, 150.0)
		var ratio := _r(0.0, 0.8)
		var flat := _r(0.0, 15.0)
		var stacks := _int(-1, 5)
		_add("thorns", [rec, ratio, flat, stacks], [ItemBehaviors.thorns_damage(rec, ratio, flat, stacks)])
	for i in 160:
		var dmg := _r(-10.0, 80.0)
		var ward := _r(-5.0, 60.0)
		var tick := _int(0, 100)
		var end_tick := _int(0, 100)
		var r: Array = ItemBehaviors.ward_absorb(dmg, ward, tick, end_tick)
		_add("ward_absorb", [dmg, ward, tick, end_tick], [r[0], r[1]])
	var fwds := [Vector3(0, 0, -1), Vector3(1, 0.4, 0), Vector3(-0.3, -0.2, 0.8), Vector3(0, 1, 0), Vector3(2, 0, 2)]
	for fwd: Vector3 in fwds:
		for count in [0, 1, 2, 3, 5]:
			for spread in [0.0, 15.0, 30.0, 50.0]:
				var dirs := ItemBehaviors.fan_dirs(fwd, count, spread)
				var flat: Array = []
				for d: Vector3 in dirs:
					flat.append_array(_u(d))
				_add("fan_dirs", _u(fwd) + [count, spread], flat)


# --- Écriture ---------------------------------------------------------------------------------------------------------

func _add(fn: String, ins: Array, outs: Array, s := "") -> void:
	_cases.append("\t{%s, %s, {%s}, %d, {%s}, \"\"}," % [_q(fn), _q(s), _list(ins, 12), outs.size(), _list(outs, 24)])


## Hasard reproductible du générateur (les cas, pas le jeu), arrondi au millième : la valeur écrite est celle calculée.
func _r(lo: float, hi: float) -> float:
	_rng = (_rng * 1103515245 + 12345) & 0x7fffffff
	return snappedf(lo + (hi - lo) * float(_rng) / 2147483648.0, 0.001)


func _int(lo: int, hi: int) -> int:
	_rng = (_rng * 1103515245 + 12345) & 0x7fffffff
	return lo + int(float(_rng) / 2147483648.0 * float(hi - lo))


static func _b(v: bool) -> float:
	return 1.0 if v else 0.0


## Godot (x, y, z) → Unreal [X, Y, Z]
static func _u(v: Vector3) -> Array:
	return [-v.z, v.x, v.y]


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
	var o := s.replace("\\", "\\\\").replace("\"", "\\\"").replace("\n", "\\n").replace("\t", "\\t").replace("\r", "\\r")
	return "\"" + o + "\""


static func _list(xs: Array, size: int) -> String:
	var o := PackedStringArray()
	for x in xs:
		o.append(_n(float(x)))
	while o.size() < size:
		o.append("0")
	return ", ".join(o)
