extends "res://tools/balance/partie_mesuree.gd"
## Mesure des images/s en partie chargée (mission « Mesurer les FPS en partie chargée », page Suivi, 2026-12-02 ;
## budget ADR-0012 : 60 images/s, 16,6 ms, 2 000 appels de dessin). La scène `arena_60_enemies.tscn` (#157) pose
## 60 ennemis immobiles autour d'un héros qui tourne sur place ; ici, c'est une VRAIE partie de fin de course :
## compositions de vagues, élites, portes, objets et niveaux cumulés, butin, dissolutions, boss, HUD complet.
## Le bot de `tools/balance/partie_mesuree.gd` joue (profil « moyen » : il frappe, lance compétence et ultime).
##
## Deux passes, enchaînées par `tools/perf/mesure_partie_chargee.bat` :
## 1. « preparer » (sans écran, accéléré) : le bot joue depuis la vague 1 jusqu'à la pause qui précède la vague
##    `depuis` (12 par défaut), puis la partie est suspendue comme par le menu de pause (sauvegarde de reprise).
##    <godot> --headless --path . --fixed-fps 60 --audio-driver Dummy -s res://tests/perf/partie_chargee.gd
##      -- preparer [héros=fantassin] [graine=1] [depuis=12] [carte=cour|radome] [jeu=moyen|habile]
## 2. « mesurer » (avec rendu, temps réel, V-Sync coupée) : reprend cette partie et mesure chaque image jusqu'à la
##    victoire ou `minutes` minutes réelles, puis écrit le rapport (`production/qa/perf/` depuis l'éditeur).
##    <godot> --path . -s res://tests/perf/partie_chargee.gd -- mesurer [minutes=14]
## Le héros est soigné dès qu'il passe sous 90 % de ses PV : aucune mort ni plan de relève ne coupe la mesure (le bot
## meurt bien plus qu'un humain). Les deux passes utilisent un profil à part (`user://mesure_partie_chargee/`) : le
## profil du joueur (progression, partie suspendue) n'est ni lu ni modifié. Les réglages vidéo restent ceux du joueur.
## Sans écran (`--headless`), le rendu est factice : seuls les temps CPU (scripts, physique) ont un sens.
## Outil de développement : hors export (`tests/*` est exclu par `export_presets.cfg`).

const PerfStats := preload("res://tests/perf/perf_stats.gd")
const Rapport := preload("res://tests/perf/partie_chargee_rapport.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")

## Dossier du profil de mesure (jamais le profil du joueur).
const PROFILE_DIR := "user://mesure_partie_chargee/"
## Secondes ignorées au début de la mesure (chargement des shaders et des modèles, qu'une vraie partie a déjà faits).
const WARMUP_S := 3.0
## Un moment compte comme « pic » quand au moins ce nombre d'ennemis est en vie (plafond solo : 30, `arena_waves.json`).
const PEAK_ENEMIES := 20
## Garde-fou de la préparation (secondes de jeu).
const PREPARE_MAX_S := 1800.0

var _mode := ""
var _from_wave := 12
var _cap_minutes := 14.0
var _measuring := false
var _measure_start_us := 0
var _last_frame_us := 0
var _order: Array = []
var _buckets := {}
var _all := {}
var _peak := {}
var _worst: Array = []
var _start_wave := 0
var _start_clock := 0.0
var _label: Label
var _label_us := 0
var _vp_rid: RID


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	if args.is_empty() or not (args[0] in ["preparer", "mesurer"]):
		push_error("usage : -- preparer [héros=…] [graine=…] [depuis=…] [carte=…] [jeu=…]  |  -- mesurer [minutes=…]")
		quit(2)
		return
	_mode = args[0]
	_skill = "moyen"   # en « habile », 20 min réelles depuis la vague 12 n'ont pas suffi à finir le boss final (2026-12-02)
	for arg: String in args.slice(1):
		var kv := arg.split("=", true, 1)
		if kv.size() != 2:
			continue
		match kv[0]:
			"héros", "heros": _hero_id = kv[1]
			"graine": _seed = int(kv[1])
			"depuis": _from_wave = maxi(2, int(kv[1]))
			"carte": _map = kv[1]
			"jeu": _skill = kv[1]
			"minutes": _cap_minutes = maxf(0.5, float(kv[1]))
	_use_measure_profile()
	if _mode == "preparer":
		await _prepare()
	else:
		await _measure()


