extends SceneTree
## Planche de poses image par image du Fantassin (modèle Tripo du jeu : cape, épée, bras sous la cape), audit AAA
## 2026-12-09, constat 9. Une ligne par clip, FRAMES images réparties sur sa durée, vue de trois quarts face, sol et
## repère d'origine visibles (pieds qui glissent : le point rouge marque l'origine du modèle).
## Les bibliothèques sont posées comme en jeu (`HeroAnimator.install_posture` + quaternius + kit + poses fabriquées).
## Un clip peut s'écrire `clip@vitesse` : la ligne montre alors ce que l'écran affichait (vitesse du lecteur
## appliquée, départ décalé comme `_play_synced`), pour les planches « avant ».
##   xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver opengl3 --resolution 1280x720 \
##     --audio-driver Dummy -s res://tools/qa/capture_animations_heros.gd -- <fichier.jpg> <clip>[@début:durée] …
## `clip@début:durée` : seulement la tranche [début, début + durée] (s) du clip (ce que l'écran montrait avant).
## `flinch:x:z` : garde au repos et réaction au coup (`HeroFlinch`) poussée vers (x, 0, z) (monde ; la caméra regarde
## le héros de trois quarts face, +x = sa gauche à l'écran), sur la durée de la réaction.
## `hero=<id>` (après `n=`, facultatif) : Sévère, Demain-9 ou Brèche sur leur modèle Tripo du jeu (`hero_roster.gd`),
## banque et clips du kit posés comme en jeu (`RosterAnimator.apply_bank`, `install_kit`). Défaut : Fantassin.

