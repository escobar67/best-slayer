extends Node
## Écrit les valeurs de référence du VRAI jeu Godot pour ce que le joueur lit et voit bouger
## (Private/Tests/Golden/BSLectureGolden.h) : codes de graine partageables (seed_code.gd) et champ de graine du
## lancement (launch_model.gd > parse_seed), choix des clips d'animation des ennemis et des boss
## (enemy_animator.gd > clip_for, boss_model.gd > clip_for, hit_allowed), cadence de course (hero_animator.gd), et
## regroupement et plafond des chiffres de dégâts (damage_number_model.gd).
## Lancer depuis la racine du dépôt :
##   godot --headless --path . unreal/tools/cloud-tests/modules/lecture_golden.tscn -- <fichier de sortie>
##
## Les graines sont des entiers 64 bits : elles passent en texte (S, SOut), jamais en double.

const SeedCode := preload("res://src/core/seed_code.gd")
const Launch := preload("res://src/core/launch_model.gd")
const EnemyAnimator := preload("res://src/gameplay/enemies/enemy_animator.gd")
const BossModel := preload("res://src/gameplay/bosses/boss_model.gd")
const HeroAnimator := preload("res://src/gameplay/player/hero_animator.gd")
const DamageNumbers := preload("res://src/core/feedback/damage_number_model.gd")

const ENEMY_PHASES := ["spawn", "move", "windup", "active", "recover", "stunned", "dead"]
const BOSS_STATES := ["intro", "choose", "windup", "active", "recover", "transition", "stunned", "reposition"]

var lines: PackedStringArray = []
var _scalars: PackedStringArray = []
var _steps: PackedStringArray = []
var _rng := 9091


func _ready() -> void:
	var out := "unreal/BestSlayer/Source/BestSlayer/Private/Tests/Golden/BSLectureGolden.h"
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		out = args[0]
	lines.append("#pragma once")
	lines.append("")
	lines.append("// Généré par unreal/tools/cloud-tests/modules/lecture_golden.golden.gd avec Godot %s : ne pas modifier à la main." % Engine.get_version_info()["string"])
	lines.append("")
	lines.append("namespace BSLectureGolden")
	lines.append("{")
	lines.append("/** Fn(In, S) = Out (nombres) et SOut (texte). Dans Steps, les cas d'un même modèle se rejouent dans l'ordre ; Fn « …new » le recrée. */")
	lines.append("struct FCase { const char* Fn; const char* S; double In[10]; int NOut; double Out[10]; const char* SOut; };")
	lines.append("/** Seuils de Godot : enemy_animator.gd et boss_model.gd > MOVE_THRESHOLD, hero_animator.gd > RUN_SPEED_REF. */")
	lines.append("inline constexpr double EnemyMoveThreshold = %s;" % _n(EnemyAnimator.MOVE_THRESHOLD))
	lines.append("inline constexpr double BossMoveThreshold = %s;" % _n(BossModel.MOVE_THRESHOLD))
	lines.append("inline constexpr double RunSpeedRef = %s;" % _n(HeroAnimator.RUN_SPEED_REF))
	lines.append("")
	_seeds()
	_enemy_clips()
	_boss_clips()
	_run_rate()
	_cap()
	_merge()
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
	print("BSLectureGolden écrit : ", out, " (", _scalars.size(), " fonctions, ", _steps.size(), " pas)")
	get_tree().quit(0)


## Hasard reproductible du générateur (les cas, pas le jeu).
func _rand() -> float:
	_rng = (_rng * 1103515245 + 12345) & 0x7fffffff
	return float(_rng) / 2147483648.0


func _int(lo: int, hi: int) -> int:
	return lo + int(_rand() * float(hi - lo))


## Entier 64 bits quelconque, négatifs compris.
func _i64() -> int:
	var v := 0
	for k in 4:
		v = (v << 16) | (_int(0, 65536) & 0xffff)
	return v


static func _n(v: float) -> String:
	if is_inf(v):
		return "1e300" if v > 0.0 else "-1e300"
	var s := "%.10f" % v
	if s.find(".") >= 0:
		s = s.rstrip("0").rstrip(".")
	if s == "-0":
		s = "0"
	return s


## Littéral de chaîne C++ : UTF-8 tel quel, échappements des contrôles.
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


static func _case(fn: String, s: String, ins: Array, outs: Array, sout: String) -> String:
	assert(ins.size() <= 10 and outs.size() <= 10)
	return "\t{%s, %s, {%s}, %d, {%s}, %s}," % [_q(fn), _q(s), _list(ins, 10), outs.size(), _list(outs, 10), _q(sout)]


func _s(fn: String, ins: Array, outs: Array, s := "", sout := "") -> void:
	_scalars.append(_case(fn, s, ins, outs, sout))


func _step(fn: String, ins: Array, outs: Array, s := "", sout := "") -> void:
	_steps.append(_case(fn, s, ins, outs, sout))


static func _b(v: bool) -> int:
	return 1 if v else 0


# --- Graines ---------------------------------------------------------------------------------------------------

