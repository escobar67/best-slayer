extends Node
## Écrit les valeurs de référence du VRAI jeu Godot pour ce qu'on entend et ce que la caméra montre hors combat
## (Private/Tests/Golden/BSEcouteGolden.h) : music_model (audio.json > music), audio_voice_model (voix, doublons,
## ducking, atténuation), shot_rules (plans des arrivées, morts, réapparitions et relèves des quatre héros ;
## heroes/*.json, feedback.json > sequence_camera, hero_controller.json > camera), tutorial_model (tutorial.json) et
## loss_model (pertes réseau simulées).
## Lancer depuis la racine du dépôt :
##   godot --headless --path . unreal/tools/cloud-tests/modules/ecoute_golden.tscn -- <fichier de sortie>
##
## Repère : un point Godot (x, y, z) devient (X = −z, Y = x, Z = y) côté Unreal ; les positions des voix sont en
## centimètres côté Unreal (× 100). Les cas évitent les égalités exactes (seuil de couche, bord de zone, fin de mesure) :
## Unreal calcule en float et Godot en double, une égalité y bascule au dernier bit sans rien dire du jeu.

const MusicModel := preload("res://src/core/music_model.gd")
const VoiceModel := preload("res://src/core/audio_voice_model.gd")
const ShotRules := preload("res://src/gameplay/camera/shot_rules.gd")
const TutorialModel := preload("res://src/levels/tutorial/tutorial_model.gd")
const LossModel := preload("res://src/net/loss_model.gd")

const HEROES := ["fantassin", "severe", "demain_9", "breche"]
const PHASES := ["arrival", "death", "respawn", "revive"]
const MUSIC_PHASES := ["MENU", "PREP", "WAVE", "BREAK", "BOSS", "OVER"]

var lines: PackedStringArray = []
var _scalars: PackedStringArray = []
var _steps: PackedStringArray = []
var _rng := 77


func _ready() -> void:
	var out := "unreal/BestSlayer/Source/BestSlayer/Private/Tests/Golden/BSEcouteGolden.h"
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		out = args[0]
	lines.append("#pragma once")
	lines.append("")
	lines.append("// Généré par unreal/tools/cloud-tests/modules/ecoute_golden.golden.gd avec Godot %s : ne pas modifier à la main." % Engine.get_version_info()["string"])
	lines.append("// Coordonnées déjà passées dans le repère Unreal (X = −z, Y = x, Z = y de Godot).")
	lines.append("")
	lines.append("namespace BSEcouteGolden")
	lines.append("{")
	lines.append("/** Fn(In, S) = Out (nombres) et SOut (texte). Dans Steps, les cas d'un même modèle se rejouent dans l'ordre ; Fn « …new » le recrée. */")
	lines.append("struct FCase { const char* Fn; const char* S; double In[10]; int NOut; double Out[10]; const char* SOut; };")
	lines.append("")
	_music()
	_music_config()
	_voice_static()
	_voice_steps()
	_shots()
	_tutorial()
	_loss()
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
	print("BSEcouteGolden écrit : ", out, " (", _scalars.size(), " fonctions, ", _steps.size(), " pas)")
	get_tree().quit(0)


func _json(path: String) -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string(path))


## Hasard reproductible du générateur (les cas, pas le jeu).
func _rand() -> float:
	_rng = (_rng * 1103515245 + 12345) & 0x7fffffff
	return float(_rng) / 2147483648.0


static func _n(v: float) -> String:
	if is_inf(v):
		return "1e300" if v > 0.0 else "-1e300"
	var s := "%.10f" % v
	if s.find(".") >= 0:
		s = s.rstrip("0").rstrip(".")
	if s == "-0":
		s = "0"
	return s


## Littéral float C++ (« 3.0f », « 0.25f »).
static func _f(v: float) -> String:
	var s := _n(v)
	if s.find(".") < 0 and s.find("e") < 0:
		s += ".0"
	return s + "f"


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


## Godot (x, y, z) → Unreal [X, Y, Z]
static func _u(v: Vector3) -> Array:
	return [-v.z, v.x, v.y]


