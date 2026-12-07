extends SceneTree
## Nouveau modèle du Fantassin (2026-12-06) : le héros rentre-t-il dans le sol ? Pour chaque clip, à 60 instants, la
## hauteur de la semelle la plus basse (os des pieds et des orteils, rapportés à leur hauteur au repos, où la semelle touche le sol) et
## l'écart horizontal du bassin, pour l'ancien modèle et la scène Tripo, dans le repère du héros (sol à y = 0).
## godot --headless --path . -s res://tools/qa/mesure_pieds_fantassin.gd
const MODELS := {"ancien": "res://assets/models/characters/chr_fantassin_anim.glb",
	"tripo": "res://assets/models/characters/chr_fantassin_tripo.tscn"}
const FEET := ["mixamorig_LeftFoot", "mixamorig_RightFoot", "mixamorig_LeftToeBase", "mixamorig_RightToeBase"]
const STEPS := 60
const EXTRA_LIBS := {"quaternius": "res://assets/animations/fantassin_tripo_quaternius.res",
	"posture": "res://assets/animations/fantassin_tripo_posture.res",
	"ual": "res://assets/animations/fantassin_tripo_ual.res"}


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var results := {}
	for key: String in MODELS:
		var m := (load(MODELS[key]) as PackedScene).instantiate() as Node3D
		root.add_child(m)
		var sk := m.find_child("Skeleton3D", true, false) as Skeleton3D
		var ap := m.find_child("AnimationPlayer", true, false) as AnimationPlayer
		var rest_low := INF
		for f: String in FEET:
			rest_low = minf(rest_low, (sk.global_transform * sk.get_bone_global_rest(sk.find_bone(f))).origin.y)
		var sole := rest_low   # au repos, la semelle est posée au sol (y = 0) : l'os le plus bas est à `sole` au-dessus
		if key == "tripo":   # bibliothèques ajoutées en jeu par HeroAnimator (attente, posture, coups de la banque)
			for lib: String in EXTRA_LIBS:
				if ResourceLoader.exists(EXTRA_LIBS[lib]):
					ap.add_animation_library(lib, load(EXTRA_LIBS[lib]))
		var hips := sk.find_bone("mixamorig_Hips")
		var line := []
		for clip: StringName in ap.get_animation_list():
			var anim := ap.get_animation(clip)
			ap.play(clip)
			var lo := INF
			var hi := -INF
			var under := 0
			var drift := 0.0
			var h0 := Vector3.ZERO
			for i in STEPS + 1:
				ap.seek(anim.length * i / STEPS, true)
				var low := INF
				for f: String in FEET:
					low = minf(low, (sk.global_transform * sk.get_bone_global_pose(sk.find_bone(f))).origin.y - sole)
				lo = minf(lo, low)
				hi = maxf(hi, low)
				if low < -0.03:
					under += 1
				var h := (sk.global_transform * sk.get_bone_global_pose(hips)).origin
				if i == 0:
					h0 = h
				drift = maxf(drift, Vector2(h.x - h0.x, h.z - h0.z).length())
			line.append("%s: semelle min %.3f max %.3f, sous le sol %d/%d, bassin écart %.2f" % [clip, lo, hi, under,
				STEPS + 1, drift])
		results[key] = line
		print("== ", key, " (repos : os le plus bas du pied à ", snappedf(sole, 0.001), " m)")
		for l: String in line:
			print("  ", l)
		m.free()
	quit()
