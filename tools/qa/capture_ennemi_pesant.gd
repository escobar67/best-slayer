extends SceneTree
## Planche « attaque ennemie pesante » (2026-11-26) depuis la caméra de jeu : un ennemi de profil à côté du héros
## (invulnérable) attaque ; une image toutes les 4 images de jeu de la préparation à la fin de la récupération.
## `poids 0` retire les réglages de poids de l'animateur de cet ennemi pour l'image « avant ».
##   xvfb-run -a -s "-screen 0 1600x900x24" godot --path . --rendering-driver vulkan --resolution 1600x900 \
##     --fixed-fps 60 --audio-driver Dummy -s res://tools/qa/capture_ennemi_pesant.gd -- <type> <poids 0|1>

const OUT := "res://production/qa/evidence/"
const SCENES := {"faucheur": "res://src/gameplay/enemies/enemy.tscn", "tank": "res://src/gameplay/enemies/tank.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn"}
const WINDUP := 2
const RECOVER := 4

var _type := "faucheur"
var _weight := 1


func _initialize() -> void:
	var a := OS.get_cmdline_user_args()
	if a.size() > 0:
		_type = a[0]
	if a.size() > 1:
		_weight = int(a[1])
	_run.call_deferred()


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	for i in 12:
		await process_frame
	var arena := current_scene
	(arena.get_node("WaveManager") as Node).set_physics_process(false)
	var hero := get_first_node_in_group("player") as Node3D
	hero.set("hub_mode", true)
	var cam := hero.get("camera") as Camera3D
	var side := cam.global_basis.x
	side.y = 0.0
	var e := (load(SCENES[_type]) as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 50.0)
	arena.add_child(e)
	e.global_position = hero.global_position + side.normalized() * 4.0 - cam.global_basis.z * 1.5
	await process_frame
	if _weight == 0:
		(e.get("body") as Node3D).get_node("Model").set("_weight", {})   # sans poids : ancien comportement
	var frames: Array[Image] = []
	var started := false
	for k in 600:
		await process_frame
		var ph := int(e.get("ai_phase"))
		if ph == WINDUP:
			started = true
		if started and k % 4 == 0:
			var img := root.get_viewport().get_texture().get_image()
			var p := cam.unproject_position(e.global_position + Vector3.UP)
			var r := Rect2i(int(p.x) - 220, int(p.y) - 240, 440, 380)
			frames.append(img.get_region(r))
		if started and ph != WINDUP and ph != RECOVER and ph != 3:
			break
		if frames.size() >= 16:
			break
	var sheet := Image.create(440 * 8, 380 * 2, false, Image.FORMAT_RGB8)
	for i in frames.size():
		frames[i].convert(Image.FORMAT_RGB8)
		sheet.blit_rect(frames[i], Rect2i(0, 0, 440, 380), Vector2i((i % 8) * 440, (i / 8) * 380))
	var file := "ennemi-pesant-%s-%s-2026-11-26.jpg" % [_type, "apres" if _weight == 1 else "avant"]
	print("SHOT ", file, " ", sheet.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.85), " images=", frames.size())
	quit()