## Les deux passes lisent et écrivent un profil à part : la vraie progression et la vraie partie suspendue du joueur
## ne sont jamais touchées.
func _use_measure_profile() -> void:
	var profile := root.get_node("ProfileService")
	profile.call("release_lock")
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(PROFILE_DIR))
	profile.set("dir", PROFILE_DIR)
	profile.call("load_profile")
	print("MESURE profil de mesure : ", ProjectSettings.globalize_path(PROFILE_DIR))


func _prepare() -> void:
	var profile := root.get_node("ProfileService")
	if bool(profile.call("has_suspend")):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(str(profile.call("path", "suspend.json"))))
	var hero_data: Dictionary = GameData.load_json("res://assets/data/heroes/%s.json" % _hero_id)
	var reach := float((hero_data.get("attack", {}) as Dictionary).get("range", 2.6))
	_ranged = reach >= 5.0
	_keep_range = maxf(reach * (KEEP_RANGE_RATIO_RANGED if _ranged else KEEP_RANGE_RATIO), 1.2)
	var settings := root.get_node("MatchSettings")
	settings.set("hero", _hero_id)
	settings.set("seed", _seed)
	settings.set("mode", "complete")
	settings.set("map", _map)
	settings.set("intro", false)
	settings.set("resume", {})
	if not await _open_arena():
		return
	print("PREPARATION : %s, graine %d, carte %s, jeu %s ; suspension avant la vague %d" % [_hero_id, _seed, _map,
			_skill, _from_wave])
	while not _done:
		_tick += 1
		_handle_pause()
		_drive()
		_sample_boss()
		_keep_hero_up()
		if int(_waves.get("current_wave")) >= _from_wave - 1 and bool(_waves.call("can_suspend")):
			if bool(_waves.call("suspend")):
				print("PREPARATION faite : vague %d terminée à %d:%02d, niveau %d, %d offres prises → partie suspendue" % [
						int(_waves.get("current_wave")), int(_clock()) / 60, int(_clock()) % 60,
						int(_player.get("level")), _offers])
				quit(0)
				return
		if _tick % 3600 == 0:
			print("PREPARATION %d:%02d : vague %d, niveau %d" % [int(_clock()) / 60, int(_clock()) % 60,
					int(_waves.get("current_wave")), int(_player.get("level"))])
		if _clock() > PREPARE_MAX_S:
			break
		await physics_frame
	push_error("PREPARATION impossible : la partie n'a pas atteint la pause avant la vague %d (fin : %s)" % [
			_from_wave, _result])
	quit(4)


func _measure() -> void:
	var data: Dictionary = root.get_node("ProfileService").call("take_suspend", GameData.data_version,
			GameData.content_hash)
	if data.is_empty():
		push_error("MESURE : aucune partie préparée pour cette version du jeu. Lance d'abord la passe « preparer ».")
		quit(5)
		return
	_hero_id = str(data.get("hero", "fantassin"))
	_seed = int(data.get("seed", 1))
	_map = str(data.get("map", "cour"))
	var hero_data: Dictionary = GameData.load_json("res://assets/data/heroes/%s.json" % _hero_id)
	var reach := float((hero_data.get("attack", {}) as Dictionary).get("range", 2.6))
	_ranged = reach >= 5.0
	_keep_range = maxf(reach * (KEEP_RANGE_RATIO_RANGED if _ranged else KEEP_RANGE_RATIO), 1.2)
	var settings := root.get_node("MatchSettings")
	settings.set("mode", str(data.get("mode", "complete")))
	settings.set("seed", _seed)
	settings.set("hero", _hero_id)
	settings.set("map", _map)
	settings.set("intro", false)
	settings.set("resume", data)
	if not await _open_arena(false):
		return
	_make_overlay()
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	_vp_rid = root.get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(_vp_rid, true)
	_start_wave = int(_waves.get("current_wave"))
	_start_clock = _clock()
	_measure_start_us = Time.get_ticks_usec()
	_last_frame_us = _measure_start_us
	_measuring = true
	process_frame.connect(_on_frame)
	print("MESURE début : %s, carte %s, reprise après la vague %d à %d:%02d, niveau %d" % [_hero_id, _map, _start_wave,
			int(_start_clock) / 60, int(_start_clock) % 60, int(_player.get("level"))])
	while not _done:
		_tick += 1
		_handle_pause()
		_drive()
		_sample_boss()
		_keep_hero_up()
		if _real_seconds() > _cap_minutes * 60.0:
			_finish("plafond de %s min réelles" % str(_cap_minutes))
		await physics_frame
	_measuring = false
	process_frame.disconnect(_on_frame)
	var path := _write_report()
	print("MESURE rapport : ", path)
	var video := root.get_node_or_null("Settings")
	if video != null and video.has_method("apply_video"):
		video.call("apply_video")
	quit(0)


