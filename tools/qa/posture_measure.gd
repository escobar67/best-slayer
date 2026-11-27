extends RefCounted
## Mesures d'un clip de repos du Fantassin, repère du MODÈLE (Y en haut), en cm et en degrés (2026-11-27).
## Partagé par `tools/qa/mesure_posture_fantassin.gd` et `tests/unit/player/fantassin_posture_test.gd`.
## Observations seulement : le test décide des seuils.

const BLADE_STEPS := 12
## Rayon approximatif des jambes et du torse pour la distance lame / corps (m)
const LEG_RADIUS := 0.085
const BODY_RADIUS := 0.16


static func _p(sk: Skeleton3D, name: String) -> Vector3:
	return sk.global_transform * sk.get_bone_global_pose(sk.find_bone(name)).origin


static func _rest(sk: Skeleton3D, name: String) -> Vector3:
	return sk.global_transform * sk.get_bone_global_rest(sk.find_bone(name)).origin


## Points de la lame (garde → pointe), repère du modèle, d'après la boîte du maillage `Epee` le long de +Y.
static func blade_points(model: Node3D) -> PackedVector3Array:
	var sk := model.find_child("Skeleton3D", true, false) as Skeleton3D
	var sword := model.find_child("Epee", true, false) as MeshInstance3D
	var box := sword.mesh.get_aabb()
	var hand := sk.global_transform * sk.get_bone_global_pose(sk.find_bone("mixamorig_RightHand"))
	var t := hand * sword.transform
	var out := PackedVector3Array()
	var guard := 0.12   # bas de la lame (au-dessus de la garde), m sur +Y
	for i in BLADE_STEPS + 1:
		var y := lerpf(guard, box.end.y, float(i) / BLADE_STEPS)
		out.append(t * Vector3(0, y, 0))
	return out


static func _seg_dist(p: Vector3, a: Vector3, b: Vector3) -> float:
	var ab := b - a
	var t := clampf((p - a).dot(ab) / maxf(ab.length_squared(), 1e-6), 0.0, 1.0)
	return p.distance_to(a + ab * t)


