extends RefCounted
## Rendu « peint » façon League of Legends (décision de Juan David, 2026-11-13) : le détail vient des textures
## peintes ; éclairage doux qui enveloppe les formes (Lambert enveloppé), reflets discrets, léger liseré de lumière
## pour détacher la silhouette du décor. Ni aplats toon, ni contour noir : la coque de contour traversait les
## maillages générés et dessinait de grosses zones noires sur les héros. L'option `outline` est ignorée.
## Travaille sur les StandardMaterial3D existants : le code de jeu (flash, télégraphes) continue de fonctionner.

## Métadonnée d'un matériau : énergie d'émission au repos de sa texture de détails lumineux.
const GLOW_META := &"toon_glow"
## Métadonnée d'un matériau : vrai si son métal et sa rugosité viennent des données (bloc `materials`), que
## l'appelant ne doit plus brider.
const PBR_META := &"toon_pbr"
## Réglages du rendu peint (peu de reflets : la lumière est déjà peinte dans les textures). Bridage par défaut,
## appliqué à toute matière qui n'a pas de valeur dans les données.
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
## Textures procédurales partagées (usure, détails chauds), une par réglage : jamais régénérées par ennemi.
static var _wear_cache := {}
static var _warm_cache := {}
## Textures d'albédo resaturées (`adjust_albedo`), une par texture source et par réglage : jamais refaites par instance.
static var _albedo_cache := {}


## Stylise un matériau (modifié sur place). Renvoie le matériau.
## Option `pbr` (audit 2026-12-04, point 44) : réglages de la matière lus dans les données (voir `material_settings`) —
## `metallic`, `roughness`, `specular` remplacent le bridage par défaut ; `wear` ajoute l'usure procédurale.
static func stylize_material(mat: BaseMaterial3D, opts: Dictionary = {}) -> BaseMaterial3D:
	var pbr: Dictionary = opts.get("pbr", {})
	mat.diffuse_mode = diffuse_mode(opts)
	mat.specular_mode = BaseMaterial3D.SPECULAR_SCHLICK_GGX
	# Cartes cuites seulement : une rugosité d'usure posée par `apply_wear` (méta PBR_META) n'en est pas une
	var baked := is_pbr(mat) and not mat.has_meta(PBR_META)
	if baked:
		# Cartes rugosité/métal cuites (boss, accessoires : tools/blender/pbr_bake.py) : elles portent la matière,
		# texel par texel ; les plafonds du rendu peint les écraseraient en un reflet uniforme « plastique ».
		# `roughness_scale` / `metallic_scale` (bloc `look` d'un héros, audit AAA constat 5) : multiplicateurs de ces
		# cartes, pour que des modèles générés à part partagent la même matière (1 = la carte telle quelle).
		mat.roughness = clampf(float(opts.get("roughness_scale", 1.0)), 0.0, 1.0)
		mat.metallic = clampf(float(opts.get("metallic_scale", 1.0)), 0.0, 1.0)
		# `specular` : reflet des matières non métalliques (0,5 = PBR standard) ; plus bas, un modèle à carte de
		# rugosité trop lisse cesse de refléter le ciel en voile blanc (Contremaître Tripo, 2026-12-12)
		mat.metallic_specular = clampf(float(opts.get("specular", PBR_SPECULAR)), 0.0, 1.0)
	else:
		if pbr.has("roughness"):
			mat.roughness = clampf(float(pbr["roughness"]), 0.0, 1.0)
		else:
			mat.roughness = maxf(mat.roughness, ROUGHNESS_MIN)
		if pbr.has("metallic"):
			mat.metallic = clampf(float(pbr["metallic"]), 0.0, 1.0)
		else:
			mat.metallic = minf(mat.metallic, METALLIC_MAX)
		if pbr.has("specular"):
			mat.metallic_specular = clampf(float(pbr["specular"]), 0.0, 1.0)
		else:
			mat.metallic_specular = minf(mat.metallic_specular, SPECULAR)
		if pbr.has("roughness") or pbr.has("metallic"):
			mat.set_meta(PBR_META, true)
	if not baked:
		apply_wear(mat, pbr.get("wear", {}) as Dictionary)
	mat.rim_enabled = true
	mat.rim = float(opts.get("rim", RIM))
	mat.rim_tint = float(opts.get("rim_tint", RIM_TINT))
	adjust_albedo(mat, float(opts.get("saturation", 1.0)))
	var albedo := albedo_factor(opts)
	if albedo != Color.WHITE:
		var c := mat.albedo_color
		mat.albedo_color = Color(c.r * albedo.r, c.g * albedo.g, c.b * albedo.b, c.a)
	# Plus de contour : on retire aussi une éventuelle passe héritée d'un ancien matériau
	mat.next_pass = null
	return mat


