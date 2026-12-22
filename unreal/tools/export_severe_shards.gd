extends SceneTree
## Exporte les croissants de Sévère **tels qu'en jeu** vers un GLB pour Unreal.
##
## En jeu, le croissant du modèle (`wpn_croissant_severe.glb`, nœud `Croissant`) est caché
## (`severe_crescents.gd > setup`) et ses deux maillages `Fragment*` sont remplacés par des éclats d'obsidienne
## procéduraux (`hero_hit_present.gd > attach_weapon_auras` → `obsidian_shard.gd > build(i, crescent_shape)`).
## Ce script construit ces deux éclats (variantes 0 et 1, `heroes/severe.json > crescent_shape`) à l'échelle 1 :
## l'échelle de jeu (`orbit.size_first`, `size_extra`) est appliquée par le code, jamais dans l'asset.
## Deux matériaux par éclat : pierre (verre noir) et fissure de magma (lueur).
##
## Usage (racine du dépôt) :
##   godot --headless --path . -s unreal/tools/export_severe_shards.gd -- <sortie.glb>

const HERO_JSON := "res://assets/data/heroes/severe.json"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() < 1:
		push_error("usage : -- <sortie.glb>")
		quit(1)
		return
	var out_path := args[0]
	var shard_script := load("res://src/vfx/obsidian_shard.gd")
	var hero: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(HERO_JSON))
	var shape: Dictionary = hero.get("crescent_shape", {})
	var root := Node3D.new()
	root.name = "Eclats"
	for i in 2:
		var piece := MeshInstance3D.new()
		piece.name = "Fragment" if i == 0 else "Fragment2"
		piece.mesh = shard_script.call("build", i, shape)
		# Noms uniques dans tout le glTF : maillage eclat_<i>, matériaux pierre_<i> / fissure_<i>
		piece.mesh.resource_name = "eclat_%d" % i
		for surface in piece.mesh.get_surface_count():
			var material := piece.mesh.surface_get_material(surface) as BaseMaterial3D
			if material != null:
				material.resource_name = ("pierre_%d" if surface == 0 else "fissure_%d") % i
				# L'exporteur glTF de Godot 4.7 écrit emissiveFactor = linear_to_srgb(emission) au lieu de la valeur
				# linéaire (srgb_to_linear) : on compense pour que le GLB porte la vraie couleur de la braise.
				material.emission = material.emission.srgb_to_linear().srgb_to_linear()
		root.add_child(piece)
	var doc := GLTFDocument.new()
	var state := GLTFState.new()
	var err := doc.append_from_scene(root, state)
	if err == OK:
		err = doc.write_to_filesystem(state, out_path)
	root.free()
	if err != OK:
		push_error("export en échec : %d" % err)
		quit(1)
		return
	print("éclats de Sévère exportés : %s (2 éclats, crescent_shape)" % out_path)
	quit(0)
