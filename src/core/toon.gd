extends RefCounted
## Rendu « peint » des personnages (bible artistique §1, §5) : diffusion et reflets en aplats (toon),
## lumière de bord pour détacher la silhouette du décor, contour sombre en passe suivante.
## Travaille sur les StandardMaterial3D existants : le code de jeu (flash, télégraphes) continue de fonctionner.

const OUTLINE := preload("res://assets/shaders/outline.gdshader")
## Métadonnée d'un matériau : énergie d'émission au repos de sa texture de détails lumineux.
const GLOW_META := &"toon_glow"


## Stylise un matériau (modifié sur place). Renvoie le matériau.
static func stylize_material(mat: BaseMaterial3D, opts: Dictionary = {}) -> BaseMaterial3D:
	mat.diffuse_mode = BaseMaterial3D.DIFFUSE_TOON
	mat.specular_mode = BaseMaterial3D.SPECULAR_TOON
	mat.roughness = maxf(mat.roughness, 0.55)
	mat.metallic = minf(mat.metallic, 0.4)
	mat.rim_enabled = true
	mat.rim = float(opts.get("rim", 0.55))
	mat.rim_tint = float(opts.get("rim_tint", 0.35))
	var bright := float(opts.get("brightness", 1.0))
	if bright != 1.0:
		var c := mat.albedo_color
		mat.albedo_color = Color(c.r * bright, c.g * bright, c.b * bright, c.a)
	var width := float(opts.get("outline", 0.015))
	if width > 0.0:
		var o := ShaderMaterial.new()
		o.shader = OUTLINE
		o.set_shader_parameter("width", width)
		o.set_shader_parameter("color", opts.get("outline_color", Color(0.04, 0.03, 0.05)))
		mat.next_pass = o
	return mat


## Stylise tous les maillages sous `root` (matériaux dupliqués : propres à cette instance).
## Options : outline, rim, rim_tint, brightness, et glow (multiplicateur de l'éclat des textures d'émission).
## Renvoie les matériaux, pour les effets (flash de dégâts).
static func stylize(root: Node, opts: Dictionary = {}) -> Array[BaseMaterial3D]:
	var out: Array[BaseMaterial3D] = []
	for mi in _meshes(root):
		var count := mi.mesh.get_surface_count() if mi.mesh else 0
		for i in count:
			var m: Material = mi.get_surface_override_material(i)
			if m == null:
				m = mi.mesh.surface_get_material(i)
			if not (m is BaseMaterial3D):
				continue
			var mat := (m as BaseMaterial3D).duplicate() as BaseMaterial3D
			# Détails lumineux peints dans une texture d'émission (fissures, gemmes des modèles de héros) : la matière
			# garde contour, teinte et flash de dégâts ; la texture reste allumée au niveau `glow`
			var painted_glow := mat.emission_enabled and mat.emission_texture != null
			# Les surfaces lumineuses (fissures d'énergie) gardent leur éclat, sans contour
			var emissive := mat.emission_enabled and not painted_glow and mat.emission.get_luminance() > 0.2
			stylize_material(mat, opts if not emissive else _merge(opts, {"outline": 0.0, "brightness": 1.0}))
			mi.set_surface_override_material(i, mat)
			if painted_glow:
				mat.emission_operator = BaseMaterial3D.EMISSION_OP_ADD
				mat.emission = Color.BLACK
				mat.emission_energy_multiplier *= float(opts.get("glow", 1.0))
				mat.set_meta(GLOW_META, mat.emission_energy_multiplier)
				out.append(mat)
			elif not emissive:
				# Émission activée dès maintenant, éteinte (audit 2026-11-13) : le premier flash de dégâts ne change
				# plus la variante du shader, donc plus de compilation au premier coup reçu
				if not mat.emission_enabled:
					mat.emission_enabled = true
					mat.emission = Color.BLACK
					mat.emission_energy_multiplier = 0.0
				out.append(mat)
	return out


## Flash coloré bref sur une liste de matériaux (dégâts reçus, soin…).
static func flash(host: Node, mats: Array, color: Color, duration := 0.25, energy := 2.5) -> void:
	for m: BaseMaterial3D in mats:
		# une matière à détails lumineux revient à son éclat de repos (texture seule), les autres s'éteignent
		var rest := float(m.get_meta(GLOW_META, 0.0))
		m.emission_enabled = true
		m.emission = color
		m.emission_energy_multiplier = maxf(energy, rest)
		var tween := host.create_tween()
		tween.tween_property(m, "emission_energy_multiplier", rest, duration)
		if rest > 0.0:
			tween.parallel().tween_property(m, "emission", Color.BLACK, duration)


## Options de `stylize` d'un héros : `defaults` du code, remplacés clé par clé par le bloc `look` de ses données
## (les clés commençant par « _ », comme `_doc`, sont des notes et sont ignorées).
## Exemple : `look_options({"outline": 0.009}, {"brightness": 1.35, "glow": 1.7})`.
static func look_options(defaults: Dictionary, look: Dictionary) -> Dictionary:
	var out := defaults.duplicate()
	for key: String in look:
		if not key.begins_with("_"):
			out[key] = look[key]
	return out


static func _merge(a: Dictionary, b: Dictionary) -> Dictionary:
	var c := a.duplicate()
	c.merge(b, true)
	return c


static func _meshes(root: Node) -> Array[MeshInstance3D]:
	var out: Array[MeshInstance3D] = []
	if root is MeshInstance3D:
		out.append(root)
	for c in root.get_children():
		out.append_array(_meshes(c))
	return out
