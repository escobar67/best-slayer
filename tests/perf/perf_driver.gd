extends Node
## Pilote de la scène de mesure `arena_60_enemies.tscn` (feuille de route, jalon M0 : « mesure FPS réelle sur la RTX 4060
## avec 60 ennemis »). Contrairement à `tools/qa/bench_arena.gd` (simulation seule, sans carte graphique), il mesure le
## VRAI rendu : V-Sync coupée et images/s libres, temps d'image réel, temps GPU et CPU de rendu du viewport, appels de dessin.
## Il vit sous la racine de l'arbre pour survivre aux changements de scène, joue chaque carte demandée, puis écrit un rapport.
## Outil de développement : hors export (`tests/*` est exclu par `export_presets.cfg`).

const PerfStats := preload("res://tests/perf/perf_stats.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const GameData := preload("res://src/core/game_data.gd")
const TYPES := ["faucheur", "tireur", "tank", "petard"]

var hero := "fantassin"
var enemies := 60
var maps: PackedStringArray = ["cour", "radome"]
var seconds_per_phase := 6.0
## Secondes ignorées au début de chaque phase (chargement des shaders, apparitions) avant de mesurer.
var warmup_seconds := 1.5
var quit_when_done := false

var _player: CharacterBody3D
var _manager: Node
var _phase_buttons := 0
var _phase_every := 0
var _tick := 0
var _label: Label
var _results: PackedStringArray = []
var _lines: PackedStringArray = []


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	var layer := CanvasLayer.new()
	layer.layer = 128
	add_child(layer)
	_label = Label.new()
	_label.position = Vector2(24, 24)
	_label.add_theme_font_size_override("font_size", 22)
	_label.add_theme_color_override("font_outline_color", Color.BLACK)
	_label.add_theme_constant_override("outline_size", 6)
	layer.add_child(_label)
	get_tree().physics_frame.connect(_on_physics_frame)
	_run.call_deferred()


func _run() -> void:
	_lines.append("# Mesure de performance — arène avec %d ennemis" % enemies)
	_lines.append("")
	_lines.append("- Date : %s" % Time.get_datetime_string_from_system(false, true))
	_lines.append("- Carte graphique : %s (%s)" % [RenderingServer.get_video_adapter_name(), RenderingServer.get_video_adapter_vendor()])
	_lines.append("- Pilote de rendu : %s, méthode %s" % [
		RenderingServer.get_current_rendering_driver_name(), RenderingServer.get_current_rendering_method()])
	_lines.append("- Résolution de la fenêtre : %s, échelle de rendu %s" % [
		str(DisplayServer.window_get_size()), str(get_viewport().scaling_3d_scale)])
	_lines.append("- Héros : %s ; V-Sync coupée et images/s libres pendant la mesure" % hero)
	_lines.append("- Budget (ADR-0012) : %.1f ms par image (60 images/s), %d appels de dessin" % [
		PerfStats.BUDGET_FRAME_MS, PerfStats.BUDGET_DRAW_CALLS])
	_lines.append("- Verdict : OK si le 95e centile du temps d'image tient le budget et les appels de dessin le plafond")
	for map_id in maps:
		await _run_map(map_id)
	_lines.append("")
	_lines.append(PerfStats.TABLE_HEADER)
	for row in _results:
		_lines.append(row)
	var text := "\n".join(_lines) + "\n"
	var path := _write_report(text)
	print(text)
	print("PERF rapport : ", path)
	_label.text = "Mesure terminée.\nRapport : %s\n\n%s" % [path, _short_summary()]
	_restore_settings()
	if quit_when_done:
		get_tree().quit()


func _run_map(map_id: String) -> void:
	var tree := get_tree()
	tree.root.get_node("MatchSettings").set("hero", hero)
	tree.root.get_node("MatchSettings").set("map", map_id)
	var scene_path := MapCatalog.scene(GameData.get_domain("arena_maps"), map_id)
	tree.change_scene_to_file(scene_path)
	for i in 40:
		await tree.process_frame
	_free_framerate()
	_player = tree.get_first_node_in_group("player") as CharacterBody3D
	_manager = tree.current_scene.get_node_or_null("WaveManager")
	if _player == null or _manager == null:
		_results.append("| %s : scène sans héros ou sans directeur de vagues | | | | | | | | | | erreur |" % map_id)
		return
	# Le directeur de vagues reste à l'arrêt : la scène contrôle seule le nombre d'ennemis
	_manager.call("_enter", _manager.Phase.BREAK)
	_manager.set_physics_process(false)
	await _phase(map_id, "arène vide", 0, 0)
	_spawn(enemies / 2)
	await _phase(map_id, "%d ennemis" % (enemies / 2), 0, 0)
	_spawn(enemies - enemies / 2)
	await _phase(map_id, "%d ennemis" % enemies, 0, 0)
	await _phase(map_id, "%d ennemis + combo" % enemies, 6, InputFrame.ATTACK)
	await _phase(map_id, "%d ennemis + compétence" % enemies, 30, InputFrame.SKILL)
	for e in tree.get_nodes_in_group("enemy"):
		e.queue_free()
	_player = null


func _phase(map_id: String, label: String, every: int, buttons: int) -> void:
	var tree := get_tree()
	_phase_every = every
	_phase_buttons = buttons
	var vp_rid := get_viewport().get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(vp_rid, true)
	var frames: Array = []
	var gpu: Array = []
	var cpu: Array = []
	var draws: Array = []
	var start := Time.get_ticks_usec()
	var last := start
	while true:
		await tree.process_frame
		_keep_alive()
		var now := Time.get_ticks_usec()
		var elapsed := (now - start) / 1_000_000.0
		var frame_ms := (now - last) / 1000.0
		last = now
		if elapsed >= warmup_seconds:
			frames.append(frame_ms)
			gpu.append(RenderingServer.viewport_get_measured_render_time_gpu(vp_rid))
			cpu.append(RenderingServer.viewport_get_measured_render_time_cpu(vp_rid))
			draws.append(Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME))
		_label.text = "Mesure de performance — %s\n%s  (%.0f / %.0f s)\n%.0f images/s   ennemis : %d" % [
			map_id, label, elapsed, warmup_seconds + seconds_per_phase, Engine.get_frames_per_second(),
			tree.get_nodes_in_group("enemy").size()]
		if elapsed >= warmup_seconds + seconds_per_phase:
			break
	_phase_every = 0
	var s := PerfStats.summarize(frames)
	_results.append(PerfStats.table_row("%s — %s" % [map_id, label], s, PerfStats.mean(gpu), PerfStats.mean(cpu),
		_max(draws)))


