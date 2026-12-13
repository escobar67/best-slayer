extends SceneTree
## Captures de la chaîne vivante du Contremaître robot (2026-12-09) : modèle `bos_contremaitre_robot.glb` à l'échelle
## de jeu (×2,1, `bosses.json > contremaitre > model.scale`), caméra de jeu en surplomb, boss qui charge de côté, freine,
## puis pivote. Chaque image montre où traîne la chaîne. Pas fixe de 1/60 s : images reproductibles.
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 -s res://tools/qa/capture_chaine_robot.gd
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_chaine_robot.gd

const OUT := "res://production/qa/evidence/chaine-robot-2026-12-09/"
const ChaineVivante := preload("res://src/gameplay/bosses/chaine_vivante.gd")
const DT := 1.0 / 60.0

var _root: Node3D
var _boss: Node3D
var _sk: Skeleton3D
var _chain: Node


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	_root = Node3D.new()
	root.add_child(_root)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.16, 0.16, 0.18)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.55, 0.55, 0.6)
	_root.add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-55, 30, 0)
	sun.light_energy = 1.4
	_root.add_child(sun)
	var floor_mi := MeshInstance3D.new()
	var pm := PlaneMesh.new()
	pm.size = Vector2(60, 60)
	floor_mi.mesh = pm
	var fm := StandardMaterial3D.new()
	fm.albedo_color = Color(0.22, 0.21, 0.2)
	floor_mi.material_override = fm
	_root.add_child(floor_mi)
	var data: Dictionary = (load("res://src/core/game_data.gd") as GDScript).call("get_domain", "bosses")
	var cfg: Dictionary = data.contremaitre
	_boss = Node3D.new()
	_root.add_child(_boss)
	var model := (load("res://assets/models/bosses/bos_contremaitre_robot.glb") as PackedScene).instantiate() as Node3D
	model.scale = Vector3.ONE * float(cfg.model.scale)
	_boss.add_child(model)
	_sk = model.find_child("Skeleton3D", true, false) as Skeleton3D
	_chain = ChaineVivante.install(model, cfg.chaine_vivante)
	_sk.modifier_callback_mode_process = Skeleton3D.MODIFIER_CALLBACK_MODE_PROCESS_MANUAL
	_chain.set_process(false)
	var cam := Camera3D.new()
	cam.fov = 50
	_root.add_child(cam)
	cam.look_at_from_position(Vector3(0, 9, 17), Vector3(0, 3, 0))
	# Scénario : repos, charge vers la droite, freinage, pivot sur place
	await _steps(30, Vector3.ZERO, 0.0)
	await _shot("1-repos")
	await _steps(24, Vector3(-7, 0, 0), 0.0)
	await _shot("2-charge")
	await _steps(10, Vector3.ZERO, 0.0)
	await _shot("3-freinage")
	await _steps(14, Vector3.ZERO, 0.0)
	await _shot("4-balancier")
	await _steps(20, Vector3.ZERO, 200.0)
	await _shot("5-pivot")
	await _steps(120, Vector3.ZERO, 0.0)
	await _shot("6-retombee")
	quit()


func _steps(n: int, vel: Vector3, yaw_deg_s: float) -> void:
	for k in n:
		_boss.global_position += vel * DT
		_boss.rotate_y(deg_to_rad(yaw_deg_s) * DT)
		_chain.call("advance", DT)
		_sk.advance(DT)
		await process_frame


func _shot(name: String) -> void:
	await process_frame
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	img.save_jpg(ProjectSettings.globalize_path(OUT + name + ".jpg"), 0.85)
	print("capture ", name)