# --- Musique adaptative ---------------------------------------------------------------------------

func _music() -> void:
	MusicModel.configure(_json("res://assets/data/audio.json").get("music", {}))
	var t: Array = MusicModel.setting("thresholds")
	# F1 : foule, PV, vague (et cas hors bornes)
	for alive in [0, 3, 12, 29, 45]:
		for max_alive in [0, 30]:
			for hp in [-0.2, 0.13, 0.62, 1.0, 1.4]:
				for wave in [0, 3, 11, 20, 37]:
					_s("music_intensity", [alive, max_alive, hp, wave], [MusicModel.intensity(alive, max_alive, hp, wave)])
	for r in [[0.0, 1.0, 0.016], [0.8, 0.1, 0.25], [0.3, 0.9, 2.0], [0.5, 0.5, 0.1], [0.1, 0.7, 0.0], [0.9, 0.0, 7.3]]:
		_s("music_smooth", r, [MusicModel.smooth(r[0], r[1], r[2])])
	var intensities := [0.0, 0.12, 0.33, 0.41, 0.68, 0.73, 0.97, 1.0]
	for i: float in intensities:
		assert(absf(i - float(t[0])) > 0.005 and absf(i - float(t[1])) > 0.005)
		_s("music_layers_for", [i], MusicModel.layers_for(i))
	# Thème et couches de chaque phase : boss avec ou sans thème, cartes à thèmes tournants, héros à terre
	for p: int in MUSIC_PHASES.size():
		var phase: String = MUSIC_PHASES[p]
		for boss: String in ["", "contremaitre", "mere_crachat", "astrarique", "inconnu"]:
			for map_id: String in ["", "fonderie", "radome", "cour", "nulle_part"]:
				for wave in [0, 1, 2, 3, 6, 9]:
					for dead in [false, true]:
						var i: float = intensities[(p + wave + (1 if dead else 0) + boss.length()) % intensities.size()]
						var r: Dictionary = MusicModel.targets(phase, i, boss, dead, map_id, wave)
						_s("music_targets", [p, i, 1 if dead else 0, wave], r["layers"], "%s|%s" % [boss, map_id], r["theme"])
	for map_id: String in ["fonderie", "radome", "cour", "", "nulle_part"]:
		for wave in [0, 1, 2, 3, 4, 5, 7, 12]:
			for p in [1, 2, 3, 4]:
				_s("music_arena_theme", [wave, p], [], map_id, MusicModel.arena_theme(map_id, wave, MUSIC_PHASES[p]))
	for boss: String in ["contremaitre", "grand_recycleur", "mere_crachat", "astrarique", "inconnu"]:
		_s("music_boss_theme", [], [], boss, MusicModel.theme_for("BOSS", boss, "", 0) if MusicModel.BOSS_THEMES.has(boss) else "")
		for final in [false, true]:
			_s("music_boss_local", [1 if final else 0], [], boss, ",".join(PackedStringArray(MusicModel.boss_local_themes(boss, final))))
	for r in [[0.0, 1.0, 0.1, -1.0], [0.5, 0.0, 0.25, -1.0], [1.0, 0.0, 2.0, -1.0], [0.2, 0.9, 0.3, 0.6], [0.9, 0.95, 0.5, 2.5],
			[0.33, 0.33, 0.1, -1.0], [0.0, 1.0, 0.016, 0.0]]:
		_s("music_step_volume", r, [MusicModel.step_volume(r[0], r[1], r[2], r[3])])
	for intro in [false, true]:
		for pc in [1, 2, 3, 4]:
			for ph in range(1, pc + 1):
				for dead in [false, true]:
					_s("music_boss_layers", [1 if intro else 0, ph, pc, 1 if dead else 0],
						MusicModel.boss_layers(intro, ph, pc, dead))
	for th: Array in [[0.66, 0.33], [0.5], [], [0.75, 0.5, 0.25], [1.0, 0.0, 0.4]]:
		for h in [1.0, 0.81, 0.6, 0.41, 0.2, 0.0]:
			var v: Vector2i = MusicModel.boss_phase_of(h, th)
			_s("music_boss_phase", [h], [v.x, v.y], ",".join(PackedStringArray(th.map(func(x: float) -> String: return _n(x)))))
	for theme: String in ["arena", "hub", "arena_fonderie_a", "local_arena_fonderie_a", "local_arena", "boss_astrarique", "inconnu"]:
		var tp: Vector2 = MusicModel.tempo_of(theme)
		_s("music_tempo", [], [tp.x, tp.y], theme)
		_s("music_gain", [], [MusicModel.theme_gain_db(theme)], theme)
	for theme: String in ["local_home", "victory", "local_combat_final"]:
		_s("music_gain", [], [MusicModel.theme_gain_db(theme)], theme)
	for r in [[2.5, 120.0, 4], [0.0, 120.0, 4], [7.3, 80.0, 4], [1.37, 190.0, 4], [3.1, 0.0, 4], [-1.0, 120.0, 4],
			[5.55, 96.0, 3], [12.7, 120.0, 0], [0.9995, 120.0, 2]]:
		_s("music_next_bar", r, [MusicModel.seconds_to_next_bar(r[0], r[1], r[2])])
	for ls: Array in [[1.0, 0.0, 0.0], [0.2, 0.9, 0.4], [0.0, 0.0, 0.0], [0.5, 0.5, 0.95]]:
		_s("music_single_volume", ls, [MusicModel.single_volume(ls)])
	for outcome in [0, 1, 2, 3]:
		for draw in [false, true]:
			_s("music_end_theme", [outcome, 1 if draw else 0], [], "", MusicModel.end_theme_for(outcome, "draw" if draw else ""))
	for pm in [0.0, 0.5, 1.0, 1.6]:
		for pt in [0.0, 0.7, 1.0]:
			for breach in [false, true]:
				for hp in [1.0, 0.37]:
					for sudden in [false, true]:
						_s("music_pvp_intensity", [pm, pt, 1 if breach else 0, hp, 1 if sudden else 0],
							[MusicModel.pvp_intensity(pm, pt, breach, hp, sudden)])
	for i in [0.0, 0.2, 0.5, 0.8, 1.0]:
		for boss in [false, true]:
			for dead in [false, true]:
				_s("music_pvp_layers", [i, 1 if boss else 0, 1 if dead else 0], MusicModel.pvp_layers(i, boss, dead))