## Une trame d'entrée par tick de simulation : le héros tourne sur lui-même et attaque selon la phase.
func _on_physics_frame() -> void:
	if _player == null or not is_instance_valid(_player):
		return
	_tick += 1
	var b := _phase_buttons if _phase_every > 0 and _tick % _phase_every == 0 else 0
	var yaw: float = _player.pivot.rotation.y + 0.01
	_player.submit_frame(InputFrame.make(0, Vector2.ZERO, yaw, b))


func _spawn(count: int) -> void:
	var center: Vector3 = _player.global_position
	for i in count:
		var angle := TAU * float(i) / float(count)
		var radius := 7.0 + float(i % 4) * 2.0
		var pos := center + Vector3(cos(angle), 0.0, sin(angle)) * radius
		_manager.call("_spawn_enemy", {"type": TYPES[i % TYPES.size()], "elite": i % 10 == 0, "affix": ""}, pos)


## Le héros ne meurt pas et l'écran des cartes ne met pas la mesure en pause.
func _keep_alive() -> void:
	var tree := get_tree()
	if tree.paused and tree.current_scene:
		var ui := tree.current_scene.get_node_or_null("LevelUpUI")
		if ui and bool(ui.get("_open")):
			ui.set("_opened_ms", -100000)
			ui.call("_pick", 0)
		if tree.paused:
			var srv := tree.current_scene.get_node_or_null("MatchServer")
			if srv:
				srv.call("set_paused", false)
			tree.paused = false
	if _player and is_instance_valid(_player):
		_player.set("_hurt_ticks", 600)
		_player.set("health", float(_player.get("max_health")))


func _free_framerate() -> void:
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0


func _restore_settings() -> void:
	var settings := get_tree().root.get_node_or_null("Settings")
	if settings and settings.has_method("apply_video"):
		settings.call("apply_video")


## Lancé depuis l'éditeur : rapport dans `production/qa/perf/` du projet (à garder dans le dépôt) ;
## sinon dans le dossier utilisateur du jeu.
func _write_report(text: String) -> String:
	var stamp := Time.get_datetime_string_from_system(false, false).replace(":", "-").replace("T", "_")
	var dir := "res://production/qa/perf" if OS.has_feature("editor") else "user://perf"
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(dir))
	var path := "%s/arena_%d_ennemis_%s.md" % [dir, enemies, stamp]
	var f := FileAccess.open(path, FileAccess.WRITE)
	if f == null:
		return "(écriture impossible : %s)" % path
	f.store_string(text)
	f.close()
	return ProjectSettings.globalize_path(path)


func _short_summary() -> String:
	var out: PackedStringArray = []
	for row in _results:
		var cells := row.split("|", false)
		if cells.size() >= 11:
			out.append("%s : %s images/s, 95e centile %s ms → %s" % [
				cells[0].strip_edges(), cells[1].strip_edges(), cells[4].strip_edges(), cells[10].strip_edges()])
	return "\n".join(out)


func _max(values: Array) -> float:
	var m := 0.0
	for v in values:
		m = maxf(m, float(v))
	return m
