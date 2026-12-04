extends SceneTree
## Captures des télégraphes au sol depuis la caméra de jeu (audit visuel du 2026-12-03, axe 2 : « la bande rouge pure
## devant le boss troue l'image »). Chaque boss commence pour de vrai une attaque contre le héros ; l'image est prise à
## 35 % puis à 85 % de la préparation (le jeu est mis en pause le temps de la photo). Une flaque d'ennemi (Hazard)
## annoncée est posée à côté. Sert à comparer avant / après sur la Cour de nuit et le Radôme de jour.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 -s res://tools/qa/capture_telegraphes_sol.gd -- <suffixe> [cour|radome]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_telegraphes_sol.gd -- apres

const OUT := "res://production/qa/evidence/telegraphes-2026-12-03/"
const ARENAS := {
	"cour": "res://src/levels/arena/arena.tscn",
	"radome": "res://src/levels/radome/radome_arena.tscn",
}
## [boss, attaque, distance devant le héros (m)]
const SHOTS := [
	["contremaitre", "hook", 10.0],
	["contremaitre", "pilon", 6.0],
	["contremaitre", "chain", 4.0],
	["contremaitre", "furnace", 7.0],
	["astrarique", "dial", 9.0],
	["mere_crachat", "jet", 8.0],
]
const SCENES := {
	"contremaitre": "res://src/gameplay/bosses/contremaitre.tscn",
	"mere_crachat": "res://src/gameplay/bosses/mere_crachat.tscn",
	"astrarique": "res://src/gameplay/bosses/astrarique.tscn",
}

var _suffix := "apres"
var _arenas: Array = []
## Suffixe terminé par « -flaques » : seulement les flaques (reprise d'une passe)
var _only_hazards := false


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	if _suffix.ends_with("-flaques"):
		_only_hazards = true
		_suffix = _suffix.trim_suffix("-flaques")
	_arenas = args.slice(1) if args.size() > 1 else ARENAS.keys()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	var file := "%s-%s.png" % [name, _suffix]
	# PNG ; converties en JPG 1280×720 avant commit
	print("SHOT ", file, " ", img.save_png(ProjectSettings.globalize_path(OUT + file)))


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	for arena_id: String in _arenas:
		change_scene_to_file(ARENAS[arena_id])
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
		for shot: Array in SHOTS:
			if _only_hazards:
				break
			# Mode rapide : BS_TELE_ONLY=pilon ne prend que les attaques nommées (séparées par des virgules)
			var only := OS.get_environment("BS_TELE_ONLY")
			if only != "" and not (str(shot[1]) in only.split(",")):
				continue
			await _attack_shot(arena_id, waves.get_parent() if waves != null else arena, player, fwd, shot)
		await _hazard_shot(arena_id, player, fwd)
		change_scene_to_file("res://main.tscn")
		await _wait(5)
	quit()


func _attack_shot(arena_id: String, parent: Node, player: Node3D, fwd: Vector3, shot: Array) -> void:
	var boss := (load(SCENES[shot[0]]) as PackedScene).instantiate() as Node3D
	parent.add_child(boss)
	boss.global_position = player.global_position + fwd * float(shot[2])
	await create_timer(0.3).timeout
	boss.call("_begin_attack", str(shot[1]))
	var windup := float(boss.get("_windup"))
	for frac: float in [0.35, 0.85]:
		var waited := 0.0
		while float(boss.get("_state_time")) < windup * frac and waited < 3.0:
			await process_frame
			waited += 1.0 / 60.0
		paused = true
		await _shot("%s-%s-%s-%d" % [arena_id, shot[0], shot[1], roundi(frac * 100.0)])
		paused = false
	boss.call("_cleanup_effects")
	boss.queue_free()
	await _wait(4)


func _hazard_shot(arena_id: String, player: Node3D, fwd: Vector3) -> void:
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
	await _shot("%s-flaques-annonce" % arena_id)
	paused = false
	await create_timer(0.7).timeout
	paused = true
	await _shot("%s-flaques-actives" % arena_id)
	paused = false
