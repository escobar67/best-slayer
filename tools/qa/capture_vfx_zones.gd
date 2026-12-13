extends SceneTree
## Preuve du retour AAA du 2026-12-10 (zones au sol et éléments) : depuis la caméra de jeu, plusieurs ennemis à
## l'écran, avant (`feedback.json > zones` coupé, recettes d'élément d'origine) et après : flaques de l'Incendiaire
## (naissance, plein feu, fin), explosion de l'Instable (charge, éclat, brûlure), flaques et impact d'acide de la
## Mère-Crachat, coups du héros de foudre, de feu et de Faille.
## Lancer (Vulkan logiciel : lumière et lueur réelles ; ~1 s par image) :
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . \
##     --rendering-driver vulkan --resolution 1280x720 --fixed-fps 30 --audio-driver Dummy \
##     -s res://tools/qa/capture_vfx_zones.gd -- <dossier> avant|apres [premier plan 1-4] [dernier plan 1-4]
const Combat := preload("res://src/gameplay/combat/combat.gd")
const FxFlipbooks := preload("res://src/vfx/aaa/fx_flipbooks.gd")
const FxGroundZone := preload("res://src/vfx/aaa/fx_ground_zone.gd")
const GameData := preload("res://src/core/game_data.gd")

## Recettes d'élément d'origine (PR 303), pour la capture « avant »
const OLD_ELEMENTS := {
	"elem_foudre": [{"sheet": "lightning_bolt", "count": 1, "life_s": 0.22, "size": [1.5, 1.7], "energy": 2.4,
		"core_white": 0.7, "flash": true, "erode": [0.0, 0.4]}, {"sheet": "lightning_ring", "count": 1, "life_s": 0.28,
		"size": [1.7, 1.9], "energy": 1.8, "flash": true, "erode": [0.0, 0.5], "min_quality": 1}],
	"elem_feu": [{"sheet": "flame_lick", "count": 2, "life_s": 0.45, "size": [0.8, 1.0], "up": -0.1, "speed": [0.4, 1.0],
		"spread": 25, "gravity": 1.2, "radius": 0.25, "energy": 1.8, "core_white": 0.3, "cold": 0.6, "rot": false,
		"grow": [0.8, 1.1], "erode": [0.0, 0.6]}],
	"elem_faille": [{"sheet": "rift_swirl", "count": 1, "life_s": 0.5, "size": [1.4, 1.6], "energy": 1.8,
		"grow": [0.6, 1.15], "erode": [0.0, 0.6]}],
}

var _out := ""
var _mode := "apres"
var _from := 1
var _to := 4
var _player: Node3D
var _arena: Node
var _fwd := Vector3.FORWARD
var _right := Vector3.RIGHT


func _initialize() -> void:
	var a := OS.get_cmdline_user_args()
	_out = a[0]
	_mode = a[1]
	_from = int(a[2]) if a.size() > 2 else 1
	_to = int(a[3]) if a.size() > 3 else 4
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(1)
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	img.save_jpg(_out + "/%s-%s.jpg" % [name, _mode], 0.9)
	print("SHOT ", name, " ", _mode)


func _enemy(scene: String, at: Vector3) -> Node3D:
	var e := (load(scene) as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 500.0)
	_arena.add_child(e)
	e.global_position = at
	e.set_physics_process(false)
	e.look_at(_player.global_position, Vector3.UP, true)
	return e


func _hazard(at: Vector3, values: Dictionary) -> Node3D:
	var hz := (load("res://src/gameplay/enemies/hazard.gd") as GDScript).new() as Node3D
	for k: String in values:
		hz.set(k, values[k])
	_arena.add_child(hz)
	hz.global_position = Vector3(at.x, 0.05, at.z)
	return hz


