extends Node
## Écrit les valeurs de référence du VRAI jeu Godot pour les modèles d'interface
## (Private/Tests/Golden/BSInterfaceGolden.h) : combat_hud_model (bande et chiffres de vie, traînée, pulsation, éclats,
## secondes de recharge, réglages bornés), boss_bar_model (marques de phase, remplissage d'entrée, chiffres romains),
## levelup_model et hud_model (rareté des cartes, verrou anti-clic, stick dans la bande de cartes), pvp_hud_model
## (horloge, prochain envoi, part du boss, curseur, motifs de refus, ligne de débordement, pastilles des joueurs,
## repères des héros), end_screen_model (titre qui tombe, flash d'or) et save_indicator_model (icône et messages).
## Lancer depuis la racine du dépôt :
##   godot --headless --path . unreal/tools/cloud-tests/modules/interface_golden.tscn -- <fichier de sortie>
##
## Les cas évitent les égalités exactes (seuil de bande, fin d'éclat, seconde ronde) : Unreal calcule en float et
## Godot en double, une égalité y bascule au dernier bit sans rien dire du jeu.
## Hors comparaison, exprès : le placement des chiffres de dégâts (number_layout.gd), qu'Unreal choisit au moindre
## coût avec plus de places (écart AAA V99), et les textes traduits du HUD (tr), écrits par FBSMenuTexts côté Unreal.

const CombatHud := preload("res://src/ui/combat_hud_model.gd")
const BossBar := preload("res://src/ui/boss_bar_model.gd")
const LevelUp := preload("res://src/ui/levelup_model.gd")
const HudModel := preload("res://src/ui/hud_model.gd")
const PvpHud := preload("res://src/ui/pvp/pvp_hud_model.gd")
const EndScreen := preload("res://src/ui/end_screen_model.gd")
const SaveIndicator := preload("res://src/ui/save_indicator_model.gd")

const RARITIES := ["commun", "rare", "super_rare", "epique", "legendaire", "unique", "inconnue", ""]
const REASONS := ["", "unknown", "locked", "cap", "full", "funds", "cooldown", "active", "pending", "confirm",
	"unconfirmed", "self", "nothing", "bizarre"]

var lines: PackedStringArray = []
var _scalars: PackedStringArray = []
var _steps: PackedStringArray = []
var _rng := 4242


func _ready() -> void:
	var out := "unreal/BestSlayer/Source/BestSlayer/Private/Tests/Golden/BSInterfaceGolden.h"
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		out = args[0]
	lines.append("#pragma once")
	lines.append("")
	lines.append("// Généré par unreal/tools/cloud-tests/modules/interface_golden.golden.gd avec Godot %s : ne pas modifier à la main." % Engine.get_version_info()["string"])
	lines.append("")
	lines.append("namespace BSInterfaceGolden")
	lines.append("{")
	lines.append("/** Fn(In, S) = Out (nombres) et SOut (texte). Dans Steps, les cas d'un même modèle se rejouent dans l'ordre ; Fn « …new » le recrée. */")
	lines.append("struct FCase { const char* Fn; const char* S; double In[10]; int NOut; double Out[10]; const char* SOut; };")
	lines.append("")
	_hud()
	_boss()
	_offer()
	_stick()
	_pvp()
	_end()
	_save()
	lines.append("inline const FCase Scalars[] = {")
	lines.append_array(_scalars)
	lines.append("};")
	lines.append("")
	lines.append("inline const FCase Steps[] = {")
	lines.append_array(_steps)
	lines.append("};")
	lines.append("}")
	var f := FileAccess.open(out, FileAccess.WRITE)
	f.store_string("\n".join(lines) + "\n")
	f.close()
	print("BSInterfaceGolden écrit : ", out, " (", _scalars.size(), " fonctions, ", _steps.size(), " pas)")
	get_tree().quit(0)