## Réglages de musique avec lesquels Godot a calculé (audio.json > music, défauts de music_model.gd) : le test C++ les
## reprend tels quels, sans les réglages propres à Unreal (audio_cues.json > audio_overlay), qui changent exprès des
## thèmes, des tempos et des gains.
func _music_config() -> void:
	var o := PackedStringArray()
	var m := func(k: String) -> Variant: return MusicModel.setting(k)
	var three := func(name: String, xs: Array) -> void:
		for i in 3:
			o.append("\tM.%s[%d] = %s;" % [name, i, _f(float(xs[i]))])
	three.call("Weights", m.call("weights"))
	o.append("\tM.WaveFull = %d;" % int(m.call("wave_full")))
	o.append("\tM.Thresholds[0] = %s; M.Thresholds[1] = %s;" % [_f(float(m.call("thresholds")[0])), _f(float(m.call("thresholds")[1]))])
	for pair: Array in [["SmoothingS", "smoothing_s"], ["LayerFadeS", "layer_fade_s"], ["ThemeFadeS", "theme_fade_s"],
			["LowHealthRatio", "low_health_ratio"], ["LowHealthDb", "low_health_db"], ["Bpm", "bpm"]]:
		o.append("\tM.%s = %s;" % [pair[0], _f(float(m.call(pair[1])))])
	three.call("MenuLayers", m.call("menu_layers"))
	three.call("BreakLayers", m.call("break_layers"))
	var bl: Dictionary = m.call("boss_layers")
	three.call("BossIntroLayers", bl.get("intro", [1.0, 0.0, 0.0]))
	three.call("BossFirstLayers", bl.get("first", [1.0, 1.0, 0.0]))
	three.call("BossLastLayers", bl.get("last", [1.0, 1.0, 1.0]))
	o.append("\tM.MatchTheme = TEXT(%s);" % _q(str(m.call("match_theme"))))
	o.append("\tM.BossLocalFallback = TEXT(%s);" % _q(str(m.call("boss_local_fallback")).strip_edges()))
	o.append("\tM.bBarSync = %s;" % ("true" if bool(m.call("bar_sync")) else "false"))
	o.append("\tM.BeatsPerBar = %d;" % int(m.call("beats_per_bar")))
	var tempo: Dictionary = m.call("tempo")
	for th: String in tempo:
		if th.begins_with("_") or not (tempo[th] is Dictionary):
			continue
		var tv: Dictionary = tempo[th]
		o.append("\t{ FBSTempo& T = M.Tempo.AddDefaulted_GetRef(); T.Theme = TEXT(%s); T.Bpm = %s; T.BeatsPerBar = %d; }" % [_q(th),
			_f(float(tv.get("bpm", m.call("bpm")))), int(tv.get("beats_per_bar", m.call("beats_per_bar")))])
	var et: Dictionary = m.call("end_themes")
	o.append("\tM.EndVictory = TEXT(%s); M.EndDefeat = TEXT(%s); M.EndDraw = TEXT(%s);" % [_q(str(et.get("victory", ""))),
		_q(str(et.get("defeat", ""))), _q(str(et.get("draw", "")))])
	var gains: Dictionary = m.call("theme_gain_db")
	for th: String in gains:
		if not th.begins_with("_"):
			o.append("\tM.ThemeGainDb.Set(TEXT(%s), %s);" % [_q(th), _f(float(gains[th]))])
	var arenas: Dictionary = m.call("arena_themes")
	for map_id: String in arenas:
		if map_id.begins_with("_") or not (arenas[map_id] is Array):
			continue
		var names := PackedStringArray()
		for t: Variant in arenas[map_id]:
			names.append("TEXT(%s)" % _q(str(t).strip_edges()))
		o.append("\t{ TArray<FString> L; %s M.ArenaThemes.Set(TEXT(%s), L); }" % [" ".join(Array(names).map(func(x: String) -> String: return "L.Add(%s);" % x)), _q(map_id)])
	o.append("\tM.ArenaRotateWaves = %d;" % int(m.call("arena_rotate_waves")))
	for pair: Array in [["PvpPressure", "pressure"], ["PvpEnemyShare", "enemy_share"], ["PvpBreach", "breach"], ["PvpHurt", "hurt"],
			["PvpSudden", "sudden"], ["PvpCalmVolume", "calm_volume"]]:
		o.append("\tM.%s = %s;" % [pair[0], _f(MusicModel._pvp(pair[1]))])
	var pv: Dictionary = m.call("pvp")
	three.call("PvpBossLayers", pv.get("boss_layers", [1.0, 1.0, 1.0]))
	lines.append("/** Réglages de musique de Godot (audio.json > music et défauts de music_model.gd), sans la partition propre à Unreal. */")
	lines.append("inline void GodotMusic(FBSMusicConfig& M)")
	lines.append("{")
	lines.append("\tM = FBSMusicConfig();")
	lines.append_array(o)
	lines.append("}")
	lines.append("")


