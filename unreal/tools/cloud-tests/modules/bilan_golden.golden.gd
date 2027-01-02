extends Node
## Écrit les valeurs de référence du VRAI jeu Godot pour le bilan de fin de partie et ce qui l'entoure
## (Private/Tests/Golden/BSBilanGolden.h) : d'où viennent les dégâts et quels objets ont décidé de la partie
## (end_recap_model.gd, avec le vrai bloc hud.json > end_recap et de vrais objets de loot_items.json), sources compactes
## (end_screen_model.gd), boss final tiré de la graine
## (wave_manager.gd > final_boss_for) et cadrage du boss à son entrée (boss_focus.gd : champ, lacet et tangage, rattrapage).
## Exprès hors comparaison : les textes (nombres groupés, pourcentages), qui suivent la langue et la typographie de
## chaque jeu (Godot sans tête écrit en anglais ; Unreal sépare les milliers par une espace insécable).
## Lancer depuis la racine du dépôt :
##   godot --headless --path . unreal/tools/cloud-tests/modules/bilan_golden.tscn -- <fichier de sortie>
##
## Les graines sont des entiers 64 bits : elles passent en texte, jamais en double. Positions en centimètres et angles en
## degrés dans les axes d'Unreal : Godot (x, y, z) m → Unreal (−z, x, y) × 100 ; lacet Unreal = −lacet Godot.

const Recap := preload("res://src/ui/end_recap_model.gd")
const EndScreen := preload("res://src/ui/end_screen_model.gd")
const WaveManager := preload("res://src/gameplay/waves/wave_manager.gd")
const BossFocus := preload("res://src/gameplay/camera/boss_focus.gd")

var lines: PackedStringArray = []
var _cases: PackedStringArray = []
var _rng := 5150
var _cfg: Dictionary
var _items: Array = []
var _tags: Array = []


func _ready() -> void:
	var out := "unreal/BestSlayer/Source/BestSlayer/Private/Tests/Golden/BSBilanGolden.h"
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		out = args[0]
	_cfg = (_json("res://assets/data/hud.json")["end_recap"] as Dictionary)
	_items = (_json("res://assets/data/loot_items.json")["items"] as Array)
	for piece: String in _cfg["pieces"]:
		_tags.append_array(_cfg["pieces"][piece])
	_tags.append_array((_cfg["item_tags"] as Dictionary).keys())
	_tags.append_array(["area", "mystere", "", "Combo", "blade "])
	lines.append("#pragma once")
	lines.append("")
	lines.append("// Généré par unreal/tools/cloud-tests/modules/bilan_golden.golden.gd avec Godot %s : ne pas modifier à la main." % Engine.get_version_info()["string"])
	lines.append("")
	lines.append("namespace BSBilanGolden")
	lines.append("{")
	lines.append("/**")
	lines.append(" * Fn(In, S) = Out[0..NOut) et SOut. Bilan : S = « étiquette=dégâts,… | id,… (objets ramassés) », In = plafonds")
	lines.append(" * (max_sources, max_items, min_item_share) ; SOut = « clé:dégâts:rareté;… » ou « id:nombre:rareté;… », Out = parts.")
	lines.append(" */")
	lines.append("struct FCase { const char* Fn; const char* S; double In[8]; int NOut; double Out[12]; const char* SOut; };")
	lines.append("/** Objets de loot_items.json tels que Godot les lit (rareté par défaut « commun »). */")
	lines.append("struct FItem { const char* Id; const char* Rarity; const char* Special; const char* Kit; };")
	lines.append("inline const FItem Items[] = {")
	for it: Dictionary in _items:
		lines.append("\t{%s, %s, %s, %s}," % [_q(str(it["id"])), _q(str(it.get("rarity", "commun"))), _q(str(it.get("special", ""))),
				_q(str(it.get("kit", "")))])
	lines.append("};")
	lines.append("")
	_classify()
	_recap()
	_final_boss()
	_focus()
	lines.append("inline const FCase Cases[] = {")
	lines.append_array(_cases)
	lines.append("};")
	lines.append("}")
	var f := FileAccess.open(out, FileAccess.WRITE)
	f.store_string("\n".join(lines) + "\n")
	f.close()
	print("BSBilanGolden écrit : ", out, " (", _cases.size(), " cas)")
	get_tree().quit(0)