## Hasard reproductible du générateur (les cas, pas le jeu).
func _rand() -> float:
	_rng = (_rng * 1103515245 + 12345) & 0x7fffffff
	return float(_rng) / 2147483648.0


func _range(lo: float, hi: float) -> float:
	return lo + (hi - lo) * _rand()


## Valeur arrondie au millième (lisible dans le header), jamais à moins de `gap` d'un des `avoid`.
func _pick(lo: float, hi: float, avoid: Array = [], gap := 0.002) -> float:
	for _k in 50:
		var v := snappedf(_range(lo, hi), 0.001)
		var ok := true
		for a in avoid:
			if absf(v - float(a)) < gap:
				ok = false
		if ok:
			return v
	return snappedf(lo, 0.001)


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


static func _case(fn: String, s: String, ins: Array, outs: Array, sout: String) -> String:
	assert(ins.size() <= 10 and outs.size() <= 10)
	return "\t{%s, %s, {%s}, %d, {%s}, %s}," % [_q(fn), _q(s), _list(ins, 10), outs.size(), _list(outs, 10), _q(sout)]


func _s(fn: String, ins: Array, outs: Array, s := "", sout := "") -> void:
	_scalars.append(_case(fn, s, ins, outs, sout))


func _step(fn: String, ins: Array, outs: Array, s := "", sout := "") -> void:
	_steps.append(_case(fn, s, ins, outs, sout))


static func _b(v: bool) -> int:
	return 1 if v else 0


static func _csv(xs: Array) -> String:
	var o := PackedStringArray()
	for x in xs:
		o.append(_n(float(x)))
	return ",".join(o)


# --- HUD de combat (combat_hud_model.gd) ----------------------------------------------------------------

func _hud() -> void:
	for k in 400:
		var low := _pick(0.15, 0.4)
		var mid := _pick(low + 0.05, 0.8)
		var r := _pick(-0.1, 1.1, [low, mid, 0.0])
		_s("hud_band", [r, low, mid], [["high", "mid", "low"].find(CombatHud.hp_band(r, low, mid))])
		_s("hud_low_alert", [r, low], [_b(CombatHud.low_health_alert(r, low))])
	for k in 400:
		var mx := float(int(_range(40.0, 3000.0))) + (0.0 if k % 3 else snappedf(_range(0.01, 0.99), 0.01))
		var cur := snappedf(_range(-20.0, mx), 0.01)
		if k % 7 == 0:
			cur = float(int(cur))
		if absf(cur - roundf(cur)) < 0.005 and cur != roundf(cur):
			cur = roundf(cur) + 0.25
		var parts := CombatHud.hp_text(cur, mx).split(" / ")
		_s("hud_hp_shown", [cur, mx], [int(parts[0]), int(parts[1])])
	for k in 400:
		var hold := _pick(0.05, 0.4)
		var fade := _pick(0.1, 0.8)
		var cur := _pick(0.0, 1.0)
		var trail := _pick(cur - 0.2, minf(cur + 0.5, 1.0), [cur])
		var held := _pick(0.0, 0.8, [hold])
		var gap := _pick(0.0, 0.6)
		var dt := _pick(0.004, 0.05)
		_s("hud_trail", [trail, cur, gap, held, dt, hold, fade], [CombatHud.trail_step(trail, cur, gap, held, dt, hold, fade)])
	for k in 300:
		var period := _pick(0.3, 1.5)
		var lo := _pick(0.1, 0.4)
		var hi := _pick(lo, 0.9)
		var t := _pick(0.0, 6.0)
		_s("hud_pulse", [t, period, lo, hi], [CombatHud.pulse_alpha(t, period, lo, hi)])
	for k in 300:
		var dur := _pick(-0.2, 1.0, [0.0]) if k % 10 else 0.0
		var age := _pick(-0.3, 1.4, [0.0, dur])
		_s("hud_flash", [age, dur], [CombatHud.flash_alpha(age, dur)])
	for k in 300:
		var mn := _pick(0.0, 1.0)
		var left := _pick(-0.5, 12.0, [mn])
		if k % 5 == 0:
			left = float(int(left)) + 0.0002 if left > mn + 1.0 else left
		var txt := CombatHud.cooldown_text(left, mn)
		_s("hud_cooldown", [left, mn], [-1 if txt == "" else int(txt)])
	for k in 200:
		var lo := _pick(0.3, 0.8)
		var hi := _pick(lo + 0.1, 1.5)
		var v := _pick(0.0, 2.0)
		_s("hud_clamp", [v, lo, hi], [CombatHud.clamp_setting(v, lo, hi)])