# --- Voix ---------------------------------------------------------------------------------------------

func _voice_static() -> void:
	for v in [0, 1, 2, 3, 5]:
		for last in [-1, 0, 1, 2, 4]:
			for u in [0.0, 0.21, 0.5, 0.77, 0.999]:
				_s("voice_pick_variant", [v, last, u], [VoiceModel.pick_variant(v, last, u)])
	for r in [[0.0, 0.0, 0.04, 2.0], [1.0, -1.0, 0.04, 2.0], [-0.5, 0.3, 0.1, 6.0], [1.7, -2.0, 0.04, 2.0]]:
		var d: Dictionary = VoiceModel.variation(r[0], r[1], r[2], r[3])
		_s("voice_variation", r, [d["pitch"], d["volume_db"]])
	for dist in [0.0, 3.0, 5.0, 6.1, 12.5, 22.0, 39.0, 40.0, 75.0]:
		for prio in [1, 2, 3, 4]:
			for cfg: Array in [[5.0, 40.0, -18.0], [2.0, 10.0, -12.0]]:
				_s("voice_attenuation", [dist, prio, cfg[0], cfg[1], cfg[2]],
					[VoiceModel.attenuation_db(dist, prio, cfg[0], cfg[1], cfg[2])])


func _voice_out(m: RefCounted, r: Dictionary) -> Array:
	var stop: Array = r["stop"]
	return [1 if r["ok"] else 0, r["id"], stop.size(), stop[0] if stop.size() > 0 else -1, stop[1] if stop.size() > 1 else -1,
		m.count()]


