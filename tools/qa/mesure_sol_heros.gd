extends SceneTree
## Mesure du contact au sol d'un héros du roster (2026-12-07, « Demain-9 ne touche pas le sol ») : pour chaque clip de
## la scène, point le plus bas du maillage déformé (min et max sur le clip, en mètres, sol = 0) et plus bas sommet
## des pieds. Un clip au sol doit avoir un min proche de 0.
## Usage : Godot --headless --path . -s res://tools/qa/mesure_sol_heros.gd -- <scène .tscn> [clip…]

const Sol := preload("res://tools/qa/sol_maillage.gd")


func _init() -> void:
	var args := OS.get_cmdline_user_args()
	var root := (load(args[0]) as PackedScene).instantiate() as Node3D
	get_root().add_child(root)
	await process_frame
	var player: AnimationPlayer = root.get_node_or_null("Rig/RosterMotion")
	if player == null:
		player = root.find_children("*", "AnimationPlayer", true, false)[0]
	var sk := root.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	var clips: Array = args.slice(1) if args.size() > 1 else Array(player.get_animation_list())
	for clip: String in clips:
		if not player.has_animation(clip):
			continue
		player.play(clip)
		var length := player.current_animation_length
		var lo := INF
		var hi := -INF
		for i in 13:
			player.seek(length * float(i) / 12.0, true)
			sk.force_update_all_bone_transforms()
			var y := Sol.lowest(sk, root)
			lo = minf(lo, y)
			hi = maxf(hi, y)
		print("%-36s min %+.3f  max %+.3f" % [clip, lo, hi])
	quit()