## Sol : y = 0 du modèle (le jeu pose la racine du modèle au sol).
static func measure(model: Node3D, player: AnimationPlayer, clip: String, samples := 90) -> Dictionary:
	var sk := model.find_child("Skeleton3D", true, false) as Skeleton3D
	var anim := player.get_animation(clip)
	player.play(clip)
	player.speed_scale = 0.0
	var right := _rest(sk, "mixamorig_RightArm") - _rest(sk, "mixamorig_LeftArm")
	right.y = 0.0
	right = right.normalized()
	var up := Vector3.UP
	var fwd := up.cross(right).normalized()
	if (_rest(sk, "mixamorig_LeftToeBase") - _rest(sk, "mixamorig_LeftFoot")).dot(fwd) < 0.0:
		fwd = -fwd
	var hips: Array[Vector3] = []
	var head: Array[Vector3] = []
	var feet := {"mixamorig_LeftFoot": [], "mixamorig_RightFoot": []}
	var sh_roll: Array[float] = []
	var pv_roll: Array[float] = []
	var yaw: Array[float] = []
	var lean: Array[float] = []
	var arm_l: Array[float] = []
	var tip_min := INF
	var blade_body := INF
	var worst := ""
	var tip_at := 0.0
	var ground := INF
	var first := {}
	var last := {}
	for i in samples + 1:
		var time := anim.length * float(i) / samples
		player.seek(time, true)
		if i == 0:
			for b in sk.get_bone_count():
				first[b] = sk.get_bone_pose_rotation(b)
			first["hips"] = sk.get_bone_pose_position(0)
			ground = 0.0   # semelles du Fantassin v22 sur y = 0 du modèle (os de l'orteil à 2,8 cm)
		if i == samples:
			for b in sk.get_bone_count():
				last[b] = sk.get_bone_pose_rotation(b)
			last["hips"] = sk.get_bone_pose_position(0)
		hips.append(_p(sk, "mixamorig_Hips"))
		head.append(_p(sk, "mixamorig_Head"))
		for f: String in feet:
			(feet[f] as Array).append(_p(sk, f))
		var sh := _p(sk, "mixamorig_RightArm") - _p(sk, "mixamorig_LeftArm")
		sh_roll.append(rad_to_deg(asin(clampf(sh.normalized().y, -1, 1))))
		var pv := _p(sk, "mixamorig_RightUpLeg") - _p(sk, "mixamorig_LeftUpLeg")
		pv_roll.append(rad_to_deg(asin(clampf(pv.normalized().y, -1, 1))))
		var shh := Vector3(sh.x, 0, sh.z).normalized()
		yaw.append(rad_to_deg(right.signed_angle_to(shh, up)))
		var spine := (_p(sk, "mixamorig_Neck") - _p(sk, "mixamorig_Hips")).normalized()
		lean.append(rad_to_deg(spine.angle_to(up)) * signf(spine.dot(fwd)))
		var ua := (_p(sk, "mixamorig_LeftForeArm") - _p(sk, "mixamorig_LeftArm")).normalized()
		arm_l.append(rad_to_deg(ua.angle_to(-up)))
		var pts := blade_points(model)
		if pts[pts.size() - 1].y < tip_min:
			tip_min = pts[pts.size() - 1].y
			tip_at = time
		var segs := [["mixamorig_LeftUpLeg", "mixamorig_LeftLeg", LEG_RADIUS], ["mixamorig_LeftLeg", "mixamorig_LeftFoot", LEG_RADIUS * 0.8],
			["mixamorig_RightUpLeg", "mixamorig_RightLeg", LEG_RADIUS], ["mixamorig_RightLeg", "mixamorig_RightFoot", LEG_RADIUS * 0.8],
			["mixamorig_Hips", "mixamorig_Spine2", BODY_RADIUS], ["mixamorig_Spine2", "mixamorig_Neck", BODY_RADIUS * 0.8],
			["mixamorig_Neck", "mixamorig_HeadTop_End", BODY_RADIUS * 0.7]]
		for k in range(2, pts.size()):   # le bas de lame, près du poing, peut frôler la cuisse sans la traverser
			for s: Array in segs:
				var d := _seg_dist(pts[k], _p(sk, s[0]), _p(sk, s[1])) - float(s[2])
				if d < blade_body:
					blade_body = d
					worst = "%.2f s %s" % [time, str(s[0]).trim_prefix("mixamorig_")]
	var loop_deg := 0.0
	for b in sk.get_bone_count():
		if first.has(b):
			loop_deg = maxf(loop_deg, rad_to_deg((first[b] as Quaternion).angle_to(last[b] as Quaternion)))
	var slide := 0.0
	var slide_h := 0.0
	for f: String in feet:
		slide = maxf(slide, _extent(feet[f]))
		var flat: Array = []
		for q: Vector3 in feet[f]:
			flat.append(Vector3(q.x, 0.0, q.z))
		slide_h = maxf(slide_h, _extent(flat))
	return {
		"length_s": snappedf(anim.length, 0.01),
		"hips_side_cm": snappedf(_range_along(hips, right) * 100.0, 0.1),
		"hips_fwd_cm": snappedf(_range_along(hips, fwd) * 100.0, 0.1),
		"hips_up_cm": snappedf(_range_along(hips, up) * 100.0, 0.1),
		"head_cm": snappedf(_extent(head) * 100.0, 0.1),
		"shoulder_roll_deg": snappedf(_span(sh_roll), 0.1),
		"pelvis_roll_deg": snappedf(_span(pv_roll), 0.1),
		"torso_yaw_deg": snappedf(_span(yaw), 0.1),
		"lean_mean_deg": snappedf(_mean(lean), 0.1),
		"left_arm_from_down_deg": snappedf(_mean(arm_l), 0.1),
		"feet_slide_cm": snappedf(slide * 100.0, 0.1),
		"feet_slide_h_cm": snappedf(slide_h * 100.0, 0.1),
		"loop_gap_deg": snappedf(loop_deg, 0.01),
		"loop_gap_hips_cm": snappedf(((first["hips"] as Vector3) - (last["hips"] as Vector3)).length() * 100.0, 0.01),
		"tip_above_ground_cm": snappedf((tip_min - ground) * 100.0, 0.1),
		"tip_lowest_at_s": snappedf(tip_at, 0.01),
		"blade_body_clear_cm": snappedf(blade_body * 100.0, 0.1),
		"blade_body_worst": worst,
	}


static func _range_along(pts: Array[Vector3], axis: Vector3) -> float:
	var lo := INF
	var hi := -INF
	for p in pts:
		lo = minf(lo, p.dot(axis))
		hi = maxf(hi, p.dot(axis))
	return hi - lo


static func _extent(pts: Array) -> float:
	var box := AABB(pts[0], Vector3.ZERO)
	for p: Vector3 in pts:
		box = box.expand(p)
	return box.size.length()


static func _span(v: Array[float]) -> float:
	return v.max() - v.min()


static func _mean(v: Array[float]) -> float:
	var s := 0.0
	for x in v:
		s += x
	return s / maxf(v.size(), 1)
