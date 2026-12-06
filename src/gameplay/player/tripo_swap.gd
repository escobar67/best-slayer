extends RefCounted
## ESSAI (branche de test, 2026-12-06) : le Fantassin prend le nouveau modèle Tripo.
##
## `replace_model` (méthode en service) : la scène `chr_fantassin_tripo.tscn` remplace l'ancien modèle ; elle porte
## ses propres clips, cuits sur le squelette Tripo par `tools/art/cuire_animations_tripo.gd` (HeroAnimator choisit les
## bibliothèques Tripo d'après la méta `rig`). `install` (première méthode, gardée pour comparaison) : l'ancien
## modèle caché joue les clips et un `PoseMirror` recopie sa pose à chaque image.
##
## Désactiver : `ENABLED := false`.

const ENABLED := true
const MODEL_PATH := "res://assets/models/characters/chr_fantassin_tripo.glb"
## Pièces de l'ancien modèle gardées visibles (absentes du nouveau).
const KEEP_VISIBLE := ["Epee", "Lames"]


const SCENE_PATH := "res://assets/models/characters/chr_fantassin_tripo.tscn"


## Scène du Fantassin pour les menus et le hub (2026-12-06) : la scène Tripo, ou `fallback` (ancien modèle) si
## l'essai est coupé. Exemple : `TripoSwap.scene(preload("res://assets/models/characters/chr_fantassin_anim.glb"))`.
static func scene(fallback: PackedScene) -> PackedScene:
	if not ENABLED or not ResourceLoader.exists(SCENE_PATH):
		return fallback
	return load(SCENE_PATH) as PackedScene


## Remplace le modèle du Fantassin `old_model` par la scène Tripo (`chr_fantassin_tripo.tscn` : clips cuits sur son
## propre squelette, plus d'ancien modèle caché). Renvoie le nouveau modèle, ou `old_model` si l'essai est coupé.
static func replace_model(old_model: Node3D) -> Node3D:
	if not ENABLED or old_model == null or not ResourceLoader.exists(SCENE_PATH):
		return old_model
	var tripo := (load(SCENE_PATH) as PackedScene).instantiate() as Node3D
	var parent := old_model.get_parent()
	var index := old_model.get_index()
	tripo.transform = old_model.transform
	parent.remove_child(old_model)
	old_model.free()
	tripo.name = "Model"
	parent.add_child(tripo)
	parent.move_child(tripo, index)
	return tripo


## Ancienne méthode (recopie de pose, gardée pour comparaison) : installe le nouveau corps à côté de `old_model`. Renvoie le modèle ajouté (null si désactivé ou introuvable).
static func install(old_model: Node3D) -> Node3D:
	if not ENABLED or old_model == null or not ResourceLoader.exists(MODEL_PATH):
		return null
	var old_sk := old_model.find_child("Skeleton3D", true, false) as Skeleton3D
	if old_sk == null:
		return null
	var tripo := (load(MODEL_PATH) as PackedScene).instantiate() as Node3D
	tripo.name = "ModeleTripo"
	old_model.get_parent().add_child(tripo)
	tripo.transform = old_model.transform
	var new_sk := tripo.find_child("Skeleton3D", true, false) as Skeleton3D
	# Échelle : même hauteur de crâne au repos que l'ancien modèle (≈ ×1,71 mesuré)
	var top := "mixamorig_HeadTop_End"
	var old_h := (old_sk.global_transform * old_sk.get_bone_global_rest(old_sk.find_bone(top))).origin.y \
		- old_model.global_position.y
	var new_h := (new_sk.global_transform * new_sk.get_bone_global_rest(new_sk.find_bone(top))).origin.y \
		- tripo.global_position.y
	if new_h > 0.01:
		tripo.scale *= old_h / new_h
	for mi in old_model.find_children("*", "MeshInstance3D", true, false):
		if not (str(mi.name) in KEEP_VISIBLE):
			(mi as MeshInstance3D).visible = false
	var mirror := PoseMirror.new()
	mirror.name = "PoseMirror"
	mirror.source = old_sk
	new_sk.add_child(mirror)
	mirror.bind()
	return tripo


## Recopie à chaque image la pose du squelette `source` sur le squelette parent (`rig_retarget.gd`).
class PoseMirror extends SkeletonModifier3D:
	const RigRetarget := preload("res://src/gameplay/player/rig_retarget.gd")
	var source: Skeleton3D
	var _retarget: RefCounted

	func bind() -> void:
		if get_skeleton() != null and source != null:
			_retarget = RigRetarget.new(source, get_skeleton())

	func _process_modification_with_delta(_delta: float) -> void:
		if _retarget != null:
			_retarget.call("apply")
