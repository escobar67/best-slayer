extends SceneTree
## Relève les poses réelles du jeu pour le contrôle d'articulations des héros dans Blender
## (`tools/blender/heros_splash/controle_articulations.py`). Sans rendu : tourne en quelques secondes.
## <godot> --headless --path . -s res://tools/qa/dump_poses_heros.gd -- <fichier.json> [héros…]
## Pour chaque héros : os, parents, repos global, puis la pose globale de chaque os à 5 instants de chaque clip joué
## par le jeu (profil de `roster_animator.gd`). Repère : celui du squelette Godot (Y vers le haut).

const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const RosterAnimator := preload("res://src/gameplay/player/roster_animator.gd")
const FANTASSIN := "res://assets/models/characters/chr_fantassin_anim.glb"
const FANTASSIN_EXTRA := "res://assets/animations/fantassin_quaternius.res"
const SAMPLES := 5


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := Array(OS.get_cmdline_user_args())
	var out_path: String = args.pop_front() if not args.is_empty() else "user://poses_heros.json"
	var heroes: Array = args if not args.is_empty() else Roster.IDS
	var out := {}
	for hero: String in heroes:
		out[hero] = await _hero(hero)
	var file := FileAccess.open(out_path, FileAccess.WRITE)
	file.store_string(JSON.stringify(out))
	file.close()
	print("poses : ", out_path)
	quit()


func _hero(hero: String) -> Dictionary:
	var model: Node3D
	var player: AnimationPlayer
	if hero == "fantassin":
		model = (load(FANTASSIN) as PackedScene).instantiate() as Node3D
		player = model.find_child("AnimationPlayer", true, false) as AnimationPlayer
		player.add_animation_library("quaternius", load(FANTASSIN_EXTRA))
	else:
		model = (Roster.MODELS[hero] as PackedScene).instantiate() as Node3D
		player = model.get_node_or_null("Rig/RosterMotion") as AnimationPlayer
		if player == null:
			player = model.get_node("Rig").find_child("AnimationPlayer", true, false) as AnimationPlayer
	root.add_child(model)
	await process_frame
	var skeleton := model.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	var data := {"bones": [], "parents": [], "rest": [], "clips": {}}
	for b in skeleton.get_bone_count():
		data.bones.append(skeleton.get_bone_name(b))
		data.parents.append(skeleton.get_bone_parent(b))
		data.rest.append(_flat(skeleton.get_bone_global_rest(b)))
	for clip: String in _clips(hero, player):
		var length := player.get_animation(clip).length
		player.play(clip)
		player.speed_scale = 0.0
		var frames := []
		for s in SAMPLES:
			player.seek(length * float(s) / float(SAMPLES - 1) * 0.98, true)
			await process_frame
			var pose := []
			for b in skeleton.get_bone_count():
				pose.append(_flat(skeleton.get_bone_global_pose(b)))
			frames.append(pose)
		data.clips[clip] = frames
	model.queue_free()
	await process_frame
	return data


func _clips(hero: String, player: AnimationPlayer) -> Array:
	if hero == "fantassin":
		return ["idle", "run", "attack_1", "attack_2", "attack_3", "dash", "jump", "throw", "quaternius/ultimate", "hit"].filter(
			func(c: String) -> bool: return player.has_animation(c))
	var p: Dictionary = RosterAnimator.PROFILES[hero]
	var out := [p.idle, p.run]
	out.append_array(p.combo)
	for key in ["dash", "jump", "air", "plunge", "skill", "charge", "ultimate", "land"]:
		if p.has(key) and not out.has(p[key]):
			out.append(p[key])
	out.append("Hit_Chest")
	return out.filter(func(c: String) -> bool: return player.has_animation(c))


func _flat(t: Transform3D) -> Array:
	var b := t.basis
	return [b.x.x, b.x.y, b.x.z, b.y.x, b.y.y, b.y.z, b.z.x, b.z.y, b.z.z, t.origin.x, t.origin.y, t.origin.z]
