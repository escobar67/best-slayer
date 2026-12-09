extends SceneTree
## Captures des zones de dégâts des boss à La Fonderie, depuis la caméra de jeu (refonte AAA du 2026-12-08, demande de
## Juan David : « les zones de dégâts des boss sont encore très primitives »). Chaque boss commence pour de vrai une
## attaque contre le héros (invulnérable) ; image à 50 % et 92 % de la préparation, puis juste après le coup.
## Linux (Forward+ logiciel, Vulkan lavapipe, ≈ 1 min par image) :
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##     --rendering-driver vulkan --resolution 1600x900 --audio-driver Dummy -s res://tools/qa/capture_zones_boss.gd -- <suffixe>
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_zones_boss.gd -- apres
## BS_ZONES_ONLY=pilon,dial : seulement les attaques nommées. BS_ZONES_ARENA=res://src/levels/arena/arena.tscn : la Cour.

const OUT := "res://production/qa/evidence/zones-boss-2026-12-08/"
const ARENA := "res://src/levels/fonderie/fonderie_arena.tscn"
## [boss, attaque, distance devant le héros (m)]
const SHOTS := [
	["contremaitre", "pilon", 6.0],
	["contremaitre", "furnace", 7.0],
	["contremaitre", "chain", 4.0],
	["grand_recycleur", "press", 7.0],
	["astrarique", "dial", 9.0],
	["mere_crachat", "jet", 8.0],
]
const SCENES := {
	"contremaitre": "res://src/gameplay/bosses/contremaitre.tscn",
	"grand_recycleur": "res://src/gameplay/bosses/grand_recycleur.tscn",
	"mere_crachat": "res://src/gameplay/bosses/mere_crachat.tscn",
	"astrarique": "res://src/gameplay/bosses/astrarique.tscn",
}

var _suffix := "apres"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	var file := "%s-%s.png" % [name, _suffix]
	print("SHOT ", file, " ", img.save_png(ProjectSettings.globalize_path(OUT + file)))


func _run() -> void:
	var settings := root.get_node("Settings")
	(settings.get("video") as Dictionary)["fx_quality"] = 2
	root.get_node("MatchSettings").set("mutators", "off")
	# BS_ZONES_ARENA=<chemin .tscn> : autre arène (ex. la Cour, res://src/levels/arena/arena.tscn ; audit AAA 2026-12-09)
	var arena_path := OS.get_environment("BS_ZONES_ARENA")
	change_scene_to_file(arena_path if arena_path != "" else ARENA)
	await _wait(20)
	var arena := current_scene
	var waves := arena.find_child("WaveManager", true, false)
	if waves != null:
		waves.set_physics_process(false)
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	await create_timer(1.0).timeout
	var cam := player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var only := OS.get_environment("BS_ZONES_ONLY")
	for shot: Array in SHOTS:
		if only != "" and not (str(shot[1]) in only.split(",")):
			continue
		await _attack_shot(waves.get_parent() if waves != null else arena, player, fwd, shot)
	await _hazard_shot(player, fwd)
	quit()


func _attack_shot(parent: Node, player: Node3D, fwd: Vector3, shot: Array) -> void:
	var boss := (load(SCENES[shot[0]]) as PackedScene).instantiate() as Node3D
	parent.add_child(boss)
	boss.global_position = player.global_position + fwd * float(shot[2])
	await create_timer(0.3).timeout
	boss.call("_begin_attack", str(shot[1]))
	var windup := float(boss.get("_windup"))
	for frac: float in [0.5, 0.92]:
		var waited := 0.0
		while float(boss.get("_state_time")) < windup * frac and waited < 3.0:
			await process_frame
			waited += 1.0 / 60.0
		paused = true
		await _shot("%s-%s-%d" % [shot[0], shot[1], roundi(frac * 100.0)])
		paused = false
	# Juste après le coup : la zone qui « tombe »
	await create_timer(windup * 0.08 + 0.1).timeout
	paused = true
	await _shot("%s-%s-coup" % [shot[0], shot[1]])
	paused = false
	boss.call("_cleanup_effects")
	boss.queue_free()
	await create_timer(0.6).timeout


func _hazard_shot(player: Node3D, fwd: Vector3) -> void:
	var side := fwd.cross(Vector3.UP)
	for i in 2:
		var hz := (load("res://src/gameplay/enemies/hazard.gd") as GDScript).new() as Node3D
		hz.set("radius", 2.2)
		hz.set("warn_time", 1.2)
		hz.set("duration", 4.0)
		hz.set("burst_damage", 0.0 if i == 0 else 30.0)
		hz.set("color", Color(0.42, 1.0, 0.31) if i == 0 else Color(1.0, 0.54, 0.12))
		player.get_parent().add_child(hz)
		hz.global_position = player.global_position + fwd * 6.0 + side * (3.0 if i == 0 else -3.0)
	await create_timer(0.8).timeout
	paused = true
	await _shot("flaques-annonce")
	paused = false
