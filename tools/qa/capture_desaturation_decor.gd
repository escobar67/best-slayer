extends SceneTree
## Captures de la désaturation progressive de la Cour à 25 min de partie simulée (audit du 2026-12-04, point 14,
## partie 2 : la désaturation ne doit toucher que le décor, pas les effets ni les codes couleur). Depuis la caméra de
## jeu : un télégraphe de boss (Contremaître, pilon, 85 % de la préparation) et deux flaques annoncées (vert acide,
## orange) devant le héros. Le temps de partie lu par ArenaLook est remplacé par un relais à `elapsed` secondes.
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##   --audio-driver Dummy -s res://tools/qa/capture_desaturation_decor.gd -- <suffixe> [cour|cour_jour]…
## Sortie : production/qa/evidence/desaturation-decor-2026-12-04/<carte>-<temps>-<suffixe>.jpg

const OUT := "res://production/qa/evidence/desaturation-decor-2026-12-04/"
const ARENAS := {
	"cour": "res://src/levels/arena/arena.tscn",
	"cour_jour": "res://src/levels/arena/arena_jour.tscn",
}
## Temps de partie simulés (s) : début et 25 min (fin de la rampe `arena_grade.json > decor_desaturation`)
const TIMES := [0.0, 1500.0]

var _suffix := "apres"
var _arenas: Array = []


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	_arenas = args.slice(1) if args.size() > 1 else ARENAS.keys()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(3)
	var img := root.get_viewport().get_texture().get_image()
	var file := "%s-%s.jpg" % [name, _suffix]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.9))


## Relais du temps de partie : ArenaLook ne lit que `elapsed` sur son WaveManager.
func _clock(seconds: float) -> Node:
	var s := GDScript.new()
	s.source_code = "extends Node\nvar elapsed := %.1f\n" % seconds
	s.reload()
	var n := Node.new()
	n.set_script(s)
	return n


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	for arena_id: String in _arenas:
		for t: float in TIMES:
			await _capture(arena_id, t)
	quit()


func _capture(arena_id: String, t: float) -> void:
	change_scene_to_file(ARENAS[arena_id])
	await _wait(20)
	var arena := current_scene
	var waves := arena.find_child("WaveManager", true, false)
	if waves != null:
		waves.set_physics_process(false)
	var clock := _clock(t)
	arena.add_child(clock)
	arena.get_node("ArenaLook").set("_waves", clock)
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	await create_timer(1.0).timeout
	var cam := player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var side := fwd.cross(Vector3.UP)
	for i in 2:
		var hz := (load("res://src/gameplay/enemies/hazard.gd") as GDScript).new() as Node3D
		hz.set("radius", 2.2)
		hz.set("warn_time", 6.0)
		hz.set("duration", 8.0)
		hz.set("burst_damage", 0.0 if i == 0 else 30.0)
		hz.set("color", Color(0.42, 1.0, 0.31) if i == 0 else Color(1.0, 0.54, 0.12))
		player.get_parent().add_child(hz)
		hz.global_position = player.global_position + fwd * 5.0 + side * (3.5 if i == 0 else -3.5)
	var boss := (load("res://src/gameplay/bosses/contremaitre.tscn") as PackedScene).instantiate() as Node3D
	player.get_parent().add_child(boss)
	boss.global_position = player.global_position + fwd * 9.0
	await create_timer(0.3).timeout
	boss.call("_begin_attack", "pilon")
	var windup := float(boss.get("_windup"))
	var waited := 0.0
	while float(boss.get("_state_time")) < windup * 0.85 and waited < 3.0:
		await process_frame
		waited += 1.0 / 60.0
	paused = true
	await _shot("%s-%dmin" % [arena_id, roundi(t / 60.0)])
	paused = false
	boss.call("_cleanup_effects")
	change_scene_to_file("res://main.tscn")
	await _wait(5)
