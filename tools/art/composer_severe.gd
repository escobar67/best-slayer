extends SceneTree
## Compose des clips de Sévère à partir de poses de la banque reciblée (`severe_banque.res`, Quaternius UAL, CC0).
## Retours de Juan David du 2026-12-05 :
## - « Explosion » (fin du combo) : bras levés pour rassembler l'énergie, puis les deux bras frappent vers l'avant ;
##   on sent le corps entier déclencher l'explosion ;
## - « Incantation » (clic droit maintenu) : bras droit levé au-dessus de la tête, main gauche tendue vers l'avant.
## Aucune pose n'est écrite à la main : chaque clé est une image d'un clip reciblé (`clip@fraction de sa durée`).
## À relancer après `recibler_ual_severe.gd` :
## godot --headless --path . -s tools/art/composer_severe.gd

const BANK := "res://assets/animations/severe_banque.res"
## nom -> {length, loop, keys: [[temps (fraction), pose de base, {préfixe d'os: pose superposée}]]}
const CLIPS := {
	"Explosion": {"length": 0.8, "loop": false, "keys": [
		[0.0, "Pistol_Aim_Up@0.5", {}],
		[0.3, "Pistol_Aim_Up@0.5", {}],
		[0.42, "Poussee_Double@0.5", {}],
		[0.75, "Poussee_Double@0.5", {}],
		[1.0, "Poussee_Double@0.85", {}],
	]},
	"Incantation": {"length": 2.0, "loop": true, "keys": [
		[0.0, "Spell_Simple_Idle_Loop@0.0", {"Right": "Pistol_Aim_Up@0.5"}],
		[0.5, "Spell_Simple_Idle_Loop@0.5", {"Right": "Pistol_Aim_Up@0.5"}],
		[1.0, "Spell_Simple_Idle_Loop@1.0", {"Right": "Pistol_Aim_Up@0.5"}],
	]},
}


func _initialize() -> void:
	var lib := (load(BANK) as AnimationLibrary).duplicate(true) as AnimationLibrary
	for clip_name: String in CLIPS:
		var spec: Dictionary = CLIPS[clip_name]
		var base := lib.get_animation(str((spec["keys"][0][1] as String).split("@")[0]))
		var anim := Animation.new()
		anim.length = float(spec["length"])
		anim.loop_mode = Animation.LOOP_LINEAR if bool(spec["loop"]) else Animation.LOOP_NONE
		for t in base.get_track_count():
			var track := anim.add_track(base.track_get_type(t))
			var path := base.track_get_path(t)
			anim.track_set_path(track, path)
			var bone := str(path).get_slice(":", 1)
			for key: Array in spec["keys"]:
				var pose := str(key[1])
				for prefix: String in (key[2] as Dictionary):
					if bone.begins_with(prefix):
						pose = str(key[2][prefix])
				var time := float(key[0]) * anim.length
				var src := lib.get_animation(pose.get_slice("@", 0))
				var st := src.find_track(path, base.track_get_type(t))
				var at := float(pose.get_slice("@", 1)) * src.length
				if base.track_get_type(t) == Animation.TYPE_ROTATION_3D:
					anim.rotation_track_insert_key(track, time, src.rotation_track_interpolate(st, at))
				else:
					anim.position_track_insert_key(track, time, src.position_track_interpolate(st, at))
		lib.add_animation(clip_name, anim)
		print("composé : ", clip_name)
	var err := ResourceSaver.save(lib, BANK)
	print("-> ", BANK, " err=", err)
	quit(err)
