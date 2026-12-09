extends SceneTree
## Épée du Fantassin générée par Tripo (2026-12-07) : maillage de jeu `wpn_epee_fantassin_tripo.res`, posé sous la
## main droite du modèle Tripo (`chr_fantassin_tripo.tscn > Epee`) à la place de l'épée de l'ancien modèle.
## Le GLB source a la pointe en y = 0 et le pommeau en y = 1 : on le retourne (rotation de 180° autour de Z, sans
## miroir), on le met à l'échelle `SCALE` et on centre la poignée sur celle de l'ancienne épée, pour garder la même
## prise (pose `Epee` du .tscn) : +Y vers la pointe, poing sur la fusée, comme le code l'attend (`player.gd > _fit_sword`,
## rallonge d'énergie lue sur l'AABB du maillage). Textures : `tools/art/epee_fantassin_tripo.py` d'abord.
## godot --headless --path . -s res://tools/art/epee_fantassin_tripo.gd
const SRC := "res://assets/models/weapons/source/wpn_epee_fantassin_tripo_raw.glb"
const OUT := "res://assets/models/weapons/wpn_epee_fantassin_tripo.res"
const TEX := "res://assets/models/weapons/wpn_epee_fantassin_tripo_%s.webp"
## Longueur finale 1,05 m, comme l'ancienne épée (pointe à la même place : la lame ne descend pas plus bas dans le sol
## sur le 3e coup) ; fusée ≈ 10 cm, garde 16,6 cm.
const SCALE := 1.05
## Fusée du GLB source (entre la garde et le pommeau), mesurée : y 0,870 à 0,965, x centré à 0,002.
const SRC_GRIP := Vector3(0.002, 0.9175, 0.0)
## Milieu de la fusée de l'ancienne épée (`chr_fantassin_tripo_epee.res`, y −0,082 à 0,040) : la main y reste.
const GRIP_AT := Vector3(0.0, -0.021, 0.0)


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var scene := (load(SRC) as PackedScene).instantiate()
	var src := scene.find_children("*", "MeshInstance3D", true, false)[0] as MeshInstance3D
	var flip := Basis(Vector3.BACK, PI)
	var arrays := src.mesh.surface_get_arrays(0)
	var verts := arrays[Mesh.ARRAY_VERTEX] as PackedVector3Array
	var normals := arrays[Mesh.ARRAY_NORMAL] as PackedVector3Array
	for i in verts.size():
		verts[i] = flip * (verts[i] - SRC_GRIP) * SCALE + GRIP_AT
		normals[i] = (flip * normals[i]).normalized()
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_NORMAL] = normals
	arrays[Mesh.ARRAY_TANGENT] = null
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	var st := SurfaceTool.new()
	st.create_from(mesh, 0)
	st.generate_tangents()
	mesh = st.commit()
	var mat := StandardMaterial3D.new()
	mat.resource_name = "EPEE_TRIPO"
	mat.albedo_texture = load(TEX % "albedo")
	mat.roughness_texture = load(TEX % "orm")
	mat.roughness_texture_channel = BaseMaterial3D.TEXTURE_CHANNEL_GREEN
	mat.metallic_texture = load(TEX % "orm")
	mat.metallic_texture_channel = BaseMaterial3D.TEXTURE_CHANNEL_BLUE
	mat.metallic = 1.0
	mat.roughness = 1.0
	mat.emission_enabled = true
	mat.emission = Color.WHITE
	mat.emission_texture = load(TEX % "emission")
	mat.emission_operator = BaseMaterial3D.EMISSION_OP_MULTIPLY   # ADD (défaut) ajouterait le blanc partout
	mat.emission_energy_multiplier = 3.0
	mat.texture_filter = BaseMaterial3D.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC
	mesh.surface_set_material(0, mat)
	mesh.resource_name = "EpeeTripo"
	print("épée ", OUT, " err ", ResourceSaver.save(mesh, OUT), " aabb ", mesh.get_aabb(), " sommets ", verts.size())
	scene.free()
	quit()
