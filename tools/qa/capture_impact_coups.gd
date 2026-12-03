extends SceneTree
## Rafale d'images de l'impact des coups du héros (2026-12-03, comparaison avant / après) depuis la caméra de jeu :
## 5 ennemis (faucheur, tank, petard, tireur, faucheur) devant le héros, IA figée ; le héros frappe et on prend une
## image aux frames +0, +2, +4, +8, +14 après le contact (flash, étincelles, hit-stop, chiffre de dégâts).
## Copie adaptée de capture_impact_commun.gd ; ne modifie ni src/ ni assets/data/ (les réglages sont posés en mémoire).
## `crit 1` : chance de critique montée au plafond (stats.json, 0,75) ET graine du flux « combat » choisie pour que les
## 12 premiers tirages soient des réussites, donc le coup est critique de façon déterministe ; `crit 0` : chance à 0.
## Lignes imprimées : « CONTACT » (frame, ennemis touchés), « SHOT » (fichier, code d'erreur), « CHIFFRES » (Label3D
## de dégâts visibles ; un critique finit par « ! »), « CRIT » (graine retenue).
## Linux (Forward+ logiciel, Vulkan lavapipe) :
##   xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver vulkan --resolution 1600x900 \
##     --fixed-fps 60 --audio-driver Dummy -s res://tools/qa/capture_impact_coups.gd -- <suffixe> <héros> <crit 0|1>
## Héros : fantassin | breche | demain_9 | severe (ids de assets/data/heroes/).

const OUT_DIR := "res://production/qa/evidence/impact-coups-2026-12-03/"
const DATE := "2026-12-03"
const OFFSETS := [0, 2, 4, 8, 14]
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const RngLib := preload("res://src/core/rng.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
	"petard": "res://src/gameplay/enemies/petard.tscn",
}
## [type, angle par rapport à l'axe de la caméra (degrés), distance au héros (m)]
const ROW := [["faucheur", -28.0, 2.1], ["tank", -9.0, 2.5], ["petard", 9.0, 2.0], ["tireur", 28.0, 2.3],
	["faucheur", 0.0, 3.6]]

var _suffix := "avant"
var _hero := "fantassin"
var _crit := 0
var _player: Node3D


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	if args.size() > 1:
		_hero = args[1]
	if args.size() > 2:
		_crit = int(args[2])
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


## Graine dont les `n` premiers tirages du flux « combat » sont < p (critiques garantis) ; la partie est ensuite
## relancée sur cette graine, flux neufs.
func _seed_for_crits(p: float, n: int) -> int:
	for s in range(1, 5000):
		RngLib.begin_match(s)
		var stream := RngLib.stream("combat")
		var ok := true
		for k in n:
			if not stream.chance(p):
				ok = false
				break
		if ok:
			RngLib.begin_match(s)
			return s
	return -1


func _run() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT_DIR))
	var settings := root.get_node("Settings")
	(settings.get("video") as Dictionary)["render_look"] = 1
	(settings.get("video") as Dictionary)["fx_quality"] = 2
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", _hero)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _frames(12)
	var arena := current_scene
	(arena.get_node("WaveManager") as Node).set_physics_process(false)
	var look := arena.get_node_or_null("ArenaLook")
	if look != null and look.has_method("apply_look"):
		look.call("apply_look")
	_player = get_first_node_in_group("player") as Node3D
	_player.set("hub_mode", true)
	var block: RefCounted = _player.get("stat_block")
	if _crit == 1:
		block.call("add_modifier", &"crit_chance", "flat", 1.0, "qa:crit")   # plafonné à stats.json > max
		var p := float(_player.call("stat", "crit_chance"))
		print("CRIT chance=%.2f graine=%d" % [p, _seed_for_crits(p, 12)])
	else:
		block.call("add_modifier", &"crit_chance", "flat", -1.0, "qa:nocrit")   # plancher 0 : jamais de critique
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var enemies: Array[Node3D] = []
	for entry: Array in ROW:
		var dir := fwd.rotated(Vector3.UP, deg_to_rad(float(entry[1])))
		var e := (load(SCENES[str(entry[0])]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 60.0)
		arena.add_child(e)
		e.global_position = _player.global_position + dir * float(entry[2])
		enemies.append(e)
	await _frames(40)   # fin de l'apparition
	for e in enemies:
		e.set_physics_process(false)   # IA figée : seuls les effets du coup bougent
	var hp := {}
	for e in enemies:
		hp[e] = float(e.get("health"))
	var mode := "crit" if _crit == 1 else "normal"
	for k in 60:
		if k % 10 == 0:
			_player.call("submit_frame", InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), InputFrame.ATTACK))
		await process_frame
		var touched: Array[String] = []
		for e in enemies:
			if float(e.get("health")) < float(hp[e]):
				touched.append("%s(-%.0f)" % [e.get("enemy_id"), float(hp[e]) - float(e.get("health"))])
		if touched.is_empty():
			continue
		print("CONTACT frame=%d %s" % [k, ", ".join(touched)])
		var idx := 0
		for target: int in OFFSETS:
			while idx < target:
				await process_frame
				idx += 1
			await RenderingServer.frame_post_draw
			_shot("f%02d" % target, mode)
		break
	quit()


func _shot(name: String, mode: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	if img.get_size() != Vector2i(1600, 900):
		img.resize(1600, 900, Image.INTERPOLATE_LANCZOS)
	var file := "impact-coups-%s-%s-%s-%s.jpg" % [_hero, mode, name, _suffix]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT_DIR + file), 0.85))
	var nums: Array[String] = []
	for n in current_scene.find_children("*", "Label3D", true, false):
		var l := n as Label3D
		var t := l.text.strip_edges()
		if l.is_visible_in_tree() and l.modulate.a > 0.05 and t.length() > 0 and t.length() <= 6 \
				and (t.is_valid_int() or (t.ends_with("!") and t.trim_suffix("!").is_valid_int())):
			nums.append(t)
	print("CHIFFRES %s %s" % [name, " ".join(nums)])