func _voice_steps() -> void:
	var a := _json("res://assets/data/audio.json")
	var events := ["impact", "explosion", "telegraph", "gem", "voice"]
	for cfg: Array in [[int(a.get("max_voices", 48)), int(a.get("max_per_sound", 4))], [6, 2], [3, 3], [0, 0]]:
		var m: RefCounted = VoiceModel.new(cfg[0], cfg[1])
		_step("voice_new", cfg, [])
		var live: Array[int] = []
		var now := 0
		for k in 260:
			now += 7 + int(_rand() * 30.0)
			var roll := _rand()
			if roll < 0.62 or live.is_empty():
				var ev: String = events[int(_rand() * events.size())]
				var prio := 1 + int(_rand() * 4.0)
				var r: Dictionary = m.request(ev, prio, now)
				_step("voice_request", [prio, now], _voice_out(m, r), ev)
				for id: int in r["stop"]:
					live.erase(id)
				if r["ok"]:
					live.append(int(r["id"]))
			elif roll < 0.9:
				var id: int = live[int(_rand() * live.size())]
				m.release(id)
				live.erase(id)
				_step("voice_release", [id], [m.count(), 1 if m.has_voice(id) else 0])
			else:
				var ev2: String = events[k % events.size()]
				_step("voice_count", [], [m.count(), m.count_of(ev2)], ev2)
		# Libérer une voix inconnue : sans effet
		m.release(99999)
		_step("voice_release", [99999], [m.count(), 0])
	# Doublons et ducking (positions en mètres, passées × 100 côté Unreal)
	var d: RefCounted = VoiceModel.new(48, 4)
	_step("voice_new", [48, 4], [])
	var trail := [
		["impact", Vector3(1, 0, 2), 100], ["impact", Vector3(1.4, 0, 2.3), 120], ["impact", Vector3(4, 0, 2), 130],
		["impact", null, 135], ["impact", null, 150], ["impact", Vector3(4, 0, 2), 170], ["boom", Vector3(0, 1, 0), 200],
		["boom", Vector3(0.5, 1.2, -0.9), 239], ["boom", Vector3(0.5, 1.2, -0.9), 241], ["boom", null, 260]]
	for e: Array in trail:
		var has := e[1] != null
		var p: Vector3 = e[1] if has else Vector3.ZERO
		var u := _u(p * 100.0)
		var dup: bool = d.is_duplicate(e[0], e[1], e[2], 40, 1.5)
		_step("voice_dup", [1 if has else 0, u[0], u[1], u[2], e[2], 40, 150.0], [1 if dup else 0], e[0])
		if not dup:
			d.note_started(e[0], e[1], e[2])
			_step("voice_note", [1 if has else 0, u[0], u[1], u[2], e[2]], [], e[0])
	for r in [["duck_db", 0], ["start", 100, 1000], ["duck_db", 500], ["start", 800, 200], ["duck_db", 1099],
			["duck_db", 1101], ["start", 1200, 600], ["duck_db", 1799], ["duck_db", 1801], ["start", 2000, -50], ["duck_db", 2000]]:
		if r[0] == "start":
			d.start_duck(r[1], r[2])
			_step("voice_duck_start", [r[1], r[2]], [])
		else:
			_step("voice_duck_db", [r[1], -4.0], [d.duck_db(r[1], -4.0)])
			_step("voice_duck_db", [r[1], -9.5], [d.duck_db(r[1], -9.5)])


