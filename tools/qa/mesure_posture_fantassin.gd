extends SceneTree
## Mesures d'une pose de repos du Fantassin (2026-11-27, chantier « idle avec prestance ») : balancement du bassin,
## roulis des épaules et du bassin, rotation du torse, glissement des pieds, bouclage, hauteur de la pointe de l'épée
## et distance lame / jambes. Observations seulement (aucun verdict) : les seuils sont dans les tests.
## godot --headless --path . -s tools/qa/mesure_posture_fantassin.gd -- <clip> [<clip> ...]
## Un clip du GLB (« idle ») ou d'une bibliothèque : « posture/idle » charge `assets/animations/fantassin_posture.res`.

const MODEL := "res://assets/models/characters/chr_fantassin_anim.glb"
const LIBS := {"posture": "res://assets/animations/fantassin_posture.res"}
const Measure := preload("res://tools/qa/posture_measure.gd")


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var model := (load(MODEL) as PackedScene).instantiate() as Node3D
	root.add_child(model)
	var player := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	for lib: String in LIBS:
		if ResourceLoader.exists(LIBS[lib]):
			player.add_animation_library(lib, load(LIBS[lib]) as AnimationLibrary)
	var clips := OS.get_cmdline_user_args()
	if clips.is_empty():
		clips = PackedStringArray(["idle"])
	for clip in clips:
		if not player.has_animation(clip):
			print("clip absent : ", clip)
			continue
		var m: Dictionary = Measure.measure(model, player, clip, 90)
		print("%s : %s" % [clip, JSON.stringify(m)])
	quit()
