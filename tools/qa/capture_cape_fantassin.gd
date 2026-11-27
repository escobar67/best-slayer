extends SceneTree
## Cape vivante du Fantassin en mouvement (2026-11-27), modèle seul sur un sol quadrillé, caméra qui le suit :
## course, arrêt, dash, virage, attaques, idle et variantes (mêmes moments que `mesure_cape_fantassin.gd`).
## xvfb-run -a <godot> --fixed-fps 30 --path . --rendering-driver opengl3 --resolution 900x700 --audio-driver Dummy \
##   -s res://tools/qa/capture_cape_fantassin.gd -- <préfixe absolu> [vue : profil|dos|jeu] [scenario|variantes]
## Fichiers : <préfixe>-<nn>-<moment>.jpg. Vue « jeu » = caméra de jeu (80°, 3,9 m derrière, 10° de plongée).

const MODEL := "res://assets/models/characters/chr_fantassin_anim.glb"
const HeroAnimator := preload("res://src/gameplay/player/hero_animator.gd")
const CapeVivante := preload("res://src/gameplay/player/cape_vivante.gd")
const FPS := 30.0
## [nom, durée (s), vitesse (m/s), clip, virage (°/s), vitesse de lecture, [fractions où photographier]]
const SCENARIO := [
	["repos", 1.0, 0.0, "posture/idle", 0.0, 1.0, [0.9]],
	["course", 1.6, 7.0, "run", 0.0, 1.0, [0.35, 0.7, 1.0]],
	["arret", 1.6, 0.0, "posture/idle", 0.0, 1.0, [0.1, 0.3, 0.6, 1.0]],
	["dash", 0.22, 20.0, "dash", 0.0, 3.0, [1.0]],
	["apres-dash", 1.0, 0.0, "posture/idle", 0.0, 1.0, [0.15, 0.5]],
	["virage", 1.2, 7.0, "run", 240.0, 1.0, [0.5, 1.0]],
	["attaque-1", 0.42, 0.0, "attack_1", 0.0, 2.5, [0.6]],
	["attaque-2", 0.42, 0.0, "attack_2", 0.0, 2.5, [0.6]],
	["attaque-3", 0.65, 0.0, "attack_3", 0.0, 2.0, [0.5, 1.0]],
	["repos-2", 0.8, 0.0, "posture/idle", 0.0, 1.0, [1.0]],
]
const VARIANTS := ["idle", "idle_pointe", "idle_canne", "idle_nuque", "idle_moulinet", "idle_lancer", "idle_epaule",
	"idle_danse", "idle_poignet"]

var _model: Node3D
var _ap: AnimationPlayer
var _cam: Camera3D
var _view := "profil"
var _prefix := "/tmp/cape"
var _n := 0


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	_prefix = args[0] if args.size() > 0 else "/tmp/cape"
	_view = args[1] if args.size() > 1 else "profil"
	var mode := args[2] if args.size() > 2 else "scenario"
	var scene := Node3D.new()
	root.add_child(scene)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.30, 0.31, 0.34)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color.WHITE
	env.environment.ambient_light_energy = 0.75
	scene.add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-50, 35, 0)
	sun.shadow_enabled = true
	scene.add_child(sun)
	var floor_mesh := MeshInstance3D.new()
	floor_mesh.mesh = PlaneMesh.new()
	(floor_mesh.mesh as PlaneMesh).size = Vector2(80, 80)
	var grid := ShaderMaterial.new()
	grid.shader = Shader.new()
	grid.shader.code = "shader_type spatial; void fragment(){ vec3 w = (INV_VIEW_MATRIX * vec4(VERTEX,1.0)).xyz; vec2 g = abs(fract(w.xz * 4.0) - 0.5); float l = step(0.47, max(g.x, g.y)); vec2 g2 = abs(fract(w.xz) - 0.5); float l2 = step(0.485, max(g2.x, g2.y)); ALBEDO = mix(vec3(0.42), vec3(0.25), max(l * 0.6, l2)); ROUGHNESS = 0.9; }"
	floor_mesh.material_override = grid
	scene.add_child(floor_mesh)
	_model = (load(MODEL) as PackedScene).instantiate() as Node3D
	scene.add_child(_model)
	_model.position = Vector3(0, 0, -20)
	_ap = _model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	_ap.add_animation_library("quaternius", load("res://assets/animations/fantassin_quaternius.res"))
	_ap.play(HeroAnimator.install_posture(_ap))
	_ap.get_animation("run").loop_mode = Animation.LOOP_LINEAR
	var data: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/heroes/fantassin.json"))
	CapeVivante.install(_model, data.get("cape", {}))
	_cam = Camera3D.new()
	scene.add_child(_cam)
	_cam.make_current()
	_follow()
	await process_frame
	if mode == "variantes":
		for clip: String in VARIANTS:
			var full := "posture/" + clip
			if not _ap.has_animation(full):
				continue
			var length := _ap.get_animation(full).length
			var fr: Array = [0.15, 0.3, 0.45, 0.6, 0.75, 0.9]
			await _segment([clip, length, 0.0, full, 0.0, 1.0, fr])
			await _segment(["idle", 0.5, 0.0, "posture/idle", 0.0, 1.0, []])
	else:
		for seg: Array in SCENARIO:
			await _segment(seg)
	print("CAPTURES ", _n, " -> ", _prefix)
	quit()


func _follow() -> void:
	var p := _model.global_position
	var fwd := _model.global_basis.z.normalized()
	var right := fwd.cross(Vector3.UP).normalized()   # droite du héros (vu de dos)
	match _view:
		"dos":
			_cam.fov = 34.0
			_cam.global_position = p - fwd * 3.4 - right * 1.6 + Vector3.UP * 1.9
			_cam.look_at(p + Vector3.UP * 0.95)
		"jeu":
			_cam.fov = 80.0
			_cam.global_position = p - fwd * 3.9 * cos(deg_to_rad(10.0)) + Vector3.UP * (1.6 + 3.9 * sin(deg_to_rad(10.0)))
			_cam.look_at(_cam.global_position + fwd * cos(deg_to_rad(10.0)) - Vector3.UP * sin(deg_to_rad(10.0)))
		_:
			_cam.fov = 34.0
			_cam.global_position = p - right * 3.8 + Vector3.UP * 1.0
			_cam.look_at(p + Vector3.UP * 0.9)


func _segment(seg: Array) -> void:
	var frames := maxi(1, roundi(float(seg[1]) * FPS))
	_ap.play(str(seg[3]), 0.12)
	_ap.speed_scale = float(seg[5])
	var shots: Array = seg[6]
	var taken := 0
	for f in frames:
		var turn := deg_to_rad(float(seg[4])) / FPS
		if turn != 0.0:
			_model.rotate_y(turn)
		_model.global_position += _model.global_basis.z.normalized() * float(seg[2]) / FPS
		_follow()
		await process_frame
		var frac := float(f + 1) / frames
		while taken < shots.size() and frac >= float(shots[taken]) - 0.001:
			await process_frame   # image rendue
			var path := "%s-%02d-%s-%.2f.jpg" % [_prefix, _n, seg[0], float(shots[taken])]
			root.get_viewport().get_texture().get_image().save_jpg(path, 0.86)
			_n += 1
			taken += 1