# --- Plans de caméra des séquences -----------------------------------------------------------------

func _shots() -> void:
	var fb := _json("res://assets/data/feedback.json")
	var common: Dictionary = fb.get("sequence_camera", {})
	var game: Dictionary = ShotRules.game_pose(_json("res://assets/data/hero_controller.json").get("camera", {}), 74.0)
	for h: int in HEROES.size():
		var hero := _json("res://assets/data/heroes/%s.json" % HEROES[h])
		var ent: Dictionary = hero.get("entrance", {})
		# Même assemblage que sequence_camera.gd : plans communs, remplacés phase par phase par ceux du héros
		var shots: Dictionary = (common.get("defaults", {}) as Dictionary).duplicate(true) if not ent.is_empty() else {}
		if ent.get("camera") is Dictionary:
			for phase: String in (ent["camera"] as Dictionary):
				if ent["camera"][phase] is Dictionary:
					shots[phase] = (ent["camera"][phase] as Dictionary).duplicate(true)
		for p: int in PHASES.size():
			for mode: int in 3:
				for coop in [false, true]:
					var shot := ShotRules.resolve(common, shots, PHASES[p], ShotRules.MODES[mode], coop)
					var ins := [h, p, mode, 1 if coop else 0]
					if shot.is_empty():
						_s("shot_plan", ins, [0])
						continue
					var last := ShotRules.last_key_time(shot)
					_s("shot_plan", ins, [1, last, float(shot.get("blend_in_s", 0.0)), float(shot.get("drift_deg_s", 0.0)),
						1 if str(shot.get("frame", "")) == "camera" else 0, (shot.get("shake", []) as Array).size()])
					var t := 0.0
					while t <= last + 1.2:
						var v := ShotRules.sample(shot, t, game)
						var fov := float(v["fov"])
						_s("shot_sample", ins + [t], [v["yaw"], v["elev"], v["dist"], v["aim_up"], v["aim_fwd"], v["aim_side"],
							v["follow"], v["roll"], game["fov"] if is_nan(fov) else fov])
						for scale in [1.0, 0.6]:
							var sh := ShotRules.shake_offset(shot.get("shake", []), t, scale)
							if sh != Vector2.ZERO or scale == 1.0:
								_s("shot_shake", ins + [t, scale], [sh.x, sh.y])
						t += 0.0731
	# Géométrie : cible, orbite (lacet Godot rotation.y en radians → lacet Unreal −degrés)
	for ref in [0.0, 0.7, -2.3, PI * 0.5]:
		var values := {"aim_up": 1.55, "aim_fwd": 0.4, "aim_side": -0.35}
		var anchor := Vector3(2.0, 0.1, -3.0)
		var follow := Vector3(0.05, -0.2, 0.3)
		var aim := ShotRules.aim_point(anchor, ref, values, follow)
		_s("shot_aim_point", _u(anchor) + _u(follow) + [-rad_to_deg(ref), 1.55, 0.4, -0.35], _u(aim))
		for yaw in [0.0, 35.0, 90.0, 180.0, -120.0]:
			for elev in [-20.0, 10.0, 60.0, 89.0]:
				for dist in [4.0, 0.01]:
					_s("shot_orbit", _u(aim) + [-rad_to_deg(ref), yaw, elev, dist], _u(ShotRules.orbit_position(aim, ref, yaw, elev, dist)))
	for r in [[0.0, 0.1, 0.5, 0.5], [0.0, 0.1, 0.9, 0.5], [0.3, 0.016, 0.2, 0.6], [0.6, 0.05, 0.0, 0.6], [0.2, 0.0, 0.3, 0.6],
			[0.95, 0.3, 0.1, 0.6], [0.0, 0.5, 0.4, 0.6]]:
		_s("shot_advance_blend", r, [ShotRules.advance_blend(r[0], r[1], r[2], r[3])])
	var dirs := [Vector3(0, 0, 1), Vector3(4, 0, 2.5), Vector3(-1, 0, 0.2), Vector3(0.05, 0, 1), Vector3(-0.05, 0, 1),
		Vector3(0, 0, -1), Vector3(1, 0, 0), Vector3(0.001, 0, 0.001)]
	for cam: Vector3 in [Vector3(0, 0, 1), Vector3(1, 0, 1), Vector3(-0.3, 0, -1)]:
		for ally: Vector3 in dirs:
			for clear in [120.0, 45.0]:
				for prefer in [0.0, 1.0, -1.0]:
					_s("shot_ally_clear", _u(cam) + _u(ally) + [clear, prefer],
						[ShotRules.ally_clear_yaw(cam, ally, clear, prefer)])


