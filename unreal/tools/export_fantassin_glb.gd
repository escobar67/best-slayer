extends SceneTree
## Exporte le Fantassin **tel qu'il est en jeu** vers un GLB pour Unreal (partie courte, étape 2 du plan).
##
## Le Fantassin du jeu n'est pas `chr_fantassin_anim.glb` (ancien modèle, repli de dépannage) mais la scène Tripo
## `chr_fantassin_tripo.tscn` (`tripo_swap.gd > USE_TRIPO_MODEL`) : maillage Tripo + épée et lames (maillages Godot
## `.res`) + clips cuits dans des bibliothèques Godot (`hero_animator.gd`) que le GLB d'origine ne contient pas.
## Ce script assemble tout cela comme le fait `HeroAnimator.setup` et l'écrit en GLB standard :
## - tous les clips des bibliothèques du modèle Tripo (base, posture, ual, kit, quaternius) + les 2 poses de
##   l'estoc plongeant fabriquées au chargement (`proc`), renommés `<bibliothèque>__<clip>` (Unreal refuse « / ») ;
## - l'épée (main droite) et les lames (dos) attachées à leurs os ;
## - à côté, `<sortie>.clips.json` : durée, boucle et méta `impact` de chaque clip (lu par le portage du combat).
##
## Usage (depuis la racine du dépôt, après un import Godot `--import`) :
##   godot --headless --path . -s unreal/tools/export_fantassin_glb.gd -- <sortie.glb>
## Pas couvert : `BrasSousCape` (modificateur d'os Godot qui rentre le bras sous la cape à chaque image) et
## `HeroFlinch` (réaction au coup ajoutée par-dessus le clip) : à refaire côté Unreal (Control Rig / Anim BP).

const SCENE := "res://assets/models/characters/chr_fantassin_tripo.tscn"
const HERO_DATA := "res://assets/data/heroes/fantassin.json"
const HeroAnimator := preload("res://src/gameplay/player/hero_animator.gd")
## Bibliothèques posées par `HeroAnimator.setup` sur le modèle Tripo (nom → chemin), en plus de celle de la scène.
const LIBRARIES := {
	"quaternius": HeroAnimator.TRIPO_MOTION_PATH,
	"posture": HeroAnimator.TRIPO_POSTURE_PATH,
	"ual": HeroAnimator.TRIPO_UAL_PATH,
	"kit": HeroAnimator.TRIPO_KIT_PATH,
}
const SEPARATOR := "__"


func _init() -> void:
	var args := OS.get_cmdline_user_args()
	if args.is_empty():
		push_error("Usage : -s unreal/tools/export_fantassin_glb.gd -- <sortie.glb>")
		quit(2)
		return
	quit(_export(args[0]))


func _export(out_path: String) -> int:
	var model := (load(SCENE) as PackedScene).instantiate() as Node3D
	root.add_child(model)
	var player := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	if player == null:
		push_error("AnimationPlayer introuvable dans " + SCENE)
		return 1
	for lib_name: String in LIBRARIES:
		if not player.has_animation_library(lib_name):
			player.add_animation_library(lib_name, load(LIBRARIES[lib_name]) as AnimationLibrary)
	_add_plunge_poses(model, player)
	HeroAnimator.pin_sword(player)

	# Une seule bibliothèque aux noms plats : le GLB n'a pas de notion de bibliothèque.
	var flat := AnimationLibrary.new()
	var clips := {}
	for lib_name: StringName in player.get_animation_library_list():
		var lib := player.get_animation_library(lib_name)
		for clip: StringName in lib.get_animation_list():
			var anim := lib.get_animation(clip).duplicate(true) as Animation
			var flat_name := (str(lib_name) + SEPARATOR + str(clip)) if str(lib_name) != "" else str(clip)
			flat_name = flat_name.replace("/", SEPARATOR).replace(" ", "_")
			flat.add_animation(flat_name, anim)
			var meta := {}
			for key: StringName in anim.get_meta_list():
				meta[str(key)] = anim.get_meta(key)
			clips[flat_name] = {
				"godot": (str(lib_name) + "/" + str(clip)) if str(lib_name) != "" else str(clip),
				"length_s": snappedf(anim.length, 0.0001),
				"loop": anim.loop_mode != Animation.LOOP_NONE,
				"meta": meta,
			}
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

	var sidecar := FileAccess.open(out_path.get_basename() + ".clips.json", FileAccess.WRITE)
	sidecar.store_string(JSON.stringify({
		"_doc": "Clips du Fantassin exportés par unreal/tools/export_fantassin_glb.gd : nom dans le GLB → clip Godot, durée, boucle, méta (impact = s de la pointe d'épée la plus rapide). Correspondance pièce du kit → clip : hero_animator.gd > KIT_CLIPS / TRIPO_CLIPS (séparateur « / » remplacé par « __ »).",
		"kit_clips": _flat_map(HeroAnimator.KIT_CLIPS),
		"alias_clips": _flat_map(HeroAnimator.TRIPO_CLIPS),
		"clips": clips,
	}, "\t", true))
	print("Fantassin exporté : %s (%d clips)" % [out_path, clips.size()])
	return 0


## Poses de l'estoc plongeant (`proc/plunge_dive`, `proc/plunge_plant`) : fabriquées par `HeroAnimator` au chargement
## à partir de `heroes/fantassin.json > poses > plunge`. On lui donne un héros factice qui ne porte que ces données.
func _add_plunge_poses(model: Node3D, player: AnimationPlayer) -> void:
	var fake_script := GDScript.new()
	fake_script.source_code = "extends CharacterBody3D\nvar hero := {}\n"
	fake_script.reload()
	var fake := CharacterBody3D.new()
	fake.set_script(fake_script)
	fake.set("hero", JSON.parse_string(FileAccess.get_file_as_string(HERO_DATA)))
	var animator := HeroAnimator.new()
	animator.hero = fake
	animator.player = player
	animator.call("_build_plunge_poses", model)
	animator.free()
	fake.free()


func _flat_map(table: Dictionary) -> Dictionary:
	var out := {}
	for key: String in table:
		out[key] = str(table[key]).replace("/", SEPARATOR)
	return out
