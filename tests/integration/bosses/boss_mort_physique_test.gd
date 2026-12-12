extends GdUnitTestSuite
## Couvre : retour de Juan David du 2026-12-12 (« il touche pas le sol [...] je veux qu'il s'écrase comme un torchon
## par terre [...] ça ressemble à une statue qui tombe », Crapaud puis Contremaître « il flotte »). La fin du clip
## `death` est cuite par une vraie simulation physique (tools/blender/mort_physique.py) : le corps lui-même (ventre du
## Crapaud, dos du Recycleur, buste du Contremaître), pas seulement un pied, doit reposer au sol à la fin du clip.
## Avant, le Crapaud restait porté par ses pattes, ventre à ~0,7 m du sol (échelle du jeu).

## Os du corps qui doit toucher le sol à la fin du clip `death`, par boss (noms du squelette Godot).
const BODY := {"mere_crachat": ["pelvis", "spine"], "grand_recycleur": ["chest"],
	"contremaitre": ["mixamorig_Hips", "mixamorig_Spine", "mixamorig_Spine1", "mixamorig_Spine2", "mixamorig_LeftShoulder",
		"mixamorig_RightShoulder", "mixamorig_Neck", "mixamorig_Head"]}
## Hauteur maximale (m, échelle du jeu) du bas du corps à la fin du clip : il est posé. Mesuré avant/après le
## 2026-12-12 (0,5e centile) : anciens clips 0,41 / 0,21 / 0,46 m (Crapaud, Recycleur, Contremaître), nouveaux
## 0,11 / 0,04 / 0,20 m (le Contremaître couché sur le flanc garde l'épaisseur de son buste).
const TOUCH_M := 0.25
const VERTEX_STEP := 3
## Part des sommets du corps ignorés par le bas (quelques poids de peau qui débordent encore sur les pattes).
const LOW_SHARE := 0.005


func _model_cfg(boss: String) -> Dictionary:
	var data: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/bosses.json"))
	var bosses: Dictionary = data.get("bosses", data)
	return bosses[boss]["model"]


## Hauteurs (y monde) des sommets dont l'os dominant est dans `wanted`.
func _heights_of(mi: MeshInstance3D, wanted: Array) -> Array[float]:
	var out: Array[float] = []
	var skel := mi.get_node_or_null(mi.skeleton) as Skeleton3D
	var skin := mi.skin
	for s in mi.mesh.get_surface_count():
		var arr := mi.mesh.surface_get_arrays(s)
		var verts: PackedVector3Array = arr[Mesh.ARRAY_VERTEX]
		var bones: PackedInt32Array = arr[Mesh.ARRAY_BONES]
		var weights: PackedFloat32Array = arr[Mesh.ARRAY_WEIGHTS]
		var per := bones.size() / verts.size()
		var mats: Array[Transform3D] = []
		var names: Array[String] = []
		for bi in skin.get_bind_count():
			var bone := skin.get_bind_bone(bi)
			if bone < 0:
				bone = skel.find_bone(skin.get_bind_name(bi))
			mats.append(skel.global_transform * skel.get_bone_global_pose(bone) * skin.get_bind_pose(bi))
			names.append(skel.get_bone_name(bone))
		for i in range(0, verts.size(), VERTEX_STEP):
			var best := 0
			for j in per:
				if weights[i * per + j] > weights[i * per + best]:
					best = j
			if not wanted.has(names[bones[i * per + best]]):
				continue
			var p := Vector3.ZERO
			for j in per:
				var w := weights[i * per + j]
				if w > 0.0:
					p += (mats[bones[i * per + j]] * verts[i]) * w
			out.append(p.y)
	return out


func test_fin_de_mort_le_corps_repose_au_sol() -> void:
	var floating: Array[String] = []
	for boss: String in BODY:
		var cfg := _model_cfg(boss)
		var model := (load(str(cfg["scene"])) as PackedScene).instantiate() as Node3D
		var holder := auto_free(Node3D.new()) as Node3D
		add_child(holder)
		holder.add_child(model)
		model.rotation.y = PI
		model.scale = Vector3.ONE * float(cfg.get("scale", 2.0))
		model.position.y = float(cfg.get("offset_y", 0.0))
		var player := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
		player.play("death")
		player.seek(player.get_animation("death").length, true)
		var heights: Array[float] = []
		for mi: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
			heights.append_array(_heights_of(mi, BODY[boss]))
		heights.sort()
		# 0,5e centile, pas le minimum : les poids de peau automatiques rattachent quelques orteils au bassin
		var low := heights[int(heights.size() * LOW_SHARE)]
		print("MORT_PHYSIQUE %s %.3f" % [boss, low])
		if low > TOUCH_M or low < -TOUCH_M:
			floating.append("%s : corps à %.2f m du sol" % [boss, low])
	assert_array(floating).override_failure_message("Corps qui ne reposent pas au sol : %s" % [floating]).is_empty()
