extends SceneTree
## Exporte un héros du roster (Sévère, Demain-9, Brèche) **tel qu'il est en jeu** vers un GLB pour Unreal.
##
## Le héros du jeu est la scène Tripo de `hero_roster.gd > MODELS` (`chr_<id>_tripo.tscn`) : GLB Tripo + clips cuits
## dans des bibliothèques Godot (`.res`) que le GLB d'origine ne contient pas. Ce script assemble les clips comme
## `roster_animator.gd > setup` :
## - bibliothèques de la scène (`RosterMotion`), banque reciblée (`heroes/<id>.json > animation_bank`), kit dédié
##   (`RosterAnimator.KIT_PATHS`), et pour Demain-9 le geste d'incantation fabriqué au chargement (`temps`) ;
## - noms plats `<bibliothèque>__<clip>` (Unreal refuse « / »), la bibliothèque sans nom garde le nom du clip ;
## - les accessoires posés à la racine de la scène (croissant de Sévère, remparts de Brèche) ne sont PAS dans le GLB du
##   héros : le jeu les place lui-même chaque image (`roster_animator.gd`). Ils sont listés dans le fichier à côté
##   (`props` : GLB, position, nom du nœud) et importés à part (`models.json > props`).
## À côté : `<sortie>.clips.json` (durée, boucle, méta `impact`, correspondance moment de jeu → clip : `kit_clips`,
## `profile`).
##
## Usage (racine du dépôt, après un import Godot `--import`) :
##   godot --headless --path . -s unreal/tools/export_roster_glb.gd -- <id> <sortie.glb>
## Pas couvert : `HeroFlinch` (réaction au coup par-dessus le clip), lévitation de Sévère et de Demain-9 (hauteur du
## modèle calculée en jeu, `heroes/<id>.json > levitation`) : à refaire côté Unreal.

const SEPARATOR := "__"
## Chargés au lancement (`load`, jamais `preload`) : leurs scripts lisent des autoloads absents à la compilation.
var HeroRoster: GDScript
var RosterAnimator: GDScript


func _initialize() -> void:
	HeroRoster = load("res://src/gameplay/player/hero_roster.gd")
	RosterAnimator = load("res://src/gameplay/player/roster_animator.gd")
	var args := OS.get_cmdline_user_args()
	if args.size() < 2 or not HeroRoster.MODELS.has(args[0]):
		push_error("Usage : -s unreal/tools/export_roster_glb.gd -- <severe|demain_9|breche> <sortie.glb>")
		quit(2)
		return
	quit(_export(args[0], args[1]))


