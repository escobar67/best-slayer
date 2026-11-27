## Test v21 (script v20 + matière et texture de chaque surface) : charge le GLB temporaire hors import (GLTFDocument) et liste les nœuds, os et triangles. Lancer depuis un dossier
## contenant le GLB et un project.godot minimal : godot --headless --path <dossier> -s v17_godot_test.gd
extends SceneTree
func _walk(n: Node, d: int, out: Array) -> void:
	var s := "  ".repeat(d) + n.name + " (" + n.get_class() + ")"
	if n is MeshInstance3D:
		var m := (n as MeshInstance3D).mesh
		var tri := 0
		for i in m.get_surface_count():
			var a := m.surface_get_arrays(i)
			tri += (a[Mesh.ARRAY_INDEX] as PackedInt32Array).size() / 3
		s += " surfaces=%d tris=%d skin=%s" % [m.get_surface_count(), tri, str((n as MeshInstance3D).skin != null)]
		for i in m.get_surface_count():
			var mat := m.surface_get_material(i)
			var tex := "aucune"
			if mat is BaseMaterial3D and (mat as BaseMaterial3D).albedo_texture != null:
				tex = "%dx%d" % [(mat as BaseMaterial3D).albedo_texture.get_width(), (mat as BaseMaterial3D).albedo_texture.get_height()]
			s += " | surf%d=%s albedo_tex=%s" % [i, (mat.resource_name if mat else "null"), tex]
	if n is BoneAttachment3D:
		s += " bone=" + (n as BoneAttachment3D).bone_name
	if n is Skeleton3D:
		var sk := n as Skeleton3D
		var cape := 0
		for i in sk.get_bone_count():
			if sk.get_bone_name(i).begins_with("cape") or sk.get_bone_name(i) == "epauliere": cape += 1
		s += " bones=%d cape+epauliere=%d" % [sk.get_bone_count(), cape]
	out.append(s)
	for c in n.get_children(): _walk(c, d + 1, out)
func _initialize() -> void:
	var doc := GLTFDocument.new(); var st := GLTFState.new()
	var err := doc.append_from_file(ProjectSettings.globalize_path("res://chr_fantassin_v21_test.glb"), st)
	print("GLTF err=", err, " images=", st.get_images().size(), " materials=", st.get_materials().size())
	var sc := doc.generate_scene(st)
	var out := []; _walk(sc, 0, out)
	for l in out: print(l)
	quit(0 if err == OK and sc != null else 1)