# --- Tutoriel -----------------------------------------------------------------------------------------

func _tutorial() -> void:
	var cfg := _json("res://assets/data/tutorial.json")
	var m: RefCounted = TutorialModel.new(cfg)
	_step("tuto_new", [], [m.total()])
	var script := [["move", 1.3], ["jumped", 1.0], ["move", 1.4], ["move", 1.45], ["dashed", 1.0], ["dummy_hit", 1.0],
		["inconnu", 3.0], ["dummy_hit", 1.0], ["combo_finisher", 1.0], ["ultimate_used", 1.0], ["skill_used", 0.4],
		["skill_used", 0.7], ["telegraph_dodged", 1.0], ["card_picked", 1.0], ["move", 9.0], ["rift_opened", 0.5],
		["rift_opened", 0.6], ["jumped", 1.0]]
	for e: Array in script:
		var newly: bool = m.record(e[0], e[1])
		var cur: Dictionary = m.current()
		_step("tuto_record", [e[1]], [1 if newly else 0, m.done_count(), 1 if m.is_complete() else 0], e[0],
			"%s|%s" % [m.last_done, str(cur.get("id", ""))])
	var tel: Dictionary = cfg.get("telegraph", {})
	var dr: RefCounted = TutorialModel.Drill.new(tel)
	_step("tuto_drill_new", [float(tel.get("windup", 1.2)), float(tel.get("interval", 1.5))], [])
	for k in 260:
		var dt := 0.0173 + 0.004 * float(k % 3)
		var active := not (k >= 150 and k < 158)
		var r: String = dr.step(dt, active)
		_step("tuto_drill_step", [dt, 1 if active else 0], [["", "announce", "strike"].find(r), dr.phase])
	var radius := float(tel.get("radius", 2.5))
	for c: Vector3 in [Vector3.ZERO, Vector3(3, 0, -2)]:
		for hv: Vector3 in [Vector3(0, 0, 0), Vector3(2.49, 3.0, 0), Vector3(2.51, 0, 0), Vector3(4.5, 0, -1.2), Vector3(1.7, 0, -3.9)]:
			_s("tuto_dodged", [c.x, c.z, hv.x, hv.z, radius], [1 if TutorialModel.telegraph_dodged(c, hv, radius) else 0])


# --- Pertes réseau simulées --------------------------------------------------------------------------

func _loss() -> void:
	for r in [[0.02, 3, 8], [0.1, 2, 5], [0.3, 1, 1], [0.05, 4, 12]]:
		_s("loss_burst_chance", r, [LossModel.burst_start_chance(r[0], r[1], r[2])])
	for cfg: Array in [[0.0, 0, 3, 8, 2211], [0.02, 0, 3, 8, 2211], [0.1, 0, 3, 8, 99], [0.3, 0, 3, 8, 7], [0.9, 0, 3, 8, 1],
			[0.02, 1, 3, 8, 2211], [0.15, 1, 2, 5, 4242], [0.08, 1, 0, -3, 12345], [0.25, 1, 6, 6, 2147483647]]:
		var m: RefCounted = LossModel.new(cfg[0], cfg[1] == 1, cfg[2], cfg[3], cfg[4])
		_step("loss_new", cfg, [])
		for k in 220:
			var lost: bool = m.next_lost()
			_step("loss_next", [], [1 if lost else 0, m.seen, m.lost, m.bursts])
