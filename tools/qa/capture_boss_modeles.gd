extends SceneTree
## Captures des modèles des boss depuis la caméra de jeu (modèles 3D des boss, 2026-11-18) : chaque boss est posé
## devant le héros, figé, puis photographié au repos et dans ses poses clés (préparation et coup de chaque attaque,
## étourdi). Sert à comparer les anciens boss en primitives et les modèles riggés.
## Suffixe `combat` : combat réel filmé image par image (états, clips, mort) au lieu des poses figées.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 -s res://tools/qa/capture_boss_modeles.gd -- <suffixe> [boss ...]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_boss_modeles.gd -- apres

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-18"
const SCENES := {
	"contremaitre": "res://src/gameplay/bosses/contremaitre.tscn",
	"mere_crachat": "res://src/gameplay/bosses/mere_crachat.tscn",
	"astrarique": "res://src/gameplay/bosses/astrarique.tscn",
	"grand_recycleur": "res://src/gameplay/bosses/grand_recycleur.tscn",
}
## Distance du boss devant le héros (m) : le boss entier tient dans le cadre.
const DISTANCE := 14.0

var _suffix := "apres"
var _ids: Array = []


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_suffix = args[0]
	_ids = args.slice(1) if args.size() > 1 else SCENES.keys()
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await _wait(2)
	var img := root.get_viewport().get_texture().get_image()
	var file := "boss-modele-%s-%s-%s.png" % [name, _suffix, DATE]
	print("SHOT ", file, " ", img.save_png(ProjectSettings.globalize_path(OUT + file)))


func _run() -> void:
	root.get_node("MatchSettings").set("mutators", "off")
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(12)
	var arena := current_scene
	arena.get_node("WaveManager").set_physics_process(false)
	var player := get_first_node_in_group("player") as Node3D
	player.set("hub_mode", true)
	var cam := player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	if _suffix == "combat":
		await _run_combat(arena, player, fwd)
		quit()
		return
	for id: String in _ids:
		var boss := (load(SCENES[id]) as PackedScene).instantiate() as Node3D
		arena.add_child(boss)
		boss.global_position = player.global_position + fwd * DISTANCE + fwd.cross(Vector3.UP) * 1.5
		boss.set_physics_process(false)
		await create_timer(0.5).timeout
		var to := player.global_position - boss.global_position
		var body := boss.get_node("Body") as Node3D
		body.rotation.y = atan2(-to.x, -to.z) + 0.45   # trois quarts face
		await create_timer(0.4).timeout
		await _shot("%s-1-repos" % id)
		var model := body.get_node_or_null("Model")
		if model != null and model.has_method("pose_for_capture"):
			for clip: String in model.call("capture_clips"):
				model.call("pose_for_capture", clip)
				await _wait(3)
				await _shot("%s-%s" % [id, clip])
		boss.queue_free()
		await _wait(3)
	quit()


## Mode « combat » (suffixe `combat`) : le boss vit sa vie contre le héros (invulnérable), une image par seconde,
## l'état et le clip joué sont écrits dans la sortie ; puis il meurt et sa dépouille est photographiée.
func _run_combat(arena: Node, player: Node3D, fwd: Vector3) -> void:
	for id: String in _ids:
		var boss := (load(SCENES[id]) as PackedScene).instantiate() as Node3D
		arena.add_child(boss)
		boss.global_position = player.global_position + fwd * DISTANCE
		var model := boss.get_node_or_null("Body/Model")
		for i in 24:
			await create_timer(0.35).timeout
			print("ETAT %s t=%.2f state=%s attack=%s clip=%s" % [id, i * 0.35, boss.get("state"), boss.get("_attack"),
					model.get("current") if model != null else "-"])
			if i % 3 == 2:
				await _shot("%s-combat-%02d" % [id, i / 3])
		# La mort se joue devant la caméra, où qu'ait fini le combat
		boss.set_physics_process(false)
		boss.global_position = player.global_position + fwd * DISTANCE
		await _wait(2)
		boss.call("_die", true)
		await create_timer(0.9).timeout
		await _shot("%s-combat-mort-1" % id)
		await create_timer(1.6).timeout
		await _shot("%s-combat-mort-2" % id)
		print("DEPOUILLE %s modele_valide=%s boss_valide=%s" % [id, is_instance_valid(model), is_instance_valid(boss)])
		await create_timer(4.5).timeout
		print("DEPOUILLE_FIN %s modele_valide=%s" % [id, is_instance_valid(model)])
