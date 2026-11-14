extends SceneTree
## Corrige les clips de Brèche reciblés depuis Quaternius (assets/animations/breche_quaternius.res), sans les sources.
## godot --headless --path . -s res://tools/art/fix_breche_motion.gd
##
## Défaut vu image par image (production/qa/evidence/heros-breche-planche*-avant-2026-11-14.png) : le reciblage par
## différence globale (bake_roster_motion.gd > _bake_skeleton) applique au cou et à la tête de Brèche des rotations
## prévues pour un squelette dont le cou est cassé autrement au repos ; « Walk_Carry_Loop » et « Hit_Chest » lui
## renversent la tête vers le ciel. Le cou et la tête reprennent ici une part (NECK_SHARE) de leur mouvement autour
## de la pose de repos, et leur bascule totale est plafonnée (MAX_TILT_DEG). La bibliothèque corrigée porte la
## métadonnée « cou_corrige » : relancer le script ne la corrige pas deux fois (relancer d'abord
## bake_roster_motion.gd pour repartir des clips d'origine).

const MOTION := "res://assets/animations/breche_quaternius.res"
const RIG := "res://assets/models/characters/chr_breche_rig.glb"
const NECK_SHARE := {"Neck": 0.45, "Head": 0.45}
const MAX_TILT_DEG := 22.0
## Clips où le buste se cambre en arrière : part gardée du mouvement du buste. Vide : essayé le 2026-11-14 sur
## Walk_Carry_Loop et Hit_Chest, sans effet visible (la bascule vient du bassin, voir TORSO_FROM_HIPS).
const CHEST_SHARE := {}
## Deuxième passe (métadonnée « buste_corrige ») : bascule du bassin. Le bassin porte les jambes, qui compensent sa
## bascule pour garder les pieds au sol : on ne le touche pas. On redresse le buste en tournant l'os Spine de
## l'inverse de la part retirée : le haut du corps suit un bassin qui ne garderait que `share` de sa bascule.
## Clip : [share du bassin pour le buste, part gardée de la rotation propre de Spine et Spine2].
const TORSO_FROM_HIPS := {
	"Walk_Carry_Loop": [0.25, 0.6],   # regard vers le ciel en garde mobile
	"Hit_Chest": [0.35, 0.6],         # tête renversée à l'impact
	"OverhandThrow": [0.55, 0.65],    # buste plié à près de 90° pendant le lancer
	"Shield_Dash": [0.55, 0.7],       # départ très plié
}
## Shield_Dash : part gardée de la descente du bassin (accroupi très bas au départ).
const DASH_CROUCH_SHARE := 0.55


func _initialize() -> void:
	call_deferred("_fix")


func _fix() -> void:
	var library := load(MOTION) as AnimationLibrary
	var model := (load(RIG) as PackedScene).instantiate() as Node3D
	root.add_child(model)
	var skeleton := model.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	if not library.has_meta("buste_corrige"):
		library.set_meta("buste_corrige", true)
		_fix_torso(library, skeleton)
	if library.has_meta("cou_corrige"):
		print("Brèche : cou déjà corrigé")
		model.free()
		quit(ResourceSaver.save(library, MOTION))
		return
	library.set_meta("cou_corrige", true)
	var changed := 0
	for clip_name in library.get_animation_list():
		var clip := library.get_animation(clip_name)
		for track in clip.get_track_count():
			if clip.track_get_type(track) != Animation.TYPE_ROTATION_3D:
				continue
			var bone := str(clip.track_get_path(track).get_concatenated_subnames())
			var share := float(NECK_SHARE.get(bone, 1.0))
			if bone == "Spine2" and CHEST_SHARE.has(str(clip_name)):
				share = float(CHEST_SHARE[str(clip_name)])
			if share >= 1.0:
				continue
			var rest := skeleton.get_bone_rest(skeleton.find_bone(bone)).basis.get_rotation_quaternion()
			for key in clip.track_get_key_count(track):
				var value: Quaternion = clip.track_get_key_value(track, key)
				var motion := rest.inverse() * value
				motion = Quaternion.IDENTITY.slerp(motion, share)
				var angle := motion.get_angle()
				var limit := deg_to_rad(MAX_TILT_DEG)
				if NECK_SHARE.has(bone) and angle > limit:
					motion = Quaternion.IDENTITY.slerp(motion, limit / angle)
				clip.track_set_key_value(track, key, (rest * motion).normalized())
			changed += 1
	model.free()
	var error := ResourceSaver.save(library, MOTION)
	print("Brèche : ", changed, " pistes de cou et de tête corrigées")
	quit(error)


func _track(clip: Animation, bone: String, type: int) -> int:
	for track in clip.get_track_count():
		if clip.track_get_type(track) == type and str(clip.track_get_path(track).get_concatenated_subnames()) == bone:
			return track
	return -1


func _fix_torso(library: AnimationLibrary, skeleton: Skeleton3D) -> void:
	var hips_rest := skeleton.get_bone_rest(skeleton.find_bone("Hips")).basis.get_rotation_quaternion()
	for clip_name: String in TORSO_FROM_HIPS:
		var clip := library.get_animation(clip_name)
		var share: float = TORSO_FROM_HIPS[clip_name][0]
		var own: float = TORSO_FROM_HIPS[clip_name][1]
		var hips := _track(clip, "Hips", Animation.TYPE_ROTATION_3D)
		var spine := _track(clip, "Spine", Animation.TYPE_ROTATION_3D)
		if hips < 0 or spine < 0:
			continue
		# rotation propre du buste atténuée
		for bone in ["Spine", "Spine2"]:
			var track := _track(clip, bone, Animation.TYPE_ROTATION_3D)
			var rest := skeleton.get_bone_rest(skeleton.find_bone(bone)).basis.get_rotation_quaternion()
			for key in clip.track_get_key_count(track):
				var motion := rest.inverse() * (clip.track_get_key_value(track, key) as Quaternion)
				clip.track_set_key_value(track, key, (rest * Quaternion.IDENTITY.slerp(motion, own)).normalized())
		# bascule du bassin retirée au buste : S' = H⁻¹ · H_cible · S
		for key in clip.track_get_key_count(spine):
			var time := clip.track_get_key_time(spine, key)
			var h := clip.rotation_track_interpolate(hips, time)
			var target := hips_rest * Quaternion.IDENTITY.slerp(hips_rest.inverse() * h, share)
			var s: Quaternion = clip.track_get_key_value(spine, key)
			clip.track_set_key_value(spine, key, (h.inverse() * target * s).normalized())
		print("  ", clip_name, " : buste redressé (bassin ", share, ", buste ", own, ")")
	var dash := library.get_animation("Shield_Dash")
	var height := _track(dash, "Hips", Animation.TYPE_POSITION_3D)
	if height >= 0:
		var rest := skeleton.get_bone_rest(skeleton.find_bone("Hips")).origin
		for key in dash.track_get_key_count(height):
			var value: Vector3 = dash.track_get_key_value(height, key)
			var drop := minf(0.0, value.y - rest.y)
			dash.track_set_key_value(height, key, Vector3(value.x, rest.y + drop * DASH_CROUCH_SHARE + maxf(0.0, value.y - rest.y), value.z))
