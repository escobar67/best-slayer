extends SceneTree
## Captures de la mort des ennemis depuis la caméra de jeu (dissolution de la dépouille, 2026-12-02) : les quatre
## types côte à côte devant le héros, tués d'un coup, puis une image à chaque instant de `TIMES`.
## Mode « avant » : réglage enemy_dissolve.enabled = false (ancien enfoncement dans le sol), pour comparer.
## Linux (Forward+ en rendu logiciel) :
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" godot --path . \
##     --rendering-driver vulkan --resolution 1600x900 --fixed-fps 30 -s res://tools/qa/capture_dissolution.gd -- \
##     <apres|avant> [distance m] [normal|elite] [ligne|melee]
## Sortie : production/qa/evidence/dissolution-2026-12-02/<mode>-<disposition>-<t>.png ; ligne « FIN » à la fin.

const OUT := "res://production/qa/evidence/dissolution-2026-12-02/"
const GameData := preload("res://src/core/game_data.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const SCENES := ["res://src/gameplay/enemies/enemy.tscn", "res://src/gameplay/enemies/enemy_ranged.tscn",
	"res://src/gameplay/enemies/tank.tscn", "res://src/gameplay/enemies/petard.tscn"]
## Instants des images après le coup mortel (s) ; avec --fixed-fps 30, une image = 1/30 s de jeu.
const TIMES := [0.0, 0.3, 0.45, 0.6, 0.75, 0.9, 1.05, 1.2, 1.4, 1.6]

var _mode := "apres"
var _distance := 5.0
var _elite := false
## « melee » : 8 ennemis groupés près du héros (mêlée), sinon les quatre types en ligne
var _layout := "ligne"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_mode = args[0]
	if args.size() > 1:
		_distance = float(args[1])
	if args.size() > 2:
		_elite = args[2] == "elite"
	if args.size() > 3:
		_layout = args[3]
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _frames(1)
	var img := root.get_viewport().get_texture().get_image()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var file := "%s-%s-%s.png" % [_mode, _layout, name]
	print("SHOT ", file, " ", img.save_png(ProjectSettings.globalize_path(OUT + file)))


## Avancement de la dissolution de chaque dépouille (contrôle du calendrier).
func _report(arena: Node, t: float) -> void:
	var holder := arena.get_node_or_null("Depouilles")
	var line := "t=%.2f" % t
	if holder != null:
		for corpse in holder.get_children():
			var mats := corpse.find_children("*", "MeshInstance3D", true, false)
			var p := -1.0
			for m: MeshInstance3D in mats:
				var sm := m.get_surface_override_material(0) as ShaderMaterial
				if sm != null:
					p = float(sm.get_shader_parameter("progress"))
			line += "  %s p=%.2f y=%.2f" % [corpse.name, p, (corpse as Node3D).position.y]
	print(line)


func _run() -> void:
	if _mode.begins_with("avant"):
		var fb := GameData.get_domain("feedback").duplicate(true)
		(fb["enemy_dissolve"] as Dictionary)["enabled"] = false
		GameData._domains["feedback"] = fb
	var settings := root.get_node("Settings")
	(settings.get("video") as Dictionary)["fx_quality"] = 2
	root.get_node("MatchSettings").set("mutators", "off")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _frames(12)
	var arena := current_scene
	(arena.get_node("WaveManager") as Node).set_physics_process(false)
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	var cam := player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	var enemies: Array[Node3D] = []
	var count := 8 if _layout == "melee" else SCENES.size()
	for i in count:
		var e := (load(SCENES[i % SCENES.size()]) as PackedScene).instantiate() as Node3D
		e.set("is_elite", _elite)
		arena.add_child(e)
		if _layout == "melee":
			# deux rangs en arc devant le héros, décalés pour ne pas se cacher les uns les autres
			var row := i / 4
			var col := float(i % 4) - 1.5 + 0.5 * float(row)
			e.global_position = player.global_position + fwd * (_distance + 2.2 * float(row)) + right * (col * 2.0 + 0.8)
		else:
			e.global_position = player.global_position + fwd * _distance + right * ((float(i) - 1.5) * 2.6 + 1.6)
		enemies.append(e)
	await _frames(30)
	for e in enemies:
		e.set_physics_process(false)
		e.look_at(player.global_position, Vector3.UP, true)
	await _frames(2)
	await _shot("0-vivants")
	for e in enemies:
		if is_instance_valid(e):
			Combat.hit(e, 99999.0, player.global_position, 0.0, {"source": player})
	var elapsed := 0.0
	for t: float in TIMES:
		var wait := roundi((t - elapsed) * 30.0)
		if wait > 0:
			await _frames(wait)
		elapsed = t
		await _shot("t%04d" % roundi(t * 1000.0))
		_report(arena, t)
	print("FIN")
	quit()