## Modèle de diffusion d'après l'option `diffuse` : « wrap » (défaut, Lambert enveloppé du rendu peint : la lumière
## fait le tour des formes), « burley » ou « lambert » (terminateur net : les formes ont un côté à l'ombre). Les héros
## passent en « burley » (fil « Éclairer et ombrer les héros », 2026-12-10) : avec le Lambert enveloppé et leurs
## matières rugueuses, une lampe de face ou de dos éclairait tout le corps et le héros paraissait plat. Pure.
##   diffuse_mode({"diffuse": "burley"}) == BaseMaterial3D.DIFFUSE_BURLEY
static func diffuse_mode(opts: Dictionary) -> BaseMaterial3D.DiffuseMode:
	match str(opts.get("diffuse", "wrap")):
		"burley":
			return BaseMaterial3D.DIFFUSE_BURLEY
		"lambert":
			return BaseMaterial3D.DIFFUSE_LAMBERT
	return BaseMaterial3D.DIFFUSE_LAMBERT_WRAP


## Saturation de la texture d'albédo de `mat` multipliée par `saturation` (audit AAA constat 5 : les textures Tripo
## des héros, générées à part, ramenées dans la même saturation que le monde ; 1 = texture telle quelle). La texture
## (même compressée) est relue, resaturée (`Image.adjust_bcs`) et remplacée par une ImageTexture partagée, faite une
## seule fois par texture source et par réglage. Sans image lisible (rendu factice), la texture reste telle quelle.
## Exemple : `Toon.adjust_albedo(mat, 0.75)`.
static func adjust_albedo(mat: BaseMaterial3D, saturation: float) -> void:
	var tex := mat.albedo_texture
	if tex == null or is_equal_approx(saturation, 1.0):
		return
	var key := "%s#%d|%.3f" % [tex.resource_path, 0 if not tex.resource_path.is_empty() else tex.get_instance_id(),
		saturation]
	if not _albedo_cache.has(key):
		var img := tex.get_image()
		if img == null or img.is_empty():
			return
		img = img.duplicate() as Image
		if img.is_compressed() and img.decompress() != OK:
			return
		img.clear_mipmaps()
		if img.get_format() != Image.FORMAT_RGB8 and img.get_format() != Image.FORMAT_RGBA8:
			img.convert(Image.FORMAT_RGBA8 if img.detect_alpha() != Image.ALPHA_NONE else Image.FORMAT_RGB8)
		img.adjust_bcs(1.0, 1.0, maxf(saturation, 0.0))
		img.generate_mipmaps()
		_albedo_cache[key] = ImageTexture.create_from_image(img)
	mat.albedo_texture = _albedo_cache[key]


## Facteur multiplié à l'albédo d'après les options : `brightness` (valeur) × `tint` (teinte commune, couleur hex ;
## audit AAA constat 5 : ramène des textures générées à part dans la même lumière du monde). Pure.
##   albedo_factor({"brightness": 1.2, "tint": "#FFF0E0"}) == Color(1.2, 1.129, 1.054)
static func albedo_factor(opts: Dictionary) -> Color:
	var bright := float(opts.get("brightness", 1.0))
	var tint := Color.WHITE
	var hex := str(opts.get("tint", ""))
	if not hex.is_empty() and Color.html_is_valid(hex):
		tint = Color.html(hex)
	return Color(tint.r * bright, tint.g * bright, tint.b * bright, 1.0)


