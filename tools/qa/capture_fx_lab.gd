extends SceneTree
## Banc de capture des effets d'attaque (chantier « attaques AAA », 2026-11-23) : comme `capture_kit_fx.gd` (arène,
## caméra de jeu, ennemis figés, vraies commandes), mais un seul scénario par lancement et des rafales d'images
## rapprochées, pour itérer vite sur un effet.
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##   --fixed-fps 30 -s res://tools/qa/capture_fx_lab.gd -- <scénario> <suffixe> [héros]
## Scénarios : combo, finisher, moulinet, competence, elan (dash seul), charge, dash, ultime, plongeon, gerbes, emprise.
## Sortie : production/qa/evidence/lab-<héros>-<scénario>-<n°>-<suffixe>.jpg (planche : tools/qa/planche.py).

const OUT := "res://production/qa/evidence/"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tireur": "res://src/gameplay/enemies/enemy_ranged.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
}
## [type, avant (m), côté (m)]
const GROUP := [["faucheur", 2.4, -1.0], ["faucheur", 2.6, 1.1], ["tank", 4.2, 0.2], ["tireur", 6.5, -2.2],
	["faucheur", 5.5, 2.6], ["faucheur", -0.6, -2.6]]

var _scenario := "combo"
var _suffix := "lab"
var _hero := "fantassin"
var _player: Node3D
var _n := 0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_scenario = args[0]
	if args.size() > 1:
		_suffix = args[1]
	if args.size() > 2:
		_hero = args[2]
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _shot() -> void:
	await process_frame
	_n += 1
	var img := root.get_viewport().get_texture().get_image()
	var file := "lab-%s-%s-%02d-%s.jpg" % [_hero, _scenario, _n, _suffix]
	img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.85)
	# Coût de rendu de l'image (budget ADR-0012 : 2 000 appels de dessin)
	print("DRAW %s %d appels  %d objets  %d primitives" % [file,
		Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME),
		Performance.get_monitor(Performance.RENDER_TOTAL_OBJECTS_IN_FRAME),
		Performance.get_monitor(Performance.RENDER_TOTAL_PRIMITIVES_IN_FRAME)])


## `count` images, une toutes les `every` images de jeu.
func _burst(count: int, every: int) -> void:
	for i in count:
		await _shot()
		await _frames(every - 1)


func _press(buttons: int, held := 0) -> void:
	_player.call("submit_frame", InputFrame.make(0, Vector2.ZERO, float(_player.get("pivot").rotation.y), buttons, held))


func _tap(buttons: int) -> void:
	_press(buttons)
	await process_frame
	_press(0)


