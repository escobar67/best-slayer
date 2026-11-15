extends SceneTree
## Gros plans des états visuels des ennemis depuis la caméra de jeu (visuels du combat, 2026-11-15) : les quatre
## types côte à côte, figés, au repos, en préparation d'attaque (éclat maximal) et au moment d'un coup reçu, puis
## une mort. Sert à comparer l'ancien aplat de couleur et le liseré lumineux.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 -s res://tools/qa/capture_combat_etats.gd -- <suffixe>

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-15"
const SCENES := ["res://src/gameplay/enemies/enemy.tscn", "res://src/gameplay/enemies/enemy_ranged.tscn",
	"res://src/gameplay/enemies/tank.tscn", "res://src/gameplay/enemies/petard.tscn"]

var _suffix := "apres"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(1)
	var img := root.get_viewport().get_texture().get_image()
	var file := "combat-etats-%s-%s-%s.png" % [name, _suffix, DATE]
	print("SHOT ", file, " ", img.save_png(ProjectSettings.globalize_path(OUT + file)))


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(12)
	var arena := current_scene
	arena.get_node("WaveManager").set_physics_process(false)
	var player := get_first_node_in_group("player") as Node3D
	var cam := player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	var enemies: Array[Node3D] = []
	for i in SCENES.size():
		var e := (load(SCENES[i]) as PackedScene).instantiate() as Node3D
		arena.add_child(e)
		e.global_position = player.global_position + fwd * 5.0 + right * (float(i) - 1.5) * 2.4
		e.set_physics_process(false)
		enemies.append(e)
	await create_timer(0.6).timeout
	for e in enemies:
		e.look_at(player.global_position, Vector3.UP, true)
	await _shot("1-repos")
	for e in enemies:
		e.call("set_glow", 4.0)
	await _wait(2)
	await _shot("2-preparation")
	for e in enemies:
		e.call("set_glow", 0.0)
	await _wait(2)
	var combat := load("res://src/gameplay/combat/combat.gd")
	# Le rendu logiciel tourne à quelques images par seconde : on ralentit le temps pour saisir le flash du coup
	Engine.time_scale = 0.05
	for e in enemies:
		combat.call("hit", e, 1.0, player.global_position, 0.0, {"team": "hero", "source": player})
	await _wait(1)
	await _shot("3-coup")
	Engine.time_scale = 1.0
	await create_timer(0.8).timeout
	Engine.time_scale = 0.1
	combat.call("hit", enemies[0], 9999.0, player.global_position, 0.0, {"team": "hero", "source": player})
	await _wait(1)
	await _shot("4-mort")
	Engine.time_scale = 1.0
	quit()