## Stylise tous les maillages sous `root` (matériaux dupliqués : propres à cette instance).
## Options : outline, rim, rim_tint, brightness, tint, saturation, roughness_scale, metallic_scale (voir
## `stylize_material`, `albedo_factor` et `adjust_albedo`), glow (multiplicateur de l'éclat des textures d'émission), et
## materials (bloc de données, voir `material_settings` : métal, rugosité, usure, détails chauds par matériau).
## Renvoie les matériaux, pour les effets (flash de dégâts).
## Exemple : `Toon.stylize(model, {"rim": 0.3, "materials": {"metallic": 0.5, "surfaces": {"tank_peint": {...}}}})`.
static func stylize(root: Node, opts: Dictionary = {}) -> Array[BaseMaterial3D]:
	var out: Array[BaseMaterial3D] = []
	var block: Dictionary = opts.get("materials", {})
	for mi in _meshes(root):
		var count := mi.mesh.get_surface_count() if mi.mesh else 0
		for i in count:
			var m: Material = mi.get_surface_override_material(i)
			if m == null:
				m = mi.mesh.surface_get_material(i)
			if not (m is BaseMaterial3D):
				continue
			var mat := (m as BaseMaterial3D).duplicate() as BaseMaterial3D
			var mat_opts := opts
			var pbr := material_settings(block, m.resource_name) if not block.is_empty() else {}
			if not pbr.is_empty():
				mat_opts = _merge(opts, {"pbr": pbr})
				apply_warm_glow(mat, pbr.get("warm_glow", {}) as Dictionary)
			# Détails lumineux peints dans une texture d'émission (fissures, gemmes des modèles de héros) : la matière
			# garde contour, teinte et flash de dégâts ; la texture reste allumée au niveau `glow`
			var painted_glow := mat.emission_enabled and mat.emission_texture != null
			# Les surfaces lumineuses (fissures d'énergie) gardent leur éclat, sans contour
			var emissive := mat.emission_enabled and not painted_glow and mat.emission.get_luminance() > 0.2
			stylize_material(mat, mat_opts if not emissive else _merge(mat_opts,
				{"outline": 0.0, "brightness": 1.0, "tint": "", "saturation": 1.0}))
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


## Réglages d'un matériau tirés d'un bloc `materials` (audit 2026-12-04, point 44) : les clés communes du bloc
## (metallic, roughness, specular, wear, warm_glow), remplacées clé par clé par `surfaces > <nom du matériau>`.
## Les clés « _ » sont des notes. Renvoie {} si rien ne vise ce matériau : il garde alors le bridage par défaut.
## Exemple : `material_settings({"metallic": 0.4, "surfaces": {"lueur": {"metallic": 0.0}}}, "lueur")` → metallic 0.
static func material_settings(block: Dictionary, mat_name: String) -> Dictionary:
	var out := {}
	for key: String in block:
		if key != "surfaces" and not key.begins_with("_"):
			out[key] = block[key]
	var own: Dictionary = (block.get("surfaces", {}) as Dictionary).get(mat_name, {})
	for key: String in own:
		if not key.begins_with("_"):
			out[key] = own[key]
	return out


## Usure procédurale (sans image) : bruit en rugosité (UV du modèle) et salissure en détail multiplié (UV2 en
## projection triplanaire, pour une échelle identique sur toutes les pièces de l'atlas). Réglages `wear` :
## size, seed, roughness_frequency, roughness_min (rugosité × [roughness_min, 1]), grime (assombrissement maximal,
## 0 = pas de salissure), grime_frequency, grime_scale (répétitions par mètre). {} = aucune usure.
## Exemple : `apply_wear(mat, {"roughness_min": 0.6, "grime": 0.3})`.
static func apply_wear(mat: BaseMaterial3D, wear: Dictionary) -> void:
	if wear.is_empty():
		return
	var size := int(wear.get("size", 256))
	var seed := int(wear.get("seed", 0))
	var rough_min := clampf(float(wear.get("roughness_min", 0.6)), 0.0, 1.0)
	if rough_min < 1.0:
		mat.roughness_texture = _noise_texture(size, seed, float(wear.get("roughness_frequency", 0.08)), rough_min)
		mat.roughness_texture_channel = BaseMaterial3D.TEXTURE_CHANNEL_RED
		mat.set_meta(PBR_META, true)   # pas une carte cuite : `stylize_material` ne la prend pas pour du PBR
	var grime := clampf(float(wear.get("grime", 0.0)), 0.0, 1.0)
	if grime > 0.0:
		mat.detail_enabled = true
		mat.detail_blend_mode = BaseMaterial3D.BLEND_MODE_MUL
		mat.detail_albedo = _noise_texture(size, seed + 1, float(wear.get("grime_frequency", 0.025)), 1.0 - grime)
		mat.detail_uv_layer = BaseMaterial3D.DETAIL_UV_2
		mat.uv2_triplanar = true
		mat.uv2_scale = Vector3.ONE * float(wear.get("grime_scale", 1.5))


