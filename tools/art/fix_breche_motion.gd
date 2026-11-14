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
## Walk_Carry_Loop et Hit_Chest, sans effet visible (la bascule vient du bassin) ; à reprendre.
const CHEST_SHARE := {}


func _initialize() -> void:
	call_deferred("_fix")


func _fix() -> void:
	var library := load(MOTION) as AnimationLibrary
	if library.has_meta("cou_corrige"):
		print("Brèche : clips déjà corrigés")
		quit(0)
		return
	library.set_meta("cou_corrige", true)
	var model := (load(RIG) as PackedScene).instantiate() as Node3D
	root.add_child(model)
	var skeleton := model.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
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
