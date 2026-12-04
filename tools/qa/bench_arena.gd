extends SceneTree
## Banc de mesure de l'arène (audit du 2026-11-13) : coût CPU d'une image (script + physique) avec beaucoup d'ennemis.
## Sans rendu : mesure la simulation, pas la carte graphique. À lancer avec --fixed-fps 60 pour que chaque image
## avance de 1/60 s quel que soit le temps réel (la durée réelle d'une image = son coût).
## Linux : <godot> --headless --path . --fixed-fps 60 --audio-driver Dummy -s res://tools/qa/bench_arena.gd -- <héros> <ennemis>
## Sortie : lignes « BENCH … » (moyenne, 95e centile, pire image en ms ; nœuds ; objets ; orphelins).
## Mode rendu (audit 2026-12-04, point 47) : 4e argument « rendu », AVEC écran (pas de --headless). Après l'arrivée des
## ennemis, mesure le temps d'image complet (rendu compris) pour chaque pile vidéo de RENDER_CONFIGS.
## Linux : xvfb-run -a -s "-screen 0 2560x1440x24" <godot> --path . --fixed-fps 60 --rendering-driver opengl3
##   --audio-driver Dummy -s res://tools/qa/bench_arena.gd -- fantassin 60 0.3 rendu

const ARENA := "res://src/levels/arena/arena.tscn"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const TYPES := ["faucheur", "tireur", "tank", "petard"]

var _hero := "fantassin"
var _count := 60
## Facteur sur le nombre d'images mesurées (rendu logiciel : 0,2 suffit).
var _scale := 1.0
## Balayage des piles vidéo (4e argument « rendu »).
var _render_sweep := false
## Piles comparées en mode rendu : réglages vidéo posés via Settings (jamais écrits : begin_edit sans end_edit).
const RENDER_CONFIGS := [
	{"label": "ancien defaut MSAA2x+TAA", "video": {"msaa_3d": 1, "taa": true, "scale_3d": 1.0, "native_resolution": false}},
	{"label": "nouveau defaut TAA", "video": {"msaa_3d": 0, "taa": true, "scale_3d": 1.0, "native_resolution": false}},
	{"label": "TAA echelle 0,75", "video": {"msaa_3d": 0, "taa": true, "scale_3d": 0.75, "native_resolution": false}},
	{"label": "resolution native TAA", "video": {"msaa_3d": 0, "taa": true, "scale_3d": 1.0, "native_resolution": true}},
	{"label": "sans lissage", "video": {"msaa_3d": 0, "taa": false, "scale_3d": 1.0, "native_resolution": false}},
]
var _player: CharacterBody3D
var _manager: Node


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_hero = str(args[0])
	if args.size() > 1:
		_count = int(args[1])
	if args.size() > 2:
		_scale = float(args[2])
	if args.size() > 3:
		_render_sweep = str(args[3]) == "rendu"
	_run.call_deferred()


func _frames(n: int, buttons_every := 0, buttons := 0) -> Array[float]:
	n = maxi(int(n * _scale), 10)
	var costs: Array[float] = []
	var last := Time.get_ticks_usec()
	for i in n:
		_keep_alive()
		var b := buttons if buttons_every > 0 and i % buttons_every == 0 else 0
		if _player and is_instance_valid(_player):
			_player.submit_frame(InputFrame.make(0, Vector2.ZERO, _player.pivot.rotation.y + i * 0.01, b))
		await physics_frame
		var now := Time.get_ticks_usec()
		costs.append((now - last) / 1000.0)
		last = now
	return costs


func _keep_alive() -> void:
	# Montée de niveau : l'écran des cartes met le jeu en pause en solo ; le banc la referme aussitôt
	if paused:
		var ui := current_scene.get_node_or_null("LevelUpUI")
		if ui and bool(ui.get("_open")):
			ui.set("_opened_ms", -100000)
			ui.call("_pick", 0)
		if paused:
			var srv := current_scene.get_node_or_null("MatchServer")
			if srv:
				srv.call("set_paused", false)
			paused = false
	if _player and is_instance_valid(_player):
		_player.set("_hurt_ticks", 600)
		_player.set("health", float(_player.get("max_health")))