## Détails chauds discrets (audit 2026-12-04, point 44) : les parties peintes laiton / ambre de la texture du modèle
## (teinte entre hue_min et hue_max, assez saturées et claires) deviennent une texture d'émission teintée `color`,
## allumée à `energy`. Le rouge (corps à corps) et la rouille, hors de la plage de teinte, ne s'allument pas.
## Sans texture lisible (serveur sans rendu), rien ne change. Exemple :
## `apply_warm_glow(mat, {"color": "#D9902E", "energy": 0.8, "hue_min": 0.09, "hue_max": 0.17})`.
static func apply_warm_glow(mat: BaseMaterial3D, cfg: Dictionary) -> void:
	if cfg.is_empty() or mat.albedo_texture == null or mat.emission_texture != null:
		return
	var key := "%s|%s" % [mat.albedo_texture.resource_path if mat.albedo_texture.resource_path != "" \
			else str(mat.albedo_texture.get_instance_id()), str(cfg)]
	if not _warm_cache.has(key):
		var tex: Texture2D = null
		var img := mat.albedo_texture.get_image()
		if img != null and not img.is_empty():
			img = img.duplicate() as Image
			if img.is_compressed():
				img.decompress()
			if not img.is_compressed():
				var mask := warm_mask(img, cfg)
				mask.generate_mipmaps()
				tex = ImageTexture.create_from_image(mask)
		_warm_cache[key] = tex
	var glow: Texture2D = _warm_cache[key]
	if glow == null:
		return
	mat.emission_enabled = true
	mat.emission = Color.BLACK
	mat.emission_operator = BaseMaterial3D.EMISSION_OP_ADD
	mat.emission_texture = glow
	mat.emission_energy_multiplier = float(cfg.get("energy", 0.8))


## Masque des détails chauds (logique pure, testée) : image `size`² RGB, `color` × poids, le poids montant en
## douceur avec la teinte (dans [hue_min, hue_max], bords de `hue_soft`), la saturation (au-dessus de saturation_min)
## et la luminosité (au-dessus de value_min).
static func warm_mask(src: Image, cfg: Dictionary) -> Image:
	var size := int(cfg.get("size", 256))
	var img := src.duplicate() as Image
	img.clear_mipmaps()
	img.convert(Image.FORMAT_RGB8)
	img.resize(size, size, Image.INTERPOLATE_BILINEAR)
	var color := Color(str(cfg.get("color", "#D9902E")))
	var h0 := float(cfg.get("hue_min", 0.09))
	var h1 := float(cfg.get("hue_max", 0.17))
	var soft := maxf(float(cfg.get("hue_soft", 0.02)), 0.001)
	var s0 := float(cfg.get("saturation_min", 0.35))
	var v0 := float(cfg.get("value_min", 0.3))
	var out := Image.create(size, size, false, Image.FORMAT_RGB8)
	for y in size:
		for x in size:
			var c := img.get_pixel(x, y)
			var w := clampf((c.h - h0 + soft) / soft, 0.0, 1.0) * clampf((h1 + soft - c.h) / soft, 0.0, 1.0)
			w *= clampf((c.s - s0) / 0.15, 0.0, 1.0) * clampf((c.v - v0) / 0.15, 0.0, 1.0)
			if w > 0.0:
				out.set_pixel(x, y, Color(color.r * w, color.g * w, color.b * w))
	return out


## Bruit gris dans [low, 1] (NoiseTexture2D, sans raccord), partagé par réglage.
static func _noise_texture(size: int, seed: int, frequency: float, low: float) -> NoiseTexture2D:
	var key := "%d|%d|%f|%f" % [size, seed, frequency, low]
	if not _wear_cache.has(key):
		var noise := FastNoiseLite.new()
		noise.seed = seed
		noise.frequency = frequency
		var ramp := Gradient.new()
		ramp.set_color(0, Color(low, low, low))
		ramp.set_color(1, Color.WHITE)
		var tex := NoiseTexture2D.new()
		tex.width = size
		tex.height = size
		tex.seamless = true
		tex.color_ramp = ramp
		tex.noise = noise
		_wear_cache[key] = tex
	return _wear_cache[key]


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
