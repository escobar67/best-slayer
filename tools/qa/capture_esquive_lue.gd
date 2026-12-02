extends SceneTree
## Esquive au dernier moment (2026-12-02, hero_controller.json > read_dodge) vérifiée dans la vraie arène, depuis la
## caméra de jeu : un vrai Tireur tire, le héros dashe vers l'orbe quand elle arrive à `DODGE_AT` m, l'orbe le traverse
## (Combat ignore le héros invulnérable), puis le héros frappe le Tireur avec le coup renforcé.
## Scénario « controle » : même tir sans dash, pour prouver que l'orbe touche bien le héros. « dash_seul » : le même dash
## sans orbe, pour comparer l'éclat de l'esquive lue au dash ordinaire.
##
## Linux : xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##   --fixed-fps 30 -s res://tools/qa/capture_esquive_lue.gd -- [esquive|controle|dash_seul] [hero_id]
## Sortie : production/qa/evidence/esquive-lue-<scenario>-<hero>-<n>.jpg et lignes « RESULT » dans la console.

const OUT := "res://production/qa/evidence/"
const DODGE_AT := 2.2

var _scenario := "esquive"
var _hero := "fantassin"
var _reads := 0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_scenario = args[0]
	if args.size() > 1:
		_hero = args[1]
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(tag: String) -> void:
	var img := root.get_viewport().get_texture().get_image()
	var file := "esquive-lue-%s-%s-%s.jpg" % [_scenario, _hero, tag]
	print("SHOT ", file, " ", img.save_jpg(ProjectSettings.globalize_path(OUT + file), 0.88))


func _run() -> void:
	var settings := root.get_node("MatchSettings")
	settings.set("mutators", "off")
	settings.set("intro", false)
	if _hero != "fantassin":
		settings.set("hero", _hero)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(20)
	var arena := current_scene
	arena.get_node("WaveManager").set_physics_process(false)
	for e in get_nodes_in_group("enemies"):
		(e as Node).queue_free()
	await _wait(2)
	var player := get_first_node_in_group("player") as Node3D
	player.connect("read_dodge", func() -> void: _reads += 1)
	var cam := player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var tireur := (load("res://src/gameplay/enemies/enemy_ranged.tscn") as PackedScene).instantiate() as Node3D
	arena.add_child(tireur)
	tireur.global_position = player.global_position + fwd * 9.0
	tireur.look_at(player.global_position, Vector3.UP, true)
	var hp0: float = player.get("health")
	var dashed := false
	var read_frame := -1
	var frame := 0
	# Attendre le tir, puis dasher vers l'orbe au dernier moment
	while frame < 300 and (read_frame < 0 or frame < read_frame + 4):
		await _wait(1)
		frame += 1
		var orb: Node3D = null
		for p in get_nodes_in_group("enemy_projectile"):
			orb = p as Node3D
		if orb != null and not dashed and _scenario == "esquive":
			var d := orb.global_position - (player.global_position + Vector3(0.0, 1.0, 0.0))
			d.y = 0.0
			if d.length() <= DODGE_AT:
				print("RESULT dash_at=%.2f m frame=%d cd_before=%.3f" % [d.length(), frame, float(player.get("_dash_cooldown_left"))])
				player.call("_start_dash", d.normalized())
				dashed = true
				await _shot("0-depart")
		if _reads > 0 and read_frame < 0:
			read_frame = frame
			print("RESULT read frame=%d cd_after=%.3f empowered=%s" % [frame, float(player.get("_dash_cooldown_left")),
				str(player.call("is_read_empowered"))])
		if read_frame >= 0:
			await _shot("%d-lue" % (frame - read_frame + 1))
		if _scenario == "controle" and float(player.get("health")) < hp0:
			await _shot("1-touche")
			break
		# « dash_seul » : même dash vers l'avant au même moment, sans orbe à traverser (repère de comparaison)
		if _scenario == "dash_seul" and frame == 88:
			tireur.queue_free()
			for p in get_nodes_in_group("enemy_projectile"):
				(p as Node).queue_free()
			player.call("_start_dash", fwd)
			dashed = true
			await _shot("0-depart")
		if _scenario == "dash_seul" and dashed and frame > 88:
			await _shot("%d-dash" % (frame - 88))
			if frame >= 93:
				break
	print("RESULT reads=%d health %.1f -> %.1f" % [_reads, hp0, float(player.get("health"))])
	if _scenario == "esquive" and _reads > 0:
		# Coup renforcé sur le Tireur : le héros se place à portée, face à lui, et frappe une fois
		var to_t := tireur.global_position - player.global_position
		to_t.y = 0.0
		player.global_position = tireur.global_position - to_t.normalized() * 1.6
		var pivot := player.get("pivot") as Node3D
		pivot.rotation.y = atan2(-to_t.x, -to_t.z)
		await _wait(1)
		var thp: float = tireur.get("health") if tireur.get("health") != null else -1.0
		print("RESULT empowered_before_attack=%s damage_stat=%.3f base_mult=%.3f" % [str(player.call("is_read_empowered")),
			float((player.call("_hero_opts") as Dictionary)["damage_stat"]), float(player.call("damage_multiplier"))])
		player.call("_request_attack")
		for i in 8:
			await _wait(1)
			await _shot("coup-%d" % i)
		print("RESULT tireur_health %.1f -> %.1f empowered_after=%s" % [thp, float(tireur.get("health")) if is_instance_valid(tireur) else -1.0,
			str(player.call("is_read_empowered"))])
	print("FIN")
	quit()