## Arène de la carte demandée, puis les mêmes branchements que `partie_mesuree.gd`. Faux (et quitte) si la scène est
## incomplète. `extend_lives` : vies sans limite (la préparation ; une partie reprise garde celles de la sauvegarde).
func _open_arena(extend_lives := true) -> bool:
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), _map))
	for i in 30:
		await process_frame
	_player = get_first_node_in_group("player") as CharacterBody3D
	_waves = current_scene.find_child("WaveManager", true, false) if current_scene else null
	_server = current_scene.get_node_or_null("MatchServer") if current_scene else null
	if _player == null or _waves == null or _server == null:
		push_error("MESURE arène incomplète (héros %s, vagues %s, serveur %s)" % [_player, _waves, _server])
		quit(3)
		return false
	if extend_lives:
		_extend_lives()
	_waves.connect("wave_started", _on_wave_started)
	_waves.connect("wave_cleared", _on_wave_cleared)
	_waves.connect("boss_spawned", _on_boss_spawned)
	_waves.connect("enemy_spawned", _on_enemy_spawned)
	_waves.connect("victory", func(_t: float, _k: int) -> void: _finish("victoire"))
	_waves.connect("defeat", func(_w: int, _k: int) -> void: _finish("défaite"))
	_player.connect("died", _on_died)
	Combat.events().connect("damage_taken", _on_damage)
	return true


## Aucune mort pendant la mesure : soin complet sous 90 % des PV (le héros prend toujours les coups et leur retour).
func _keep_hero_up() -> void:
	if _player == null or not is_instance_valid(_player):
		return
	var max_hp := float(_player.get("max_health"))
	if float(_player.get("health")) < max_hp * 0.9:
		_player.set("health", max_hp)


func _real_seconds() -> float:
	return (Time.get_ticks_usec() - _measure_start_us) / 1_000_000.0


## Une image rendue : sa durée réelle et l'état du moteur, rangés dans le moment de la partie en cours.
func _on_frame() -> void:
	var now := Time.get_ticks_usec()
	var frame_ms := (now - _last_frame_us) / 1000.0
	_last_frame_us = now
	var enemies := get_node_count_in_group("enemy")
	var moment := _moment()
	if _label != null and now - _label_us > 250_000:
		_label_us = now
		_label.text = "Mesure en partie chargée — ne touche à rien\n%s   %.0f images/s   ennemis : %d\n%d:%02d / %d:%02d réelles" % [
				moment, Engine.get_frames_per_second(), enemies, int(_real_seconds()) / 60, int(_real_seconds()) % 60,
				int(_cap_minutes * 60.0) / 60, int(_cap_minutes * 60.0) % 60]
	if _real_seconds() < WARMUP_S:
		return
	var sample := {
		"frame_ms": frame_ms,
		"gpu_ms": RenderingServer.viewport_get_measured_render_time_gpu(_vp_rid),
		"cpu_ms": RenderingServer.viewport_get_measured_render_time_cpu(_vp_rid),
		"proc_ms": Performance.get_monitor(Performance.TIME_PROCESS) * 1000.0,
		"phys_ms": Performance.get_monitor(Performance.TIME_PHYSICS_PROCESS) * 1000.0,
		"draws": Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME),
		"enemies": enemies,
	}
	if not _buckets.has(moment):
		_buckets[moment] = {}
		_order.append(moment)
	Rapport.add_sample(_buckets[moment], sample)
	Rapport.add_sample(_all, sample)
	if enemies >= PEAK_ENEMIES:
		Rapport.add_sample(_peak, sample)
	Rapport.keep_worst(_worst, {"frame_ms": frame_ms, "moment": moment, "enemies": enemies, "clock": _clock()})


