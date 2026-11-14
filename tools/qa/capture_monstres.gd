extends SceneTree
## Captures des monstres (Chantier 3, 2026-11-14) dans l'arène, avec le rendu du jeu :
##   (a) planche studio des 4 ennemis côte à côte (trois quarts face) ;
##   (b) pour chaque ennemi, ses poses idle / move / attack_windup / attack / hit / death (échantillonnées au milieu
##       du clip, ou à l'instant clé de l'attaque), si son modèle est animé ;
##   (c) la vue de la caméra de jeu (plongée derrière le héros) avec une vague d'ennemis qui attaquent.
## xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy \
##     -s res://tools/qa/capture_monstres.gd -- <suffixe> [studio] [poses] [jeu]
## Fichiers : production/qa/evidence/monstres-<vue>-<suffixe>.png

const OUT := "res://production/qa/evidence/"
const ARENA := "res://src/levels/arena/arena.tscn"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const TYPES := ["faucheur", "tireur", "tank", "petard"]
## Instant échantillonné dans chaque clip (fraction de sa durée) : milieu, sauf l'attaque (impact) et la mort (fin).
const POSES := {"idle": 0.5, "move": 0.25, "attack_windup": 0.9, "attack": 0.2, "hit": 0.3, "death": 0.97}

var _manager: Node
var _player: CharacterBody3D


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := Array(OS.get_cmdline_user_args())
	var tag := "apres" if args.is_empty() else str(args.pop_front())
	var views: Array = args if not args.is_empty() else ["studio", "poses", "jeu"]
	change_scene_to_file(ARENA)
	for i in 40:
		await process_frame
	_player = get_first_node_in_group("player") as CharacterBody3D
	_manager = current_scene.get_node("WaveManager")
	_manager.call("_enter", _manager.Phase.BREAK)
	_manager.set_physics_process(false)
	_player.set("_hurt_ticks", 100000)
	_hud(false)   # planches studio et poses sans interface
	if views.has("studio"):
		await _studio(tag)
	if views.has("poses"):
		await _poses(tag)
	_hud(true)
	if views.has("jeu"):
		await _game_view(tag)
	quit()


## Ennemi figé (IA et physique arrêtées) posé à `pos`, tourné vers `yaw`.
func _frozen(type: String, pos: Vector3, yaw: float) -> Node3D:
	_manager.call("_spawn_enemy", {"type": type, "elite": false, "affix": ""}, pos)
	var enemies := get_nodes_in_group("enemy")
	var e := enemies[-1] as Node3D
	e.position.y -= 0.3   # le directeur fait apparaître 30 cm au-dessus du sol
	e.process_mode = Node.PROCESS_MODE_DISABLED
	return e


func _settle(e: Node3D, yaw: float) -> void:
	var body := e.get_node("Body") as Node3D
	body.scale = Vector3.ONE
	body.rotation.y = PI + yaw   # l’avant des ennemis est −Z : demi-tour pour qu’ils regardent la caméra
	e.get_node("HealthBar3D").visible = false


func _studio(tag: String) -> void:
	var center := _player.global_position + Vector3(0.0, 0.0, -14.0)
	var list: Array[Node3D] = []
	for i in TYPES.size():
		list.append(_frozen(TYPES[i], center + Vector3((i - 1.5) * 2.6, 0.0, 0.0), 0.0))
	await _frames(4)
	for e in list:
		_settle(e, deg_to_rad(-25.0))   # avant (−Z) tourné de trois quarts vers la caméra
		_pose(e, "idle", 0.5)
	var cam := Camera3D.new()
	cam.fov = 30.0
	root.add_child(cam)
	cam.current = true
	cam.global_position = center + Vector3(0.0, 2.4, 11.0)
	cam.look_at(center + Vector3(0.0, 0.95, 0.0))
	_save(await _grab(), "monstres-studio-%s" % tag)
	cam.queue_free()
	for e in list:
		e.queue_free()
	await _frames(2)


func _poses(tag: String) -> void:
	for type: String in TYPES:
		var spot := _player.global_position + Vector3(0.0, 0.0, -14.0)
		var e := _frozen(type, spot, 0.0)
		await _frames(4)
		_settle(e, deg_to_rad(30.0))
		var anim := e.find_child("AnimationPlayer", true, false) as AnimationPlayer
		if anim == null:
			print("POSES ", type, " : pas d'AnimationPlayer (modèle sans squelette)")
			e.queue_free()
			continue
		var cam := Camera3D.new()
		cam.fov = 34.0
		root.add_child(cam)
		cam.current = true
		var h: float = {"petard": 0.6, "tank": 1.2}.get(type, 1.0)
		var dist: float = {"petard": 3.0, "tank": 6.4}.get(type, 4.8)
		cam.global_position = spot + Vector3(0.0, h + 1.1, dist)
		cam.look_at(spot + Vector3(0.0, h * 0.85, 0.0))
		var tiles: Array[Image] = []
		for clip: String in POSES:
			_pose(e, clip, float(POSES[clip]))
			tiles.append(await _grab())
		cam.queue_free()
		e.queue_free()
		var size := tiles[0].get_size()
		var crop := Vector2i(int(size.y * 0.55), size.y)
		var sheet := Image.create(crop.x * tiles.size(), size.y, false, Image.FORMAT_RGB8)
		for i in tiles.size():
			sheet.blit_rect(tiles[i], Rect2i(Vector2i((size.x - crop.x) / 2, 0), crop), Vector2i(i * crop.x, 0))
		sheet.resize(sheet.get_width() / 2, sheet.get_height() / 2, Image.INTERPOLATE_LANCZOS)
		_save(sheet, "monstres-poses-%s-%s" % [type, tag])
		await _frames(2)


func _pose(e: Node3D, clip: String, at: float) -> void:
	var anim := e.find_child("AnimationPlayer", true, false) as AnimationPlayer
	if anim == null or not anim.has_animation(clip):
		return
	anim.play(clip, 0.0)
	anim.seek(anim.get_animation(clip).length * at, true)


## Vue de la caméra de jeu : une vague autour du héros, IA active (ils approchent, préparent et frappent).
func _game_view(tag: String) -> void:
	var c := _player.global_position
	var n := 14
	for i in n:
		var a := TAU * float(i) / float(n) + 0.3
		var r := 4.5 + float(i % 3) * 2.0
		_manager.call("_spawn_enemy", {"type": TYPES[i % TYPES.size()], "elite": i == 5, "affix": ""},
				c + Vector3(cos(a), 0.0, sin(a)) * r)
	for i in 45:
		_player.set("health", float(_player.get("max_health")))
		_player.submit_frame(InputFrame.make(0, Vector2.ZERO, _player.pivot.rotation.y, 0))
		await physics_frame
	_save(await _grab(), "monstres-jeu-%s" % tag)
	for i in 18:
		_player.set("health", float(_player.get("max_health")))
		_player.submit_frame(InputFrame.make(0, Vector2.ZERO, _player.pivot.rotation.y, 0))
		await physics_frame
	_save(await _grab(), "monstres-jeu2-%s" % tag)


func _hud(on: bool) -> void:
	for layer in current_scene.find_children("*", "CanvasLayer", true, false):
		(layer as CanvasLayer).visible = on


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _grab() -> Image:
	await _frames(3)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	return img


func _save(img: Image, name: String) -> void:
	print("SHOT ", name, " ", img.save_png(ProjectSettings.globalize_path(OUT + name + ".png")))