func _report(label: String, costs: Array[float]) -> void:
	var sorted := costs.duplicate()
	sorted.sort()
	var total := 0.0
	for c in costs:
		total += c
	var p95: float = sorted[int(sorted.size() * 0.95)]
	print("BENCH %-28s moy %6.2f ms  p95 %6.2f ms  pire %6.2f ms  | appels de dessin %d  objets rendus %d  lumières %d | nœuds %d  objets %d  orphelins %d  ennemis %d" % [
		label, total / costs.size(), p95, sorted[-1],
		Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME),
		Performance.get_monitor(Performance.RENDER_TOTAL_OBJECTS_IN_FRAME),
		_count_lights(),
		Performance.get_monitor(Performance.OBJECT_NODE_COUNT),
		Performance.get_monitor(Performance.OBJECT_COUNT),
		Performance.get_monitor(Performance.OBJECT_ORPHAN_NODE_COUNT),
		get_nodes_in_group("enemy").size()])


func _count_lights() -> int:
	return current_scene.find_children("*", "Light3D", true, false).size() if current_scene else 0


func _spawn(count: int) -> void:
	var center: Vector3 = _player.global_position
	for i in count:
		var angle := TAU * float(i) / float(count)
		var radius := 9.0 + float(i % 4) * 2.5
		var pos := center + Vector3(cos(angle), 0.0, sin(angle)) * radius
		_manager.call("_spawn_enemy", {"type": TYPES[i % TYPES.size()], "elite": i % 10 == 0, "affix": ""}, pos)


func _run() -> void:
	root.get_node("MatchSettings").set("hero", _hero)
	change_scene_to_file(ARENA)
	for i in 30:
		await process_frame
	_player = get_first_node_in_group("player") as CharacterBody3D
	_manager = current_scene.get_node("WaveManager")
	# Le directeur de vagues reste en pause : on contrôle le nombre d'ennemis
	_manager.call("_enter", _manager.Phase.BREAK)
	_manager.set_physics_process(false)
	_report("arene vide", await _frames(240))
	_spawn(_count / 2)
	_report("%d ennemis" % (_count / 2), await _frames(300))
	_spawn(_count - _count / 2)
	_report("%d ennemis" % _count, await _frames(300))
	if _render_sweep:
		await _sweep_render()
		quit()
		return
	_report("%d ennemis + combo" % _count, await _frames(300, 6, InputFrame.ATTACK))
	_report("%d ennemis + competence" % _count, await _frames(300, 30, InputFrame.SKILL))
	# Fuite : après une longue période de combat, les objets reviennent-ils au niveau de départ ?
	_report("combat long", await _frames(1200, 5, InputFrame.ATTACK))
	for e in get_nodes_in_group("enemy"):
		e.queue_free()
	_report("apres nettoyage", await _frames(180))
	quit()


## Mesure chaque pile de RENDER_CONFIGS avec les ennemis présents (combo en continu pour animer l'écran).
func _sweep_render() -> void:
	var settings := root.get_node("Settings")
	settings.call("begin_edit")   # aucune écriture de settings.cfg pendant le banc
	var vp := root.get_viewport()
	print("BENCH fenetre %s  rendu %s" % [DisplayServer.window_get_size(), RenderingServer.get_current_rendering_method()])
	for cfg: Dictionary in RENDER_CONFIGS:
		var video: Dictionary = cfg["video"]
		for k: String in video:
			settings.call("set_video", k, video[k])
		await _frames(60)   # chauffe : historique du TAA, caches de shaders
		var label := "%s [msaa %d taa %s echelle %.2f mode %d]" % [cfg["label"], vp.msaa_3d, vp.use_taa,
			vp.scaling_3d_scale, vp.scaling_3d_mode]
		_report(label, await _frames(300, 6, InputFrame.ATTACK))
