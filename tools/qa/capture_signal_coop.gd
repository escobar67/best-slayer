extends SceneTree
## Signal de coop (2026-12-02) depuis la caméra de jeu : groupe d'ennemis figés devant le héros. 1) le joueur vise le
## groupe et appuie sur « Signal » (vrai chemin : `aim_and_send`, centre de l'écran) ; 2) trois joueurs marquent en même
## temps (ennemi, ralliement, autel) dans leurs couleurs ; 3) caméra tournée : les signaux hors de l'écran passent au
## bord ; 4) gros plan ×2 sur les pictogrammes.
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##   --fixed-fps 30 -s res://tools/qa/capture_signal_coop.gd -- <cour|radome> [héros]
## Sortie : production/qa/evidence/signal-coop-2026-12-02/<carte>-<n°>-<moment>.jpg

const OUT := "res://production/qa/evidence/signal-coop-2026-12-02/"
const GameData := preload("res://src/core/game_data.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const EventPoi := preload("res://src/gameplay/events/event_poi.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
## [type, avant (m), côté (m)] : le Tank au centre de l'écran (visé en premier)
const GROUP := [["faucheur", 5.0, -2.2], ["faucheur", 5.4, 2.4], ["tank", 9.0, 0.6], ["tireur", 12.0, -3.4],
	["petard", 8.0, 3.6]]

var _map := "cour"
var _hero := "fantassin"
var _player: Node3D
var _n := 0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_map = args[0]
	if args.size() > 1:
		_hero = args[1]
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _hud() -> Control:
	return get_first_node_in_group(&"team_signals") as Control


func _shot(name: String, zoom_at := Vector2(-1, -1)) -> void:
	await process_frame
	_n += 1
	var img := root.get_viewport().get_texture().get_image()
	if zoom_at.x >= 0.0:
		var vp := Vector2(img.get_size()) / root.get_viewport().get_visible_rect().size
		var center := Vector2i(zoom_at * vp)
		var rect := Rect2i(center - Vector2i(200, 112), Vector2i(400, 224)).intersection(Rect2i(Vector2i.ZERO, img.get_size()))
		var crop := img.get_region(rect)
		crop.resize(rect.size.x * 2, rect.size.y * 2, Image.INTERPOLATE_LANCZOS)
		crop.save_jpg(ProjectSettings.globalize_path(OUT + "%s-%02d-%s-zoom.jpg" % [_map, _n, name]), 0.9)
	img.resize(1280, 720, Image.INTERPOLATE_LANCZOS)
	var file := "%s-%02d-%s.jpg" % [_map, _n, name]
	var hud := _hud()
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.85), " signaux=",
		(hud.get("signals") as Dictionary).keys() if hud != null else [])


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var settings := root.get_node("MatchSettings")
	settings.set("mutators", "off")
	settings.set("hero", _hero)
	settings.set("map", _map)
	change_scene_to_file(MapCatalog.scene(GameData.get_domain("arena_maps"), _map))
	await _frames(12)
	var arena := current_scene
	arena.get_node("WaveManager").set_physics_process(false)
	_player = get_first_node_in_group("player") as Node3D
	var cam := _player.get("camera") as Camera3D
	cam.make_current()
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	for entry: Array in GROUP:
		var e := (load(SCENES[str(entry[0])]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 60.0)
		arena.add_child(e)
		e.global_position = _player.global_position + fwd * float(entry[1]) + right * float(entry[2])
	var altar := EventPoi.new() as Node3D
	altar.set("title", "Autel du Pacte")
	arena.add_child(altar)
	altar.global_position = _player.global_position + fwd * 14.0 - right * 9.0
	await _frames(4)
	for e in get_nodes_in_group("enemy"):
		e.set_physics_process(false)
	await _frames(15)
	var hud := _hud()
	var size := root.get_viewport().get_visible_rect().size
	# 1) vrai appui du joueur local : vise le centre de l'écran
	print("ENVOI ", hud.call("aim_and_send"), " ", hud.get("signals"))
	await _frames(3)
	await _shot("appui-pop")
	await _frames(12)
	await _shot("joueur-seul", size * 0.5)
	# 2) trois joueurs : le Tank (J1, local), un ralliement à droite (J2), l'autel (J3)
	hud.call("place", 2, "rally", _player.global_position + fwd * 10.0 + right * 7.0, null)
	hud.call("place", 3, "object", altar.global_position, altar)
	await _frames(15)
	await _shot("trois-joueurs")
	# 3) caméra tournée de 120° : les signaux sortent de l'écran et passent au bord
	(_player.get("pivot") as Node3D).rotation.y += deg_to_rad(120.0)
	await _frames(12)
	await _shot("hors-ecran")
	quit()