const HeroFlinch := preload("res://src/gameplay/player/hero_flinch.gd")
const TripoSwap := preload("res://src/gameplay/player/tripo_swap.gd")
const HeroAnimator := preload("res://src/gameplay/player/hero_animator.gd")
## Chargés à l'exécution (`load`) : ils dépendent des autoloads, inconnus à la compilation d'un script `-s`.
var RosterAnimator: GDScript
var Roster: GDScript
const TILE := Vector2i(200, 260)
const FRAMES := 7
## Images par ligne (`n=12` en premier argument après le fichier).
var frames := FRAMES


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := Array(OS.get_cmdline_user_args())
	var out: String = args.pop_front() if not args.is_empty() else "/tmp/planche.jpg"
	if not args.is_empty() and str(args[0]).begins_with("n="):
		frames = int(str(args.pop_front()).substr(2))
	var hero_id := "fantassin"
	if not args.is_empty() and str(args[0]).begins_with("hero="):
		hero_id = str(args.pop_front()).substr(5)
	var world := Node3D.new()
	root.add_child(world)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.16, 0.17, 0.2)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.55, 0.57, 0.62)
	world.add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-40, 30, 0)
	sun.light_energy = 1.3
	world.add_child(sun)
	var floor_mesh := MeshInstance3D.new()
	floor_mesh.mesh = PlaneMesh.new()
	(floor_mesh.mesh as PlaneMesh).size = Vector2(10, 10)
	var grid := StandardMaterial3D.new()
	grid.albedo_color = Color(0.32, 0.33, 0.36)
	floor_mesh.material_override = grid
	world.add_child(floor_mesh)
	var mark := MeshInstance3D.new()
	mark.mesh = SphereMesh.new()
	(mark.mesh as SphereMesh).radius = 0.035
	(mark.mesh as SphereMesh).height = 0.07
	var red := StandardMaterial3D.new()
	red.albedo_color = Color(0.9, 0.1, 0.1)
	red.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mark.material_override = red
	world.add_child(mark)
	RosterAnimator = load("res://src/gameplay/player/roster_animator.gd")
	Roster = load("res://src/gameplay/player/hero_roster.gd")
	var hero_data: Variant = JSON.parse_string(FileAccess.get_file_as_string(
		"res://assets/data/heroes/%s.json" % hero_id))
	var scene: PackedScene = load(TripoSwap.SCENE_PATH) if hero_id == "fantassin" else Roster.get("MODELS")[hero_id]
	var model := scene.instantiate() as Node3D
	world.add_child(model)
	await process_frame
	var p: AnimationPlayer
	var idle := str(HeroAnimator.TRIPO_CLIPS["idle"])
	if hero_id == "fantassin":
		p = model.find_child("AnimationPlayer", true, false) as AnimationPlayer
		p.add_animation_library("quaternius", load(HeroAnimator.TRIPO_MOTION_PATH) as AnimationLibrary)
		HeroAnimator.install_posture(p)
		HeroAnimator.install_kit(p)
	else:
		p = model.get_node("Rig/RosterMotion") as AnimationPlayer
		var profile: Dictionary = RosterAnimator.apply_bank(RosterAnimator.PROFILES[hero_id],
			(hero_data as Dictionary).get("animation_bank", {}), p)
		RosterAnimator.install_kit(p, hero_id)
		idle = str(profile.idle)
		# Les modèles du roster regardent vers -Z ; remparts de Brèche cachés (placés par l'animateur en jeu, ils
		# masqueraient les bras ici)
		model.rotation.y = PI
		for wall: String in ["RempartL", "RempartR"]:
			var w := model.find_child(wall, true, false) as Node3D
			if w != null:
				w.visible = false
	var cam := Camera3D.new()
	world.add_child(cam)
	cam.fov = 38
	cam.look_at_from_position(Vector3(2.2, 1.5, 3.6), Vector3(0, 0.9, 0))
	cam.make_current()
	var label := Label.new()
	label.add_theme_font_size_override("font_size", 26)
	label.position = Vector2(372, 8)
	root.add_child(label)
	var flinch := HeroFlinch.new()
	(model.find_child("Skeleton3D", true, false) as Skeleton3D).add_child(flinch)
	flinch.configure(hero_data["poses"]["kit"], p)
	var sheet := Image.create(TILE.x * frames, TILE.y * args.size(), false, Image.FORMAT_RGB8)
	for row in args.size():
		var spec := str(args[row]).split("@")
		var clip := spec[0]
		var push := Vector3.ZERO
		if clip.begins_with("flinch:"):
			var xz := clip.split(":")
			push = Vector3(float(xz[1]), 0.0, float(xz[2]))
			clip = idle
		if not p.has_animation(clip):
			print("absent : ", clip)
			continue
		var length := p.get_animation(clip).length
		var t0 := 0.0
		var span := length
		if push != Vector3.ZERO:
			span = flinch.rise_s + flinch.decay_s
		if spec.size() > 1:
			var r := spec[1].split(":")
			t0 = float(r[0])
			span = float(r[1]) if r.size() > 1 else length - t0
		for f in frames:
			var t := t0 + span * float(f) / float(frames - 1)
			p.callback_mode_process = AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_IDLE
			p.play(clip)
			p.seek(minf(t, length) if push == Vector3.ZERO else 0.0, true)
			p.pause()
			label.text = "%s  %.2fs" % [clip.get_file(), t]
			if push != Vector3.ZERO:
				# Lecteur en mode manuel (comme pendant un gel) : la réaction reste à l'instant voulu
				p.callback_mode_process = AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_MANUAL
				flinch.push(push)
				flinch.set("_t", t)
				label.text = "coup reçu %s  %.2fs" % [str(args[row]).substr(7), t]
			for i in 3:
				await process_frame
			var img := root.get_viewport().get_texture().get_image()
			img.convert(Image.FORMAT_RGB8)
			var w := img.get_height() * TILE.x / TILE.y
			var crop := img.get_region(Rect2i((img.get_width() - w) / 2, 0, w, img.get_height()))
			crop.resize(TILE.x, TILE.y, Image.INTERPOLATE_BILINEAR)
			sheet.blit_rect(crop, Rect2i(Vector2i.ZERO, TILE), Vector2i(TILE.x * f, TILE.y * row))
	DirAccess.make_dir_recursive_absolute(out.get_base_dir())
	print("SHOT ", out, " ", sheet.save_jpg(out, 0.85))
	quit()
