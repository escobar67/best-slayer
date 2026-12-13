extends SceneTree
## Audit AAA 2026-12-09, constat 9 : un héros dans l'arène, vu de la caméra de jeu (derrière le héros, rapprochée),
## à dix moments de son kit et de sa locomotion. Ligne du haut = avant (clips accélérés : bibliothèque du kit coupée,
## `HeroAnimator.kit` / `RosterAnimator.kit_ready`), ligne du bas = après (clips dédiés joués à vitesse 1, réaction au
## coup par direction). Démarrage, arrêt, coup 1, finisher, compétence, dash, saut, réception, coup reçu de côté,
## gros coup. Le fichier `.txt` voisin liste le clip, l'instant et la vitesse du lecteur à chaque image.
##   xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##     --audio-driver Dummy -s res://tools/qa/capture_kit_heros_jeu.gd -- <fichier.jpg> [<héros>]
## Héros : fantassin (défaut), severe, demain_9, breche.

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const ARENA := "res://src/levels/arena/arena.tscn"
const TILE := Vector2i(300, 380)
const MOMENTS := ["démarrage", "arrêt", "coup 1", "finisher", "compétence", "dash", "saut", "réception",
	"coup de côté", "gros coup"]

var _player: CharacterBody3D
var _label: Label
var _hero_id := "fantassin"
var _log := PackedStringArray()


## Animateur du héros (Fantassin : HeroAnimator ; roster : RosterAnimator) et son interrupteur de clips dédiés.
func _animator() -> Node:
	var a := _player.get_node_or_null("HeroAnimator")
	return a if a != null else _player.get_node_or_null("RosterAnimator")


func _kit_flag() -> String:
	return "kit" if _player.get_node_or_null("HeroAnimator") != null else "kit_ready"


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var out: String = args[0] if args.size() > 0 else "/tmp/kit-jeu.jpg"
	if args.size() > 1:
		_hero_id = args[1]
	var sheet := Image.create(TILE.x * MOMENTS.size(), TILE.y * 2, false, Image.FORMAT_RGB8)
	for row in 2:
		await _load_arena()
		var animator := _animator()
		if animator != null and row == 0:
			animator.set(_kit_flag(), false)   # avant : l'ancien chemin (clips accélérés pour tenir la durée)
		print("ligne ", row, " kit=", animator.get(_kit_flag()) if animator else null)
		var shots := await _sequence(("AVANT " if row == 0 else "APRÈS "))
		for col in shots.size():
			sheet.blit_rect(shots[col], Rect2i(Vector2i.ZERO, TILE), Vector2i(TILE.x * col, TILE.y * row))
	DirAccess.make_dir_recursive_absolute(out.get_base_dir())
	print("SHOT ", out, " ", sheet.save_jpg(out, 0.85))
	var f := FileAccess.open(out.get_basename() + ".txt", FileAccess.WRITE)
	f.store_string("\n".join(_log) + "\n")
	quit()


func _load_arena() -> void:
	root.get_node("MatchSettings").set("hero", _hero_id)
	root.get_node("MatchSettings").set("seed", 1234)
	change_scene_to_file(ARENA)
	for i in 120:
		await process_frame
		if current_scene and current_scene.has_node("WaveManager"):
			current_scene.get_node("WaveManager").process_mode = Node.PROCESS_MODE_DISABLED
		_clear_enemies()
	_player = get_first_node_in_group("player") as CharacterBody3D
	_player.spring_arm.spring_length = 3.2
	_player.spring_arm.rotation.x = deg_to_rad(-18.0)
	if _label == null or not is_instance_valid(_label):
		_label = Label.new()
		_label.add_theme_font_size_override("font_size", 18)
		_label.position = Vector2(int(1280 * 0.42) - 140, int(720 * 0.3) + 4)
		var layer := CanvasLayer.new()
		layer.layer = 100
		layer.add_child(_label)
		root.add_child(layer)
	await _ticks(60)


func _sequence(tag: String) -> Array:
	var shots := []
	var fwd := Vector2(0.0, -1.0)
	_label.text = tag + MOMENTS[0]
	await _ticks(9, 0, fwd)
	shots.append(await _grab())
	await _ticks(30, 0, fwd)
	for i in 30:   # arrêt : quelques images après que la vitesse est retombée
		await _ticks(1)
		if Vector2(_player.velocity.x, _player.velocity.z).length() < 0.6:
			break
	await _ticks(5)
	_label.text = tag + MOMENTS[1]
	shots.append(await _grab())
	await _ticks(40)
	_label.text = tag + MOMENTS[2]
	await _ticks(4, InputFrame.ATTACK)
	shots.append(await _grab())
	await _ticks(12)
	await _ticks(16, InputFrame.ATTACK)
	await _ticks(24, InputFrame.ATTACK)
	_label.text = tag + MOMENTS[3]
	shots.append(await _grab())
	await _ticks(50)
	_label.text = tag + MOMENTS[4]
	await _ticks(11, InputFrame.SKILL)
	shots.append(await _grab())
	await _ticks(60)
	_label.text = tag + MOMENTS[5]
	await _ticks(6, InputFrame.DASH, fwd)
	shots.append(await _grab())
	await _ticks(40)
	_label.text = tag + MOMENTS[6]
	await _ticks(12, InputFrame.JUMP)
	shots.append(await _grab())
	for i in 90:
		await _ticks(1)
		if _player.is_on_floor():
			break
	await _ticks(4)
	_label.text = tag + MOMENTS[7]
	shots.append(await _grab())
	await _ticks(40)
	_label.text = tag + MOMENTS[8]
	_hurt(_player.global_position + _player.body.global_basis.x * 2.0, 6.0)
	await _ticks(7)
	shots.append(await _grab())
	await _ticks(60)
	_label.text = tag + MOMENTS[9]
	_hurt(_player.global_position - _player.body.global_basis.z * 2.0, 14.0)
	await _ticks(10)
	shots.append(await _grab())
	return shots


## Coup reçu joué pour la présentation seulement (signaux lus par l'animateur ; ni dégâts ni recul).
func _hurt(origin: Vector3, knockback: float) -> void:
	_player.health_changed.emit(100.0, 100.0)
	_player.health_changed.emit(90.0, 100.0)
	_player.hurt.emit(origin, knockback)


func _ticks(count: int, buttons := 0, move := Vector2.ZERO) -> void:
	for i in count:
		_player.submit_frame(InputFrame.make(0, move, _player.pivot.rotation.y, buttons if i == 0 else 0))
		await physics_frame


func _clear_enemies() -> void:
	for group in ["enemy", "enemy_projectile"]:
		for node in get_nodes_in_group(group):
			node.queue_free()


func _grab() -> Image:
	await process_frame
	var ap := _animator().call("anim_player") as AnimationPlayer
	var line := "  %s : %s à %.2f s, vitesse %.2f" % [_label.text, ap.assigned_animation, ap.current_animation_position,
		ap.speed_scale]
	print(line)
	_log.append(line)
	await RenderingServer.frame_post_draw
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	var size := img.get_size()
	# Recadrage serré sur le héros (la caméra de jeu le montre au tiers bas de l'écran)
	var h := int(size.y * 0.56)
	var w := int(h * float(TILE.x) / float(TILE.y))
	var crop := img.get_region(Rect2i(int(size.x * 0.42) - w / 2, int(size.y * 0.3), w, h))
	crop.resize(TILE.x, TILE.y, Image.INTERPOLATE_LANCZOS)
	return crop
