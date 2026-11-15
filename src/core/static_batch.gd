extends RefCounted
## Regroupement du décor statique (audit du 2026-11-13). Godot ne regroupe pas tout seul les maillages 3D : chaque
## MeshInstance3D coûte au moins un appel de dessin (plus un par cascade d'ombre du soleil). Le décor procédural de
## l'arène en créait plus de 1 100, soit à lui seul le budget de 2 000 appels de l'ADR-0012.
## `merge` fusionne les MeshInstance3D sans script ni enfant d'un sous-arbre en un maillage par matériau, pour chaque
## enfant direct de `root` (un côté de l'arène reste un bloc à part : le moteur peut encore l'écarter hors champ).
## Les lumières, particules et nœuds scriptés ne sont pas touchés. À appeler une fois, après la construction.

## Fusionne et renvoie le nombre de MeshInstance3D remplacées.
static func merge(root: Node3D) -> int:
	var groups := {}
	var order: Array = []
	for mi: MeshInstance3D in _plain_meshes(root):
		var block := _block_of(root, mi)
		var xform := _relative_transform(block, mi)
		var material: Material = mi.material_override if mi.material_override else mi.get_active_material(0)
		var key := [block.get_instance_id(), material.get_instance_id() if material else 0,
			_format(mi.mesh), mi.cast_shadow]
		if not groups.has(key):
			groups[key] = {"block": block, "material": material, "shadow": mi.cast_shadow, "parts": []}
			order.append(key)
		(groups[key]["parts"] as Array).append([mi, xform])
	var replaced := 0
	for key in order:
		var group: Dictionary = groups[key]
		var parts: Array = group["parts"]
		if parts.size() < 2:
			continue
		var st := SurfaceTool.new()
		for part: Array in parts:
			st.append_from(_unindexed((part[0] as MeshInstance3D).mesh), 0, part[1])
		var merged := MeshInstance3D.new()
		merged.name = "Lot%d" % order.find(key)
		merged.mesh = st.commit()
		merged.material_override = group["material"]
		merged.cast_shadow = group["shadow"]
		(group["block"] as Node3D).add_child(merged)
		for part: Array in parts:
			var mi := part[0] as MeshInstance3D
			mi.get_parent().remove_child(mi)
			mi.free()
			replaced += 1
	return replaced


## Copie sans index d'un maillage indexé (BoxMesh, CylinderMesh…). Les maillages faits au SurfaceTool (arcs,
## balustres, draperies, îles) n'ont pas d'index ; or `SurfaceTool.append_from` perd les triangles sans index dès
## qu'un maillage indexé passe dans le même lot (audit 2026-11-15 : arcs, balustres et îles de la Cour invisibles).
## Tout passer sans index garde chaque triangle ; le nombre d'appels de dessin ne change pas.
static func _unindexed(mesh: Mesh) -> Mesh:
	if mesh.surface_get_arrays(0)[Mesh.ARRAY_INDEX] == null:
		return mesh
	var tool := SurfaceTool.new()
	tool.create_from(mesh, 0)
	tool.deindex()
	return tool.commit()


## Formats pris en compte pour décider si deux surfaces peuvent partager un maillage.
const _FORMAT_MASK := Mesh.ARRAY_FORMAT_VERTEX | Mesh.ARRAY_FORMAT_NORMAL | Mesh.ARRAY_FORMAT_TANGENT \
	| Mesh.ARRAY_FORMAT_COLOR | Mesh.ARRAY_FORMAT_TEX_UV | Mesh.ARRAY_FORMAT_TEX_UV2


## Composantes présentes dans la surface 0 (sommets, normales, tangentes, couleurs, UV) : deux surfaces ne partagent
## un maillage que si elles ont les mêmes.
static func _format(mesh: Mesh) -> int:
	if mesh is ArrayMesh:
		return (mesh as ArrayMesh).surface_get_format(0) & _FORMAT_MASK
	var arrays := mesh.surface_get_arrays(0)
	var bits := 0
	for index in [Mesh.ARRAY_VERTEX, Mesh.ARRAY_NORMAL, Mesh.ARRAY_TANGENT, Mesh.ARRAY_COLOR, Mesh.ARRAY_TEX_UV,
			Mesh.ARRAY_TEX_UV2]:
		if arrays[index] != null:
			bits |= 1 << index
	return bits


## MeshInstance3D « simples » : visibles, sans script, sans enfant, sans peau, avec un maillage d'une seule surface.
static func _plain_meshes(root: Node3D) -> Array[MeshInstance3D]:
	var out: Array[MeshInstance3D] = []
	for node in root.find_children("*", "MeshInstance3D", true, false):
		var mi := node as MeshInstance3D
		if mi.mesh == null or mi.get_script() != null or mi.get_child_count() > 0 or not mi.visible:
			continue
		if mi.skin != null or mi.mesh.get_surface_count() != 1:
			continue
		out.append(mi)
	return out


## Bloc de regroupement : l'enfant direct de `root` qui contient `node` (ou `root` lui-même).
static func _block_of(root: Node3D, node: Node) -> Node3D:
	var current := node
	while current.get_parent() != root and current.get_parent() != null:
		current = current.get_parent()
	return current as Node3D if current != node and current is Node3D else root


## Transformée de `node` dans le repère de `ancestor`, sans passer par l'arbre de scène (le décor peut ne pas y être).
static func _relative_transform(ancestor: Node, node: Node3D) -> Transform3D:
	var xform := Transform3D.IDENTITY
	var current: Node = node
	while current != null and current != ancestor:
		if current is Node3D:
			xform = (current as Node3D).transform * xform
		current = current.get_parent()
	return xform
