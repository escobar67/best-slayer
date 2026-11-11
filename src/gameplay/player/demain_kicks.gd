extends RefCounted
## Poses de Demain-9 pour les pivots de la maquette. Le contact se trouve à 38 % du clip.

const TIMES := [0.0, 0.20, 0.38, 0.57, 1.0]
# Hauteur du bassin, flexion et lacet du torse, hanche/genou du pied de frappe, lacet de la frappe.
const POSES := {
	"jab": [[0, 8, 0, 12, -15, 0], [-.08, 12, -17, 73, -99, -12],
		[.01, -14, 22, 84, -7, 8], [.01, -9, 15, 52, -69, 5], [0, 8, 0, 5, -7, 0]],
	"hook": [[0, 6, 0, 8, -16, 0], [-.09, 5, 45, 60, -105, 55],
		[.04, -13, -37, 87, -12, -12], [.03, -8, -65, 70, -47, -67], [0, 8, 0, 5, -7, 0]],
	"heel": [[0, 6, 0, 0, -9, 0], [-.12, 16, 52, 69, -99, 64],
		[.16, -20, -90, 104, -9, -18], [.10, -5, -150, 55, -65, -93], [0, 8, 0, 4, -9, 0]],
	"skate": [[-.12, 29, 0, 36, -64, 0], [-.13, 21, -16, 80, -112, -10],
		[.05, -23, 12, 86, -3, 0], [.01, -7, 18, 76, -23, 12], [0, 17, 0, 5, -14, 0]],
	"drop": [[.04, 13, 0, 56, -91, 0], [.08, -5, -20, 72, -94, -14],
		[0, 18, 13, -8, -7, 8], [-.17, 29, 8, 45, -79, 5], [0, 9, 0, 7, -14, 0]],
}

static var _library: AnimationLibrary


static func library() -> AnimationLibrary:
	if _library == null:
		_library = AnimationLibrary.new()
		for id: String in POSES:
			_library.add_animation(id, _clip(POSES[id], id == "hook"))
	return _library


static func _clip(poses: Array, left: bool) -> Animation:
	var clip := Animation.new()
	clip.length = 1.0
	var height := clip.add_track(Animation.TYPE_POSITION_3D)
	clip.track_set_path(height, ^"Motion")
	var striker := "Motion/Leg" + ("L" if left else "R")
	var support := "Motion/Leg" + ("R" if left else "L")
	var paths := ["Motion/Torso", "Motion/Torso/Head",
		"Motion/Torso/ArmL", "Motion/Torso/ArmL/Joint", "Motion/Torso/ArmR", "Motion/Torso/ArmR/Joint",
		striker, striker + "/Joint", striker + "/Joint/Ankle", support, support + "/Joint", support + "/Joint/Ankle"]
	for path: String in paths:
		var track := clip.add_track(Animation.TYPE_ROTATION_3D)
		clip.track_set_path(track, NodePath(path))
	for i in TIMES.size():
		var p: Array = poses[i]
		var turn := float(p[2])
		var angles := [Vector3(p[1], turn, -turn * 0.14), Vector3(-p[1] * 0.35, -turn * 0.37, 0),
			Vector3(15, 0, -24 - turn * 0.22), Vector3(26, 0, 0),
			Vector3(-12, 0, 24 - turn * 0.20), Vector3(39, 0, 0),
			Vector3(p[3], p[5], 0), Vector3(p[4], 0, 0), Vector3(-18 if i == 2 else 5, 0, 0),
			Vector3(10 if i != 3 else 19, turn * 0.3, 5), Vector3(-16, 0, 0), Vector3(6, 0, 0)]
		clip.position_track_insert_key(height, TIMES[i], Vector3(0, p[0], 0))
		for j in angles.size():
			clip.rotation_track_insert_key(j + 1, TIMES[i], Quaternion.from_euler(angles[j] * (PI / 180.0)))
	return clip