# --- Barre de boss (boss_bar_model.gd) -----------------------------------------------------------------------

func _boss() -> void:
	var sets := [[0.66, 0.33], [0.5], [], [1.0, 0.0], [0.25, 0.75, 0.5], [0.7, 0.4, 1.2, -0.1, 0.2], [0.33, 0.66, 0.66], [0.999, 0.001]]
	for k in 30:
		var t: Array = []
		for j in 1 + k % 4:
			t.append(snappedf(_range(-0.2, 1.2), 0.01))
		sets.append(t)
	for t: Array in sets:
		var a: Array[float] = BossBar.phase_marker_anchors(t)
		var outs: Array = [a.size()]
		for x in a:
			outs.append(x)
		_s("boss_anchors", [], outs, _csv(t))
		for r in [0.0, 1.0, 0.5, 0.2, 0.9, 0.34, 0.6595, 0.668]:
			var avoid: Array = []
			for x in a:
				avoid.append(x + 0.0005)
			var ratio := float(r) if avoid.all(func(v: float) -> bool: return absf(v - float(r)) > 0.0001) else float(r) + 0.003
			_s("boss_markers", [ratio], [BossBar.markers_passed(ratio, t)], _csv(t))
	for k in 300:
		var fill := _pick(-0.5, 3.0, [0.0]) if k % 9 else 0.0
		var el := _pick(-0.5, 4.0, [0.0, fill])
		_s("boss_fill", [el, fill], [BossBar.fill_ratio(el, fill)])
	for n in range(1, 11):
		_s("boss_roman", [n], [], "", BossBar.roman(n))


# --- Cartes (levelup_model.gd, hud_model.gd) -----------------------------------------------------------------

func _offer() -> void:
	for r: String in RARITIES:
		_s("offer_rank", [], [LevelUp.rarity_rank(r)], r)
	for k in 60:
		var items: Array = []
		var ids: PackedStringArray = []
		for j in k % 6:
			var r: String = RARITIES[int(_range(0.0, float(RARITIES.size())))]
			items.append({"rarity": r})
			ids.append(r)
		_s("offer_best", [], [LevelUp.best_rarity_rank(items)], ",".join(ids))
	for k in 600:
		var mn := snappedf(_range(0.0, 1.0), 0.05)
		var quiet := snappedf(_range(0.0, 0.8), 0.05)
		var mx := snappedf(_range(mn, 2.5), 0.05)
		var opened := int(_range(0.0, 100000.0))
		var elapsed := int(_range(0.0, 3000.0))
		var since_press := int(_range(0.0, 1500.0))
		for edge in [int(mn * 1000.0), int(mx * 1000.0)]:
			if elapsed == edge:
				elapsed += 7
		if since_press == int(quiet * 1000.0):
			since_press += 7
		var now := opened + elapsed
		_s("offer_unlocked", [elapsed, since_press, mn, quiet, mx],
			[_b(HudModel.offer_unlocked(now, opened, now - since_press, mn, quiet, mx))])


