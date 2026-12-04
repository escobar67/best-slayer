extends RefCounted
## Rendu « peint » façon League of Legends (décision de Juan David, 2026-11-13) : le détail vient des textures
## peintes ; éclairage doux qui enveloppe les formes (Lambert enveloppé), reflets discrets, léger liseré de lumière
## pour détacher la silhouette du décor. Ni aplats toon, ni contour noir : la coque de contour traversait les
## maillages générés et dessinait de grosses zones noires sur les héros. L'option `outline` est ignorée.
## Travaille sur les StandardMaterial3D existants : le code de jeu (flash, télégraphes) continue de fonctionner.

## Métadonnée d'un matériau : énergie d'émission au repos de sa texture de détails lumineux.
const GLOW_META := &"toon_glow"
## Réglages du rendu peint (peu de reflets : la lumière est déjà peinte dans les textures)
const ROUGHNESS_MIN := 0.75
const METALLIC_MAX := 0.15
const SPECULAR := 0.3
const RIM := 0.3
const RIM_TINT := 0.5
## Reflet spéculaire des matériaux à cartes PBR (0,5 = valeur physique par défaut de Godot).
const PBR_SPECULAR := 0.5


## Vrai si le matériau porte des cartes de rugosité ou de métal cuites (audit visuel 2026-12-03, lot 7).
static func is_pbr(mat: BaseMaterial3D) -> bool:
	return mat.roughness_texture != null or mat.metallic_texture != null


## Stylise un matériau (modifié sur place). Renvoie le matériau.
static func stylize_material(mat: BaseMaterial3D, opts: Dictionary = {}) -> BaseMaterial3D:
	mat.diffuse_mode = BaseMaterial3D.DIFFUSE_LAMBERT_WRAP
	mat.specular_mode = BaseMaterial3D.SPECULAR_SCHLICK_GGX
	if is_pbr(mat):
		# Cartes rugosité/métal cuites (boss, accessoires : tools/blender/pbr_bake.py) : elles portent la matière,
		# texel par texel ; les plafonds du rendu peint les écraseraient en un reflet uniforme « plastique »
		mat.roughness = 1.0
		mat.metallic = 1.0
		mat.metallic_specular = PBR_SPECULAR
	else:
		mat.roughness = maxf(mat.roughness, ROUGHNESS_MIN)
		mat.metallic = minf(mat.metallic, METALLIC_MAX)
		mat.metallic_specular = minf(mat.metallic_specular, SPECULAR)
	mat.rim_enabled = true
	mat.rim = float(opts.get("rim", RIM))
	mat.rim_tint = float(opts.get("rim_tint", RIM_TINT))
	var bright := float(opts.get("brightness", 1.0))
	if bright != 1.0:
		var c := mat.albedo_color
		mat.albedo_color = Color(c.r * bright, c.g * bright, c.b * bright, c.a)
	# Plus de contour : on retire aussi une éventuelle passe héritée d'un ancien matériau
	mat.next_pass = null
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