func _run() -> void:
	var settings := root.get_node("Settings")
	(settings.get("video") as Dictionary)["fx_quality"] = 2
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", _hero)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _frames(12)
	var arena := current_scene
	arena.get_node("WaveManager").set_physics_process(false)
	var look := arena.get_node_or_null("ArenaLook")
	if look != null:
		look.call("apply_look")
	_player = get_first_node_in_group("player") as Node3D
	_player.set("hub_mode", true)   # invulnérable sans clignoter (les ticks de blessure font clignoter le modèle)
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	for entry: Array in GROUP:
		var e := (load(SCENES[str(entry[0])]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 60.0)
		arena.add_child(e)
		e.global_position = _player.global_position + fwd * float(entry[1]) + right * float(entry[2])
	await _frames(4)
	for e in get_nodes_in_group("enemy"):
		e.set_physics_process(false)
	await _frames(10)
	match _scenario:
		"combo":
			await _tap(InputFrame.ATTACK)
			await _burst(5, 2)
			await _tap(InputFrame.ATTACK)
			await _burst(5, 2)
		"finisher":
			# Même rythme que capture_kit_fx.gd (le 3e appui doit tomber dans la fenêtre de combo du 2e coup)
			await _tap(InputFrame.ATTACK)
			await _frames(9)
			await _tap(InputFrame.ATTACK)
			await _frames(9)
			await _tap(InputFrame.ATTACK)
			# Sévère : les croissants s'écartent dès le 3e appui (ils sont déjà posés) ; les autres frappent plus tard
			await _frames(1 if _hero == "severe" else 8)
			await _burst(8, 2)
		"competence":
			await _tap(InputFrame.SKILL)
			await _burst(4, 2)
			await _burst(8, 4)
		"lame":
			# La lame boomerang figée à 3 m devant le héros (elle file trop vite pour être jugée en vol)
			var blade := (load("res://src/gameplay/player/boomerang.gd") as GDScript).new() as Node3D
			blade.set("thrower", _player)
			arena.add_child(blade)
			blade.global_position = _player.global_position + fwd * 3.0 + Vector3.UP * 1.1
			blade.set_physics_process(false)
			var spinner := blade.get("_spinner") as Node3D
			for i in 4:
				spinner.rotation.y += 0.9
				blade.global_position += fwd * 0.5
				await _frames(2)
				await _shot()
		"elan":
			# Dash seul, vers l'avant (sans attaque)
			_player.call("submit_frame", InputFrame.make(0, Vector2(0, -1), float(_player.get("pivot").rotation.y), InputFrame.DASH, 0))
			await process_frame
			_press(0)
			await _burst(7, 1)
		"charge":
			# Comme capture_kit_fx.gd : charge simulée par l'outil, puis vrai relâchement de l'Estoc chargé
			if _hero == "fantassin":
				var fx_script: GDScript = load("res://src/vfx/fantassin_fx.gd")
				for i in 6:
					fx_script.call("charge_pulse", arena, _player.global_position + Vector3.UP * 1.2, float(i) / 5.0, i == 5)
					await _frames(4)
				await _shot()
			# Relâchement propre à chaque héros (Sévère : Éventail d'éclats, 2026-11-24)
			var release := {"fantassin": "_release_lunge", "demain_9": "_release_lunge", "breche": "_release_push",
				"severe": "_release_fan"}
			(_player.get("_moves") as Object).call(str(release.get(_hero, "_release_lunge")), fwd, 1.0)
			await _burst(6, 2)
		"dash":
			await _tap(InputFrame.DASH)
			await _frames(2)
			await _tap(InputFrame.ATTACK)
			await _burst(6, 2)
		"ultime":
			(_player.get("_ult") as Object).call("set_charge", 1000.0)
			await _tap(InputFrame.ULTIMATE)
			await _burst(10, 3)
			if _hero == "severe":   # préparation d'une seconde : la vague part ensuite
				await _burst(8, 2)
		"moulinet":
			# Clic, clic, pause, clic (rythme du test hero_advanced_combos_test.gd, à 2 ticks par image)
			await _tap(InputFrame.ATTACK)
			await _frames(8)
			await _tap(InputFrame.ATTACK)
			await _frames(22)
			await _tap(InputFrame.ATTACK)
			await _frames(3)
			await _burst(8, 2)
		"gerbes":
			# Chaque type de gerbe seul, devant le héros (diagnostic de fx_bursts.gd)
			var bursts: GDScript = load("res://src/vfx/aaa/fx_bursts.gd")
			var at := _player.global_position + fwd * 3.0 + Vector3.UP * 1.0
			for kind in 6:
				var ok: bool = bursts.call("emit", arena, kind, at, Vector3.UP, Color(0.25, 0.95, 0.85), 30, 1.0, 2.0)
				print("GERBE ", kind, " ", ok)
				await _frames(4)
				await _shot()
				await _frames(10)
		"pieces":
			# Diagnostic (2026-11-24) : chaque pièce AAA du héros jouée seule, à découvert, à 3 m devant lui
			var at := _player.global_position + right * 2.5 + fwd * 1.5
			if _hero == "breche":
				var bfx: GDScript = load("res://src/vfx/breche_fx.gd")
				bfx.call("wave_burst", arena, at, 2.8, 0.19, 0.3)
				await _burst(4, 2)
				await _frames(20)
				bfx.call("line_wave", arena, at - right * 2.0, right, 4.5, 0.25)
				await _burst(4, 3)
				await _frames(20)
				bfx.call("citadel_rise", arena, at, 0.48, fwd)
				await _burst(3, 3)
				bfx.call("wave_burst", arena, at, 8.3, 0.48, 1.0)
				await _burst(3, 3)
				print("LAB ", _n, " images")
				quit()
				return
			var fx: GDScript = load("res://src/vfx/severe_fx.gd")
			fx.call("split_burst", arena, at + Vector3.UP * 1.05, right)
			await _burst(4, 2)
			fx.call("comet", arena, null, at + Vector3.UP * 1.0 - right * 1.5, right, 3.0)
			await _burst(3, 2)
			fx.call("eruption", arena, at, 3.0, 1.0)
			await _burst(4, 3)
			var dirs: Array[Vector3] = [fwd.rotated(Vector3.UP, 0.4), fwd, fwd.rotated(Vector3.UP, -0.4)]
			fx.call("fan_release", arena, at + Vector3.UP * 1.2, dirs, 1.0)
			await _burst(2, 2)
		"emprise":
			# Marques d'Emprise (2026-11-25) : 1, 2 et 3 marques sur trois ennemis, puis la lame les arrache sur le
			# plus marqué (volutes aspirées vers le Fantassin, éclat à 3 marques)
			var marked: Array[Node3D] = []
			for e in get_nodes_in_group("enemy"):
				marked.append(e as Node3D)
			marked.sort_custom(func(a: Node3D, b: Node3D) -> bool:
				return a.global_position.distance_to(_player.global_position) < b.global_position.distance_to(_player.global_position))
			for i in mini(3, marked.size()):
				_player.call("_add_rust", marked[i], i + 1)
			await _frames(6)
			await _burst(2, 6)
			_player.call("rust_rip", marked[2], true)
			_player.call("rust_rip", marked[1], true)
			await _burst(8, 2)
		"plongeon":
			await _tap(InputFrame.JUMP)
			await _frames(9)
			await _tap(InputFrame.ATTACK)
			await _burst(12, 1)
			await _frames(4)
			await _shot()
	print("LAB ", _n, " images")
	quit()