func _moment() -> String:
	var boss_id := ""
	if not _boss_row.is_empty() and is_instance_valid(_boss_row.get("node")):
		boss_id = str(_boss_row.get("id", "?"))
	return Rapport.moment_label(int(_waves.get("current_wave")), boss_id, not _row.is_empty())


func _make_overlay() -> void:
	if DisplayServer.get_name() == "headless":
		return
	var layer := CanvasLayer.new()
	layer.layer = 128
	root.add_child(layer)
	_label = Label.new()
	_label.position = Vector2(24, 96)   # sous le compteur d'éliminations du HUD
	_label.add_theme_font_size_override("font_size", 20)
	_label.add_theme_color_override("font_outline_color", Color.BLACK)
	_label.add_theme_constant_override("outline_size", 6)
	layer.add_child(_label)


func _write_report() -> String:
	var headless := DisplayServer.get_name() == "headless"
	var meta: Array = [
		"Date : %s" % Time.get_datetime_string_from_system(false, true),
		"Carte graphique : %s (%s)" % [RenderingServer.get_video_adapter_name(), RenderingServer.get_video_adapter_vendor()],
		"Processeur : %s, %d cœurs logiques" % [OS.get_processor_name(), OS.get_processor_count()],
		"Pilote de rendu : %s, méthode %s ; fenêtre %s, échelle de rendu %s" % [
			RenderingServer.get_current_rendering_driver_name(), RenderingServer.get_current_rendering_method(),
			str(DisplayServer.window_get_size()), str(root.scaling_3d_scale)],
		"Partie : %s, carte %s, graine %d, jeu « %s » ; reprise après la vague %d (%d:%02d de partie)" % [_hero_id, _map,
			_seed, _skill, _start_wave, int(_start_clock) / 60, int(_start_clock) % 60],
		"Fin de la mesure : %s, vague %d à %d:%02d de partie, après %d:%02d réelles, niveau %d" % [_result,
			int(_waves.get("current_wave")), int(_clock()) / 60, int(_clock()) % 60, int(_real_seconds()) / 60,
			int(_real_seconds()) % 60, int(_player.get("level"))],
		"V-Sync coupée et images/s libres ; %.0f premières secondes ignorées (chargement) ; héros soigné sous 90 %% des PV" % WARMUP_S,
		"Budget (ADR-0012) : %.1f ms par image, %d appels de dessin. Verdict OK si le 95e centile tient le budget" % [
			PerfStats.BUDGET_FRAME_MS, PerfStats.BUDGET_DRAW_CALLS],
		"Saccade : image de plus de %.0f ms (deux images à 60 images/s). « Pic » : au moins %d ennemis en vie (plafond solo 30)" % [
			Rapport.HITCH_MS, PEAK_ENEMIES],
	]
	meta.append("Parts cibles de l'image (ADR-0012) : simulation 3,0 ms, physique 3,0 ms, rendu 7,0 ms, interface 1,0 ms, audio 0,5 ms")
	meta.append("« Traitement » : temps de l'image hors physique (scripts, animations, IA, HUD et envoi du rendu ; moniteur `TIME_PROCESS`). « Simulation » : temps du dernier pas de simulation à 60 Hz, IA, serveur de partie, scripts `_physics_process` et physique Jolt compris (`TIME_PHYSICS_PROCESS`) ; à comparer aux parts simulation + physique, 6,0 ms")
	if headless:
		meta.append("**Rendu factice (`--headless`) : images/s, GPU et appels de dessin n'ont aucun sens ; seuls « Traitement » (ici sans rendu) et « Simulation » comptent.**")
	var totals := {"Partie chargée entière": _all, "Pics (≥ %d ennemis)" % PEAK_ENEMIES: _peak}
	var text := Rapport.markdown("Mesure de performance — partie chargée", meta, totals, _order, _buckets, _worst)
	var stamp := Time.get_datetime_string_from_system(false, false).replace(":", "-").replace("T", "_")
	var dir := "res://production/qa/perf" if OS.has_feature("editor") and not headless else "user://perf"
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(dir))
	var path := "%s/partie_chargee_%s_%s.md" % [dir, _hero_id, stamp]
	var f := FileAccess.open(path, FileAccess.WRITE)
	if f == null:
		push_error("MESURE écriture impossible : " + path)
		print(text)
		return "(écriture impossible : %s)" % path
	f.store_string(text)
	f.close()
	print(text)
	return ProjectSettings.globalize_path(path)