# --- Cas --------------------------------------------------------------------------------------------------------------

func _classify() -> void:
	for tag: String in _tags:
		_add("recap_classify", [], [], tag, Recap.classify(tag, _cfg))


func _recap() -> void:
	var done := 0
	while done < 900:
		var cfg := _cfg.duplicate(true)
		cfg["max_sources"] = [6, 6, 1, 2, 3, 4][done % 6]
		cfg["max_items"] = [3, 3, 0, 1, 5][done % 5]
		cfg["min_item_share"] = [0.05, 0.05, 0.2, 0.0][done % 4]
		# Dégâts : quelques étiquettes, parfois nulles ou négatives (coup absorbé)
		var by_tag := {}
		var parts := PackedStringArray()
		for k in _int(0, 10):
			var tag: String = _tags[_int(0, _tags.size())]
			if by_tag.has(tag):
				continue
			var dealt := _int(-50, 5000) if _int(0, 6) > 0 else 0
			if _int(0, 5) == 0:
				dealt = _int(0, 4) * 250   # égalités de dégâts entre pièces
			by_tag[tag] = dealt
			parts.append("%s=%d" % [tag, dealt])
		# Objets : de vrais objets, doublons compris (exemplaires)
		var picked: Array = []
		var ids := PackedStringArray()
		for k in _int(0, 9):
			var item: Dictionary = _items[_int(0, _items.size())]
			if _int(0, 3) == 0 and not picked.is_empty():
				item = picked[_int(0, picked.size())]
			picked.append(item)
			ids.append(str(item["id"]))
		if _near_threshold(by_tag, cfg, picked):
			continue
		var s := ",".join(parts) + "|" + ",".join(ids)
		var ins := [cfg["max_sources"], cfg["max_items"], cfg["min_item_share"]]
		var rows: Array = Recap.sources(by_tag, cfg, {}, picked)
		var so := PackedStringArray()
		var shares: Array = []
		for r: Dictionary in rows:
			so.append("%s:%d:%s" % [r["key"], int(r["damage"]), r["rarity"]])
			shares.append(r["share"])
		_add("recap_sources", ins, shares, s, ";".join(so))
		var items: Array = Recap.decisive_items(by_tag, cfg, {}, picked)
		var io := PackedStringArray()
		var ishares: Array = []
		for r: Dictionary in items:
			io.append("%s:%d:%s" % [r["id"], int(r["count"]), r["rarity"]])
			ishares.append(r["share"])
		_add("recap_decisive", ins, ishares, s, ";".join(io))
		if done % 3 == 0:
			var keep: int = [0, 1, 2, 3, 5][done % 5]
			var compact: Array = EndScreen.compact_sources(rows, keep)
			var cshares: Array = []
			for r: Dictionary in compact:
				cshares.append(r["share"])
			_add("recap_compact", ins + [keep], cshares, s, str(compact.size()))
		done += 1


## Vrai si une part d'objet tombe pile sur le seuil « décisif » : float Unreal contre double Godot la ferait basculer.
func _near_threshold(by_tag: Dictionary, cfg: Dictionary, picked: Array) -> bool:
	var grouped := Recap.by_piece(by_tag, cfg)
	var total := 0
	for k: String in grouped:
		total += int(grouped[k])
	if total <= 0:
		return false
	for k: String in grouped:
		if absf(float(grouped[k]) / float(total) - float(cfg["min_item_share"])) < 0.0005:
			return true
	return false