func _stick() -> void:
	var cfg := GameData_offer_band()
	var configs: Array = [cfg, {"stick_deadzone": 0.6, "stick_rearm": 0.2, "stick_repeat_delay": 0.3, "stick_repeat_every": 0.15},
		{"stick_deadzone": 0.35, "stick_rearm": 0.35, "stick_repeat_delay": 0.55, "stick_repeat_every": 0.4}]
	for c: Dictionary in configs:
		_step("stick_new", [float(c.get("stick_deadzone", 0.5)), float(c.get("stick_rearm", 0.3)),
			float(c.get("stick_repeat_delay", 0.4)), float(c.get("stick_repeat_every", 0.25))], [])
		var state := {}
		var v := 0.0
		for k in 400:
			var dt := 0.0137 + 0.0041 * float(k % 5)
			# Gestes francs, tenus, relâchés, inversés, et une dérive lente qui frôle les seuils.
			match (k / 40) % 5:
				0: v = 0.9 if (k % 40) < 25 else 0.05
				1: v = -0.82 if (k % 12) < 8 else 0.12
				2: v = sin(float(k) * 0.21) * 0.95
				3: v = 0.7 if (k % 20) < 10 else -0.7
				_: v = _pick(-1.0, 1.0, [0.0, 0.3, -0.3, 0.5, -0.5, 0.6, -0.6, 0.2, -0.2, 0.35, -0.35])
			var r := LevelUp.stick_step(state, v, dt, c)
			_step("stick_step", [v, dt], [r])


## progression.json > offer_band, comme l'écran de cartes de Godot.
func GameData_offer_band() -> Dictionary:
	var d: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/progression.json"))
	return d.get("offer_band", {})


# --- HUD du Débordement (pvp_hud_model.gd) ----------------------------------------------------------------

func _pvp() -> void:
	for k in 200:
		var s := _pick(-30.0, 4000.0)
		if absf(s - roundf(s)) < 0.002:
			s += 0.25
		_s("pvp_clock", [s], [], "", PvpHud.clock_text(s))
	var kinds := ["pack", "elite", "boss", "fanal", "rancune", "brume"]
	for k in 400:
		var entries: Array = []
		var enc: PackedStringArray = []
		var now := snappedf(_range(0.0, 400.0), 0.5)
		var shared_unlock := snappedf(_range(0.0, 500.0), 0.5)
		for j in k % 6:
			var reason: String = REASONS[int(_range(0.0, float(REASONS.size())))] if k % 3 else "locked"
			var price := int(_range(1.0, 40.0))
			var unlock := shared_unlock if j % 2 == 0 else snappedf(_range(0.0, 500.0), 0.5)
			var kind: String = kinds[j % kinds.size()]
			entries.append({"reason": reason, "price": price, "kind": kind, "unlock_s": unlock})
			enc.append("%s:%d:%s:%s" % [reason, price, kind, _n(unlock)])
		var nx := PvpHud.next_cost(entries, now)
		_s("pvp_next", [now], [_b(not nx.is_empty()), int(nx.get("price", 0)), float(nx.get("wait_s", 0.0)),
			float(nx.get("unlock_s", 0.0)), PvpHud.wait_ratio(nx)], ";".join(enc), str(nx.get("kind", "")))
	for k in 200:
		var mine := _pick(-50.0, 900.0) if k % 6 else 0.0
		var theirs := _pick(-50.0, 900.0) if k % 4 else 0.0
		_s("pvp_share", [mine, theirs], [PvpHud.boss_share(mine, theirs)])
	for i in range(-3, 9):
		for step in [-7, -1, 0, 1, 2, 9]:
			for count in [0, 1, 3, 5]:
				_s("pvp_cycle", [i, step, count], [PvpHud.cycle(i, step, count)])
	for r: String in REASONS:
		var key := PvpHud.reason_key(r)
		_s("pvp_reason", [], [], r, key.trim_prefix("pvp.refuse."))
		var tag := PvpHud.reason_tag_key(r)
		_s("pvp_reason_tag", [], [], r, tag.trim_prefix("pvp.tag."))
		for k in 6:
			var now := _pick(0.0, 300.0)
			var unlock := _pick(0.0, 300.0, [now])
			var cd := _pick(-3.0, 20.0)
			_s("pvp_reason_wait", [now, unlock, cd], [PvpHud.reason_wait({"reason": r, "unlock_s": unlock, "cooldown_left": cd}, now)], r)
	for k in 300:
		var now := _pick(0.0, 200.0)
		var rearm := _pick(0.0, 20.0)
		var last := _pick(-30.0, now, [now - rearm])
		_s("pvp_overflow", [_b(k % 2 == 0), _b(k % 3 == 0), now, last, rearm],
			[_b(PvpHud.overflow_line_due(k % 2 == 0, k % 3 == 0, now, last, rearm))])
	for k in 200:
		var ws: Array = []
		for j in k % 5:
			ws.append(snappedf(_range(20.0, 160.0), 0.5))
		var rect := Rect2(snappedf(_range(0.0, 900.0), 0.5), snappedf(_range(0.0, 200.0), 0.5), snappedf(_range(40.0, 600.0), 0.5), snappedf(_range(10.0, 50.0), 0.5))
		var gap := snappedf(_range(0.0, 12.0), 0.5)
		var right := k % 2 == 1
		var out: Array[Rect2] = PvpHud.players_layout(ws, rect, right, gap)
		var outs: Array = [out.size()]
		for j in mini(out.size(), 4):
			outs.append(out[j].position.x)
			outs.append(out[j].size.x)
		_s("pvp_layout", [rect.position.x, rect.position.y, rect.size.x, rect.size.y, _b(right), gap], outs, _csv(ws))
	for k in 200:
		var vw := _pick(800.0, 2600.0)
		var pad := _pick(0.0, 40.0)
		var total := _pick(20.0, 3000.0) if k % 8 else _pick(vw, vw + 400.0)
		var cx := _pick(-300.0, vw + 300.0)
		_s("pvp_marker_left", [cx, total, vw, pad], [PvpHud.marker_left(cx, total, vw, pad)])
		var vh := _pick(500.0, 1500.0)
		var half := _pick(5.0, 60.0)
		var sb := _pick(0.0, vh) if k % 6 else _pick(vh, vh + 200.0)
		var y := _pick(-200.0, vh + 200.0)
		_s("pvp_marker_y", [y, half, sb, vh, pad], [PvpHud.marker_y(y, half, sb, vh, pad)])