func _clear_hazards() -> void:
	for h in get_nodes_in_group("hazard"):
		h.queue_free()
	await _wait(40)


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", "fantassin")
	# Couleurs de base de l'art bible : le fichier de réglages de la machine peut garder un mode daltonien d'un autre
	# essai (tritanopie : feu rose, foudre blanche — vu le 2026-12-10). Rien n'est enregistré.
	var settings := root.get_node_or_null("Settings")
	if settings != null:
		(settings.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	if _mode == "avant":
		FxGroundZone.override_cfg = {"enabled": false}
		var c: Dictionary = GameData.get_domain("feedback").get("flipbooks", {}).duplicate(true)
		for k: String in OLD_ELEMENTS:
			c["effects"][k] = OLD_ELEMENTS[k]
		FxFlipbooks.override_cfg = c
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(10)
	_arena = current_scene
	_arena.get_node("WaveManager").set_physics_process(false)
	_player = get_first_node_in_group("player") as Node3D
	var cam := _player.get("camera") as Camera3D
	_fwd = -cam.global_basis.z
	_fwd.y = 0.0
	_fwd = _fwd.normalized()
	_right = _fwd.cross(Vector3.UP)
	var p := _player.global_position
	# Ennemis autour de la scène (lisibilité des zones avec du monde à l'écran)
	_enemy("res://src/gameplay/enemies/enemy.tscn", p + _fwd * 6.5 - _right * 3.2)
	_enemy("res://src/gameplay/enemies/enemy.tscn", p + _fwd * 7.5 + _right * 3.5)
	_enemy("res://src/gameplay/enemies/enemy_ranged.tscn", p + _fwd * 9.0 - _right * 0.8)
	_enemy("res://src/gameplay/enemies/petard.tscn", p + _fwd * 5.0 + _right * 1.6)
	await _wait(20)
	var at := p + _fwd * 5.0
	if _from <= 1 and _to >= 1:
		# 1. Flaques de l'affixe Incendiaire (enemy_base.gd : rayon 1,5) : naissance, plein feu
		_hazard(at - _right * 1.7, {"radius": 1.5, "warn_time": 0.3, "duration": 6.0, "dps": 0.0,
			"damage_type": "feu", "color": Color(1.0, 0.5, 0.1)})
		await _wait(14)
		_hazard(at + _right * 1.9 + _fwd * 0.8, {"radius": 1.5, "warn_time": 0.3, "duration": 6.0, "dps": 0.0,
			"damage_type": "feu", "color": Color(1.0, 0.5, 0.1)})
		await _wait(5)
		await _shot("1a-flaque-feu-naissance")
		await _wait(40)
		await _shot("1b-flaque-feu")
		await _clear_hazards()
	if _from <= 2 and _to >= 2:
		# 2. Explosion de l'affixe Instable (rayon 3,5, avertissement 0,8 s) : charge, éclat, brûlure
		_hazard(at, {"radius": 3.5, "warn_time": 0.8, "burst_damage": 0.001, "burst_knockback": 0.0,
			"damage_type": "foudre", "color": Color(0.35, 0.7, 1.0)})
		await _wait(17)
		await _shot("2a-foudre-charge")
		await _wait(9)
		await _shot("2b-foudre-eclat")
		await _wait(14)
		await _shot("2c-foudre-brulure")
		await _wait(60)
	if _from <= 3 and _to >= 3:
		# 3. Flaques d'acide de la Mère-Crachat (couleur sombre, opacité 0,4) et un impact de mortier
		var dark := Color(0.12, 0.42, 0.12)
		for off: Vector3 in [-_right * 2.2, _right * 2.0 + _fwd * 0.6, _fwd * 2.6]:
			_hazard(at + off, {"radius": 1.6, "warn_time": 0.0, "duration": 8.0, "dps": 0.0, "damage_type": "faille",
				"color": dark, "active_alpha": 0.4})
		await _wait(8)
		_hazard(at - _fwd * 1.2, {"radius": 2.2, "warn_time": 0.2, "burst_damage": 0.001, "burst_knockback": 0.0,
			"damage_type": "faille", "color": Color(0.45, 1.0, 0.35)})
		await _wait(9)
		await _shot("3a-acide-impact")
		await _wait(30)
		await _shot("3b-acide-flaques")
		await _clear_hazards()
	if _from <= 4 and _to >= 4:
		# 4. Coups du héros typés (même chemin qu'en partie : Combat.hit → Feedback._impact)
		var tank := _enemy("res://src/gameplay/enemies/tank.tscn", p + _fwd * 3.0)
		await _wait(15)
		var n := 1
		for t: String in ["foudre", "feu", "faille"]:
			Combat.hit(tank, 4.0, _player.global_position, 0.0, _player.call("_hero_opts", {"type": t, "tag": "essai"}))
			await _wait(3)
			await _shot("4%s-coup-%s" % [["", "a", "b", "c"][n], t])
			await _wait(30)
			n += 1
	quit()
