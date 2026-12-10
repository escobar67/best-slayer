extends SceneTree
## Inclinaison des pieds d'un héros Tripo (2026-12-10, « toujours sur la pointe des pieds ») : pour chaque clip, angle
## (degrés) entre l'axe cheville → base des orteils et le sol, au repos (T-pose) puis moyen / min / max sur le clip, et
## hauteur de la cheville. Un pied à plat au repos du modèle doit garder à peu près son angle de repos dans Idle.
## Usage : Godot --headless --path . -s res://tools/qa/mesure_pieds_heros.gd -- <scène .tscn> [clip…]

const P := "mixamorig_"


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var model := (load(args[0]) as PackedScene).instantiate() as Node3D
	root.add_child(model)
	await process_frame
	var player: AnimationPlayer = model.get_node_or_null("Rig/RosterMotion")
	if player == null:
		player = model.find_children("*", "AnimationPlayer", true, false)[0]
	var sk := model.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	player.stop()
	sk.reset_bone_poses()
	print("repos : G %.1f°  D %.1f°" % [_pitch(sk, "Left"), _pitch(sk, "Right")])
	var clips: Array = args.slice(1) if args.size() > 1 else Array(player.get_animation_list())
	for clip: String in clips:
		if not player.has_animation(clip):
			print("%-22s absent" % clip)
			continue
		var a := player.get_animation(clip)
		player.play(clip)
		var lo := INF
		var hi := -INF
		var sum := 0.0
		var n := 0
		var t := 0.0
		while t <= a.length:
			player.seek(t, true)
			player.pause()
			for side in ["Left", "Right"]:
				var p := _pitch(sk, side)
				lo = minf(lo, p)
				hi = maxf(hi, p)
				sum += p
				n += 1
			t += 1.0 / 15.0
		print("%-22s moy %6.1f°  min %6.1f°  max %6.1f°" % [clip, sum / n, lo, hi])
	quit()


## Angle (degrés) de l'axe cheville → orteils sous l'horizontale (positif = pointe vers le bas).
func _pitch(sk: Skeleton3D, side: String) -> float:
	var foot := (sk.global_transform * sk.get_bone_global_pose(sk.find_bone(P + side + "Foot"))).origin
	var toe := (sk.global_transform * sk.get_bone_global_pose(sk.find_bone(P + side + "ToeBase"))).origin
	var d := toe - foot
	return rad_to_deg(atan2(-d.y, Vector2(d.x, d.z).length()))