# --- Écran de fin (end_screen_model.gd) ------------------------------------------------------------------------

func _end() -> void:
	for k in 300:
		var start := _pick(0.0, 2.0)
		var dur := _pick(0.05, 1.5) if k % 10 else 0.0
		var from := _pick(0.5, 3.0)
		var t := _pick(-0.5, 4.0, [start, start + dur])
		_s("end_slam", [t, start, dur, from], [EndScreen.slam_scale(t, start, dur, from)])
		var at := _pick(0.0, 2.0)
		var fd := _pick(0.05, 1.5) if k % 10 else 0.0
		var ft := _pick(-0.5, 4.0, [at, at + fd])
		_s("end_flash", [ft, at, fd], [EndScreen.flash(ft, at, fd)])


# --- Indicateur de sauvegarde (save_indicator_model.gd) ---------------------------------------------------------

func _save() -> void:
	var m: RefCounted = SaveIndicator.new()
	_step("save_new", [], [])
	var texts := ["note_a", "note_b", "note_b", "", "note_c", "   ", "note_a"]
	for k in 600:
		var op := k % 11
		if op == 0 or op == 6:
			m.on_saved("test")
			_step("save_saved", [], [m.icon_alpha(), m.message_alpha()], "", m.message())
		elif op == 3 or op == 8:
			var t: String = texts[(k / 11) % texts.size()]
			m.on_notice(t)
			_step("save_say", [], [m.icon_alpha(), m.message_alpha()], t, m.message())
		else:
			var dt := 0.0731 + 0.0213 * float(k % 7) + (0.91 if k % 37 == 0 else 0.0)
			m.tick(dt)
			_step("save_tick", [dt], [m.icon_alpha(), m.message_alpha()], "", m.message())
