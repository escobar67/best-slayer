extends SceneTree
## Captures de la Cape de fumée (P-Furtif, 2026-12-20) dans l'arène du Débordement, vues de la caméra de jeu du joueur :
## 1) adversaire à 9 m, visible ; 2) le même, furtif (silhouette à 30 %, ni losange ni barre) ; 3) furtif à 3 m
## (pleinement visible) ; 4) le joueur lui-même furtif (vu à 55 % par son écran).
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . \
##     --rendering-driver vulkan --audio-driver Dummy --resolution 1280x720 --fixed-fps 30 \
##     -s res://tools/qa/capture_cape_fumee.gd -- [dossier]
## Fichiers : <dossier>/cape-1-visible.png … cape-4-soi.png (défaut : production/qa/evidence/cape-fumee/)
## Vérifier d'abord `colorblind_mode` dans le settings.cfg de la VM (doit valoir « none »).

var _arena: Node
var _frames := 0
var _out := ""
var _t0 := -1
var _foe: Node3D
var _foe_at := 9.0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_out = args[0] if args.size() > 0 else "res://production/qa/evidence/cape-fumee/"
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_out))
	_arena = (load("res://src/levels/pvp/debordement_arena.tscn") as PackedScene).instantiate()
	_arena.set("pvp_clock_offset_s", 100.0)
	root.add_child(_arena)


func _shot(name: String) -> void:
	root.get_viewport().get_texture().get_image().save_png(ProjectSettings.globalize_path(_out.path_join(name)))
	print("capture ", name)


## Furtivité tenue pour la capture (la vraie dure 1 s) : décompte repoussé.
func _hold_stealth(h: Node, on: bool) -> void:
	var s: RefCounted = h.get("_stealth")
	s.set("end_tick", int(h.get("_sim_tick")) + 100000 if on else -1)


func _process(_d: float) -> bool:
	_frames += 1
	var ui := _arena.get_node_or_null("LevelUpUI")
	if ui is CanvasLayer:
		(ui as CanvasLayer).visible = false
	var p := _arena.get_node_or_null("Player") as Node3D
	var server := _arena.get_node_or_null("MatchServer")
	if p == null or server == null:
		return _frames > 3000
	if _t0 < 0:
		if _frames < 90:
			return false
		_t0 = _frames
		for e: Node in root.get_tree().get_nodes_in_group("enemy"):
			e.queue_free()
		for h: Variant in server.call("heroes"):
			var n := h as Node3D
			if n != p and str(n.get("pvp_team")) != str(p.get("pvp_team")) and _foe == null:
				_foe = n
			if n != p and n.has_node("BotDriver"):
				n.get_node("BotDriver").process_mode = Node.PROCESS_MODE_DISABLED
		print("adversaire : ", _foe.get("hero_id") if _foe != null else "aucun")
	if _foe != null:
		var cam := root.get_viewport().get_camera_3d()
		var fwd := -cam.global_basis.z if cam != null else Vector3.FORWARD
		fwd.y = 0.0
		fwd = fwd.normalized()
		_foe.global_position = p.global_position + fwd * _foe_at + fwd.cross(Vector3.UP) * 1.2
		_foe.velocity = Vector3.ZERO
	match _frames - _t0:
		40:
			_shot("cape-1-visible.png")
			_hold_stealth(_foe, true)
		60:
			_shot("cape-2-furtif-loin.png")
			_foe_at = 3.0
		80:
			_shot("cape-3-furtif-pres.png")
			_hold_stealth(_foe, false)
			_foe_at = 9.0
			_hold_stealth(p, true)
		100:
			_shot("cape-4-soi.png")
			return true
	return false