func _final_boss() -> void:
	var pools := [["contremaitre", "mere_crachat"], ["contremaitre", "mere_crachat", "grand_recycleur", "astrarique"],
		["grand_recycleur"]]
	for pool: Array in pools:
		for k in 120:
			var seed := _i64()
			if k < 6:
				seed = [0, 1, 42, -1, 9223372036854775807, -9223372036854775807][k]
			_add("final_boss", [], [], "random|%s|%d" % [",".join(pool), seed],
					WaveManager.final_boss_for({"final_boss": "random"}, {"final_boss_pool": pool}, seed))
	for fixed in ["grand_recycleur", "", "contremaitre"]:
		_add("final_boss", [], [], "%s|contremaitre|7" % fixed,
				WaveManager.final_boss_for({"final_boss": fixed}, {"final_boss_pool": ["contremaitre"]}, 7))


func _focus() -> void:
	for i in 150:
		var size := snappedf(_r(-1.0, 25.0), 0.001)
		var dist := snappedf(_r(-1.0, 60.0), 0.001)
		var share := snappedf(_r(-0.1, 0.9), 0.001)
		var lo := snappedf(_r(20.0, 50.0), 0.001)
		var hi := snappedf(_r(45.0, 90.0), 0.001)
		_add("zoom_fov", [size, dist, share, lo, hi], [BossFocus.zoom_fov(size, dist, share, lo, hi)])
	for i in 150:
		var from := Vector3(_r(-20, 20), _r(0, 8), _r(-20, 20))
		var to := from + Vector3(_r(-30, 30), _r(-6, 12), _r(-30, 30))
		if i % 30 == 0:
			to = from + Vector3(0.0, 5.0, 0.0)   # boss à la verticale : pas de direction
		var a := BossFocus.look_angles(from, to)
		var ok := not is_nan(a.x)
		_add("look_angles", _cm(from) + _cm(to), [1.0 if ok else 0.0, -rad_to_deg(a.x) if ok else 0.0, rad_to_deg(a.y) if ok else 0.0])
	var done := 0
	while done < 150:
		var cur := _r(-PI, PI)
		var tgt := _r(-PI, PI)
		var gap := absf(wrapf(tgt - cur, -PI, PI))
		if gap > PI - 0.01:
			continue   # demi-tour pile : les deux sens se valent
		var k := _r(0.0, 12.0)
		var dt := _r(0.0, 0.5)
		var res := wrapf(BossFocus.approach(cur, tgt, k, dt), -PI, PI)
		if absf(absf(res) - PI) < 0.01:
			continue
		_add("approach", [-rad_to_deg(cur), -rad_to_deg(tgt), k, dt], [-rad_to_deg(res)])
		done += 1


# --- Écriture ---------------------------------------------------------------------------------------------------------

func _add(fn: String, ins: Array, outs: Array, s := "", sout := "") -> void:
	_cases.append("\t{%s, %s, {%s}, %d, {%s}, %s}," % [_q(fn), _q(s), _list(ins, 8), outs.size(), _list(outs, 12), _q(sout)])


func _json(path: String) -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string(path)) as Dictionary


## Hasard reproductible du générateur (les cas, pas le jeu).
func _rand() -> float:
	_rng = (_rng * 1103515245 + 12345) & 0x7fffffff
	return float(_rng) / 2147483648.0


func _r(lo: float, hi: float) -> float:
	return snappedf(lo + (hi - lo) * _rand(), 0.001)


func _int(lo: int, hi: int) -> int:
	return lo + int(_rand() * float(hi - lo))


## Entier 64 bits quelconque, négatifs compris.
func _i64() -> int:
	var v := 0
	for k in 4:
		v = (v << 16) | (_int(0, 65536) & 0xffff)
	return v


## Godot (x, y, z) m → Unreal [X, Y, Z] cm
static func _cm(v: Vector3) -> Array:
	return [-v.z * 100.0, v.x * 100.0, v.y * 100.0]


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