func _export(id: String, out_path: String) -> int:
	var hero: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/heroes/%s.json" % id))
	var model := (HeroRoster.MODELS[id] as PackedScene).instantiate() as Node3D
	root.add_child(model)
	var player := model.get_node_or_null("Rig/RosterMotion") as AnimationPlayer
	if player == null:
		push_error("Rig/RosterMotion introuvable : " + id)
		return 1

	# Sens : les scènes du roster tournent le Rig de 180° (chr_<id>_tripo.tscn : modèle Tripo face +Z → face −Z en jeu),
	# le Fantassin non. Unreal attend tous les personnages comme le Fantassin (orteil devant la cheville en +Z glTF,
	# mesh_yaw_deg −90 → +X) : la rotation du Rig est remise à zéro avant l'export (les pistes visent les os sous le
	# Rig, jamais le Rig lui-même). Contrôle : check_models.py > orteil devant.
	var rig := model.get_node("Rig") as Node3D
	var rig_yaw := rig.rotation_degrees.y
	rig.rotation = Vector3.ZERO

	# Accessoires hors squelette : notés puis retirés du GLB du héros.
	var props := []
	for child in model.get_children():
		if child.name != "Rig" and child is Node3D:
			props.append({"node": str(child.name), "glb": child.scene_file_path,
				"position_m": _vec((child as Node3D).position), "rotation_deg": _vec((child as Node3D).rotation_degrees),
				"scale": _vec((child as Node3D).scale)})
			model.remove_child(child)
			child.free()

	var profile: Dictionary = RosterAnimator.apply_bank(RosterAnimator.PROFILES[id], hero.get("animation_bank", {}), player)
	RosterAnimator.install_kit(player, id)
	if id == "demain_9":
		_install_demain_cast(model, player, hero)

	var flat := AnimationLibrary.new()
	var clips := {}
	for lib_name: StringName in player.get_animation_library_list():
		var lib := player.get_animation_library(lib_name)
		for clip: StringName in lib.get_animation_list():
			var anim := lib.get_animation(clip).duplicate(true) as Animation
			var godot_name := (str(lib_name) + "/" + str(clip)) if str(lib_name) != "" else str(clip)
			var flat_name := _flat(godot_name)
			flat.add_animation(flat_name, anim)
			var meta := {}
			for key: StringName in anim.get_meta_list():
				meta[str(key)] = anim.get_meta(key)
			clips[flat_name] = {"godot": godot_name, "length_s": snappedf(anim.length, 0.0001),
				"loop": anim.loop_mode != Animation.LOOP_NONE, "meta": meta}
	for lib_name: StringName in player.get_animation_library_list():
		player.remove_animation_library(lib_name)
	player.add_animation_library("", flat)

	var doc := GLTFDocument.new()
	var state := GLTFState.new()
	var err := doc.append_from_scene(model, state)
	if err == OK:
		err = doc.write_to_filesystem(state, out_path)
	if err != OK:
		push_error("Export GLB en échec (%d) : %s" % [err, out_path])
		return 1

	var flat_profile := {}
	for key: String in profile:
		flat_profile[key] = _flat_value(profile[key])
	var sidecar := FileAccess.open(out_path.get_basename() + ".clips.json", FileAccess.WRITE)
	sidecar.store_string(JSON.stringify({
		"_doc": "Clips de %s exportés par unreal/tools/export_roster_glb.gd : nom dans le GLB → clip Godot, durée, boucle, méta (impact = s). kit_clips = roster_animator.gd > KIT_CLIPS (moment de jeu → clip dédié) ; profile = PROFILES après la banque (clips de repli et locomotion) ; props = accessoires placés par le jeu, hors du GLB du héros." % id,
		"kit_clips": _flat_value(RosterAnimator.KIT_CLIPS.get(id, {})),
		"profile": flat_profile,
		"props": props,
		"rig_yaw_deg_en_jeu": rig_yaw,
		"clips": clips,
	}, "\t", true))
	print("%s exporté : %s (%d clips, %d accessoires)" % [id, out_path, clips.size(), props.size()])
	return 0


## Geste d'incantation de Demain-9 (`roster_animator.gd > _install_demain_cast`), fabriqué au chargement : on lui
## donne un animateur factice qui ne porte que le modèle, le lecteur et la durée de préparation de l'ultime.
func _install_demain_cast(model: Node3D, player: AnimationPlayer, hero: Dictionary) -> void:
	var fake_kit_script := GDScript.new()
	fake_kit_script.source_code = "extends RefCounted\nvar id := \"\"\nvar ultimate_data := {}\n"
	fake_kit_script.reload()
	var fake_kit := fake_kit_script.new() as RefCounted
	fake_kit.set("id", "demain_9")
	fake_kit.set("ultimate_data", hero.get("ultimate", {}))
	var animator := RosterAnimator.new() as Node
	animator.set("kit", fake_kit)
	animator.set("_visual", model)
	animator.set("_playback", player)
	animator.call("_install_demain_cast")
	animator.free()


func _flat(name: String) -> String:
	return name.replace("/", SEPARATOR).replace(" ", "_")


func _flat_value(value: Variant) -> Variant:
	if value is String:
		return _flat(value)
	if value is Array:
		return (value as Array).map(func(v: Variant) -> Variant: return _flat_value(v))
	if value is Dictionary:
		var out := {}
		for key: Variant in value:
			out[key] = _flat_value(value[key])
		return out
	return value


func _vec(v: Vector3) -> Array:
	return [snappedf(v.x, 0.0001), snappedf(v.y, 0.0001), snappedf(v.z, 0.0001)]
