extends SceneTree
## Petits ennemis en pantin, EN JEU, caméra de jeu (2026-12-30) : une rangée d'ennemis est tuée d'un coup lourd, vues
## prises pendant la chute. Affiche aussi le coût de la physique avec le plafond de pantins atteint.
## xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 960x540 --fixed-fps 60 \
##   --audio-driver Dummy -s res://tools/qa/capture_pantins.gd -- <dossier absolu> [carte.tscn] [lourd|leger] [ids,…] [profil]

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const SCENES := {"faucheur": "enemy", "tank": "tank", "tireur": "enemy_ranged", "petard": "petard", "fissureur": "fissureur", "soigneur": "soigneur", "volant": "volant"}

var _out := "/tmp"
var _player: Node3D
var _tag := ""


func _initialize() -> void:
	_run.call_deferred()


func _hold(ticks: int) -> void:
	for f in ticks:
		_player.call("submit_frame", InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), 0))
		await physics_frame


func _shot(name: String) -> void:
	if _tag.ends_with("profil"):   # étincelles figées entre deux vues : elles cacheraient le corps
		for n: Node3D in root.find_children("*", "GPUParticles3D", true, false):
			n.visible = false
		for ui: CanvasLayer in root.find_children("*", "CanvasLayer", true, false):
			ui.visible = false
	RenderingServer.render_loop_enabled = true
	await process_frame
	await process_frame
	root.get_viewport().get_texture().get_image().save_jpg(_out.path_join("pantins-%s-%s.jpg" % [_tag, name]), 0.9)
	RenderingServer.render_loop_enabled = false   # à retirer si le jeu dépend de particules GPU entre les vues


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	_out = args[0]
	var map := args[1] if args.size() > 1 else "res://src/levels/arena/arena_jour.tscn"
	var heavy := args.size() < 3 or args[2] != "leger"
	var ids := Array(args[3].split(",")) if args.size() > 3 else ["faucheur", "tank", "tireur", "petard", "fissureur", "faucheur"]
	_tag = ("lourd" if heavy else "leger") + ("-" + ids[0] if ids.size() < 6 else "")
	DirAccess.make_dir_recursive_absolute(_out)
	RenderingServer.render_loop_enabled = false
	(root.get_node("Settings").get("video") as Dictionary)["colorblind_mode"] = "none"
	root.get_node("MatchSettings").set("mutators", "off")
	change_scene_to_file(map)
	for i in 12:
		await process_frame
	current_scene.get_node("WaveManager").set_physics_process(false)
	_player = get_first_node_in_group("player") as Node3D
	await _hold(150)
	var pivot := _player.get("pivot") as Node3D
	var ahead := -pivot.global_basis.z
	var side := pivot.global_basis.x
	var crowd: Array[Node3D] = []
	for i in ids.size():
		var e := (load("res://src/gameplay/enemies/%s.tscn" % SCENES[ids[i]]) as PackedScene).instantiate() as Node3D
		current_scene.get_node("WaveManager").add_child(e)
		var row := i / 6
		e.global_position = _player.global_position + ahead * (4.2 + row * 1.6) + side * ((i % 6) - (mini(ids.size(), 6) - 1) * 0.5) * 1.35 + Vector3.UP * 0.6
		e.look_at(Vector3(_player.global_position.x, e.global_position.y, _player.global_position.z))
		crowd.append(e)
	await _hold(18)
	if args.size() > 4 and args[4] == "profil":   # vue de côté rapprochée : juger la chute, pas le cadrage du jeu
		var cam := Camera3D.new()
		current_scene.add_child(cam)
		var mid := _player.global_position + ahead * 6.0
		cam.fov = 60.0
		cam.look_at_from_position(mid + side * 6.2 + Vector3.UP * 2.6, mid + Vector3.UP * 0.3, Vector3.UP)
		cam.make_current()
		_tag += "-profil"
	await _shot("0")
	var hit: GDScript = load("res://src/gameplay/combat/combat.gd")
	for e in crowd:
		if is_instance_valid(e):
			hit.call("hit", e, 100000.0, _player.global_position, 10.0, {"empowered": heavy})
			print("tué ", e.get("enemy_id"), " lourd=", e.get("last_hit_heavy"))
	var slow := 0.0
	for k in 7:
		for t in [6, 8, 10, 12, 14, 16, 14][k]:
			var t0 := Time.get_ticks_usec()
			await _hold(1)
			slow = maxf(slow, (Time.get_ticks_usec() - t0) / 1000.0)
		await _shot(str(k + 1))
	print("pantins au plus : ", get_node_count_in_group(&"pantins_ennemis"), " ; tick le plus long (ms, sans rendu) : ", snappedf(slow, 0.1))
	print("CAPTURES OK")
	quit()