func _seeds() -> void:
	var masters: Array = [0, 1, -1, 42, 8593334250505234209, -4611686018427387904, 9223372036854775807, -9223372036854775807 - 1,
		123456789, 31, 32, 1 << 60, -1152921504606846976]
	for k in 300:
		masters.append(_i64())
	for m: int in masters:
		var code := SeedCode.encode(m)
		_s("seed_encode", [], [], str(m), code)
		_parse(code)
	# Codes recopiés : minuscules, espaces, O/I/L pour 0/1, une lettre changée, un caractère de moins ou de plus
	for k in 300:
		var code := SeedCode.encode(masters[k % masters.size()])
		match k % 9:
			0: code = code.to_lower()
			1: code = code.replace("-", " ")
			2: code = code.replace("-", "")
			3: code = code.replace("0", "O").replace("1", "I")
			4: code = code.replace("1", "l")
			5:
				var at := 3 + _int(0, code.length() - 3)
				code = code.substr(0, at) + "ABCDEFGHJKMNPQRSTVWXYZ0123456789"[_int(0, 32)] + code.substr(at + 1)
			6: code = code.substr(0, code.length() - 1)
			7: code = code + "7"
			_: code = "  " + code + "\t"
		_parse(code)
	var words := ["", " ", "\t \t", "graine", "Graine", "GRAINE", "  graine  ", "fonderie-2", "BS", "bs", "BS-", "bs 12",
		"BSA", "BSXYZ", "BS0000000000000", "BS00000000000000", "BS-0000-0000", "Fantassin vs Sévère", "été", "œuvre", "naïve",
		"ü", "ß", "日本", "🔥", "a🔥b", "-", "--", "12345", "0", "-1", "9223372036854775807", "x", "\ngraine\n", "\rgraine",
		"graine\u00a0", "Best Slayer", "Les Cendres de la Faille", "z", "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"]
	for w: String in words:
		_parse(w)
	for k in 200:
		var w := ""
		for j in 1 + _int(0, 14):
			w += "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_é"[_int(0, 66)]
		_parse(w)


func _parse(text: String) -> void:
	var r: Dictionary = Launch.parse_seed(text)
	_s("seed_parse", [_b(bool(r["ok"]))], [_b(bool(r["ok"]))], text, str(int(r["seed"])))


# --- Clips des ennemis et des boss ----------------------------------------------------------------------------

func _enemy_clips() -> void:
	var th := EnemyAnimator.MOVE_THRESHOLD
	for p in ENEMY_PHASES.size():
		_s("enemy_hit_allowed", [p], [_b(EnemyAnimator.hit_allowed(p))], ENEMY_PHASES[p])
		for speed: float in [0.0, th - 0.05, th + 0.05, 3.2]:
			for playing: String in ["", "idle", "move", "attack_windup", "attack", "hit", "death"]:
				_s("enemy_clip", [p, speed], [], playing, EnemyAnimator.clip_for(p, speed, playing))


func _boss_clips() -> void:
	var th := BossModel.MOVE_THRESHOLD
	var sets: Array = [
		["idle"], [], ["idle", "move"], ["intro", "idle", "move", "windup", "attack", "recover", "phase", "stunned"],
		["idle", "move", "windup_slam", "attack_slam", "attack", "recover"], ["idle", "attack_charge", "windup_charge", "stunned"],
		["move", "attack"], ["idle", "windup", "attack_slam", "phase"], ["intro"]]
	for s in BOSS_STATES.size():
		_s("boss_hit_allowed", [s], [_b(BossModel.hit_allowed(s))], BOSS_STATES[s])
	for s in BOSS_STATES.size():
		for has: Array in sets:
			for attack: String in ["slam", "charge", ""]:
				for speed: float in [0.0, th + 0.1]:
					for playing: String in ["", "windup_slam", "windup", "attack_slam", "attack", "idle", "attack_charge"]:
						for done in [false, true]:
							var clip := BossModel.clip_for(s, attack, speed, has, playing, done)
							_s("boss_clip", [s, speed, _b(done)], [], "%s|%s|%s" % [attack, playing, ",".join(has)], clip)


func _run_rate() -> void:
	for k in 60:
		var v := snappedf(_rand() * 14.0, 0.001)
		_s("run_rate", [v], [clampf(v / HeroAnimator.RUN_SPEED_REF, 0.6, 1.6)])


# --- Chiffres de dégâts ---------------------------------------------------------------------------------------

func _cap() -> void:
	for k in 300:
		var live: Array = []
		var enc := PackedStringArray()
		for j in _int(0, 8):
			var a := float(_int(1, 300)) + (0.25 if j % 2 else 0.0)
			live.append(a)
			enc.append(_n(a))
		var mx := _int(0, 7)
		var amount := float(_int(1, 320)) + 0.25 * float(k % 3)
		if k % 11 == 0 and not live.is_empty():
			amount = live.min()
		var slot := DamageNumbers.cap_slot(live, amount, mx)
		_s("number_cap", [amount, mx], [slot], ",".join(enc))


func _merge() -> void:
	for cfg: Array in [[0.25, 0.0, 0.0], [0.25, 0.6, 0.6], [0.4, 1.0, 0.0], [0.15, 0.0, 0.5], [0.25, 0.6, 0.0]]:
		var m: RefCounted = DamageNumbers.new(cfg[0], cfg[1], cfg[2])
		_step("number_new", cfg, [])
		var now := 0.0
		for k in 300:
			now += [0.03, 0.07, 0.11, 0.19, 0.31, 0.53, 0.017][(k * 7 + k / 5) % 7] + 0.0013
			var target: int = [1, 1, 2, 1, 3, 2, 1][k % 7]
			var amount := float(_int(1, 90)) + 0.25
			var crit := k % 9 == 0
			var r: Dictionary = m.add(target, now, amount, crit)
			_step("number_add", [target, now, amount, _b(crit)], [_b(bool(r["merge"])), roundi(float(r["total"])), int(r["hits"]), _b(bool(r["crit"]))])
