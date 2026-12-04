extends RefCounted
## Matière des télégraphes au sol (audit visuel du 2026-12-03, axe 2) : voile translucide, bord lumineux et jauge de
## timing (`assets/shaders/fx_telegraph_decal.gdshader`). Visuel local (ADR-0005) : elle ne décide d'aucun coup, la
## géométrie touchée reste celle de `BossZones.in_*` et de `HitQuery`.
## Utilisée par les marques des boss (`BossZones.mark_sector`, `mark_corridor`), les flaques annoncées des ennemis
## (`hazard.gd`) et la zone d'entraînement du tutoriel. Chez l'invité, `WorldProps` reconstruit la même matière et
## transmet la progression dans l'octet d'opacité.
## Réglages : `feedback.json > telegraph > decal`.
##
## Exemple :
##   var mat := TelegraphDecal.sector(Color(1, 0.15, 0.1, 0.3), 0.0, 3.5)
##   TelegraphDecal.set_progress(mat, 0.6)   # 60 % de la préparation

const SHADER := preload("res://assets/shaders/fx_telegraph_decal.gdshader")
const GameData := preload("res://src/core/game_data.gd")
const DangerPalette := preload("res://src/core/danger_palette.gd")

const SHAPE_SECTOR := 0
const SHAPE_CORRIDOR := 1
## Réglages d'apparence passés tels quels au shader (clé du JSON = nom de l'uniforme)
const LOOK_KEYS := ["veil_alpha", "rim_veil_alpha", "filled_alpha", "fill_tail", "live_alpha", "edge_m", "glow_m", "edge_alpha",
		"glow_alpha", "front_m", "front_alpha", "hdr_boost", "whiten", "body_shade", "hatch_m", "hatch_alpha", "hatch_speed",
		"pulse_from", "pulse_hz", "pulse_alpha", "max_alpha"]


## Profil de lumière de l'arène en cours ("day", "night" ou "" = réglages de base). Posé par `ArenaGrade.apply`
## (audit du 2026-12-04, point 26 : de jour, sur un sol clair, le télégraphe virait au rose saumon).
static var light_profile := ""


## Réglages `feedback.json > telegraph > decal` ({} si absents : valeurs par défaut du shader), complétés par ceux du
## profil de lumière en cours (`decal > profiles > <profil>`, clés remplacées une à une).
static func config() -> Dictionary:
	var base := base_config()
	var out := base.duplicate()
	out.erase("profiles")
	var profiles := base.get("profiles", {}) as Dictionary
	if light_profile != "" and profiles.has(light_profile):
		out.merge(profiles[light_profile] as Dictionary, true)
	return out


## Réglages bruts `feedback.json > telegraph > decal`, profils compris.
static func base_config() -> Dictionary:
	return (GameData.get_domain("feedback").get("telegraph", {}) as Dictionary).get("decal", {})


## Choisit le profil de lumière des télégraphes créés ensuite ("day" / "night" ; inconnu ou "" = base).
static func set_light_profile(id: String) -> void:
	light_profile = id


## Couleur du cœur du bord lumineux au maximum de la préparation, bornée à 1 comme à l'écran (même calcul que le
## shader : teinte mêlée de blanc par `whiten`, puis poussée par `hdr_boost`). Pure ; sert aux tests de lisibilité.
static func edge_color(color: Color, cfg: Dictionary) -> Color:
	var c := Color(color.r, color.g, color.b).lerp(Color.WHITE, float(cfg.get("whiten", 0.5)))
	var boost := float(cfg.get("hdr_boost", 1.8))
	return Color(minf(c.r * boost, 1.0), minf(c.g * boost, 1.0), minf(c.b * boost, 1.0))


## Couleur approchée de la bande remplie près du bord (voile + voile de bord + remplissage, teinte assombrie par
## `body_shade`) posée sur un sol `ground` : mélange alpha du shader, opacité bornée par `max_alpha`. Pure.
static func band_over(color: Color, ground: Color, cfg: Dictionary) -> Color:
	var a := (float(cfg.get("veil_alpha", 0.12)) + float(cfg.get("rim_veil_alpha", 0.16)) + float(cfg.get("filled_alpha", 0.2))) \
			* strength_of(color.a, cfg)
	a = clampf(a, 0.0, float(cfg.get("max_alpha", 0.92)))
	var body := Color(color.r, color.g, color.b) * float(cfg.get("body_shade", 0.7))
	return Color(ground.r, ground.g, ground.b).lerp(Color(body.r, body.g, body.b), a)


## Force d'ensemble d'une couleur d'appel : son opacité rapportée à l'opacité de référence des marques (0,3), bornée.
## Les marques plus appuyées (faisceau de l'Astrarique 0,85) ressortent plus, une flaque superposée moins. Pure.
static func strength_of(alpha: float, cfg: Dictionary = {}) -> float:
	var ref := maxf(float(cfg.get("reference_alpha", 0.3)), 0.01)
	return clampf(alpha / ref, 0.0, float(cfg.get("max_strength", 2.2)))


## Matière d'un secteur de couronne (disque : r_in = 0 et arc = TAU), centre local en 0.
static func sector(color: Color, r_in: float, r_out: float, a0 := 0.0, arc := TAU) -> ShaderMaterial:
	var mat := _base(color, SHAPE_SECTOR)
	mat.set_shader_parameter("r_in", r_in)
	mat.set_shader_parameter("r_out", r_out)
	mat.set_shader_parameter("a0", a0)
	mat.set_shader_parameter("arc", arc)
	return mat


## Matière d'un couloir (boîte plate de `width` × `length`, départ en z = +length/2, direction −z).
static func corridor(color: Color, length: float, width: float) -> ShaderMaterial:
	var mat := _base(color, SHAPE_CORRIDOR)
	mat.set_shader_parameter("length_m", length)
	mat.set_shader_parameter("half_w", width * 0.5)
	return mat


## Vrai si `mat` est une matière de télégraphe.
static func is_decal(mat: Material) -> bool:
	return mat is ShaderMaterial and (mat as ShaderMaterial).shader == SHADER


## Avance de la jauge (0 = début de la préparation, 1 = le coup tombe / zone active).
static func set_progress(mat: Material, t: float) -> void:
	if is_decal(mat):
		(mat as ShaderMaterial).set_shader_parameter("progress", clampf(t, 0.0, 1.0))


static func progress_of(mat: Material) -> float:
	if not is_decal(mat):
		return -1.0
	return float((mat as ShaderMaterial).get_shader_parameter("progress"))


## Couleur de la marque (alpha = opacité demandée par l'appelant, avant `strength_of`). C'est la couleur demandée,
## avant le mode daltonien (`DangerPalette`) : l'hôte la transmet telle quelle, chaque invité applique sa palette.
static func color_of(mat: Material) -> Color:
	if not is_decal(mat):
		return Color.WHITE
	var c: Color = (mat as ShaderMaterial).get_meta(&"source_color", (mat as ShaderMaterial).get_shader_parameter("tint"))
	return Color(c.r, c.g, c.b, float((mat as ShaderMaterial).get_meta(&"alpha", c.a)))


## Change l'opacité demandée (marque qui s'efface ou s'allume) sans toucher à la jauge.
static func set_opacity(mat: Material, alpha: float) -> void:
	if is_decal(mat):
		(mat as ShaderMaterial).set_meta(&"alpha", alpha)
		(mat as ShaderMaterial).set_shader_parameter("strength", strength_of(alpha, config()))


## Disque d'avertissement autonome qui se remplit en `duration` secondes puis s'efface (entraînements du hub et du
## tutoriel : même langage que les attaques des boss). Visuel local, groupe « fx » (ADR-0005). Renvoie le nœud.
static func spawn_disc(parent: Node, pos: Vector3, radius: float, color: Color, duration: float) -> MeshInstance3D:
	if parent == null or not parent.is_inside_tree():
		return null
	var mesh := ArrayMesh.new()
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = _disc_vertices(radius)
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	var node := MeshInstance3D.new()
	node.mesh = mesh
	var mat := sector(Color(color.r, color.g, color.b, float(config().get("reference_alpha", 0.3))), 0.0, radius)
	node.material_override = mat
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	node.add_to_group(&"fx")
	parent.add_child(node)
	node.global_position = Vector3(pos.x, pos.y + 0.06, pos.z)
	var tween := node.create_tween()
	tween.tween_method(func(t: float) -> void: set_progress(mat, t), 0.0, 1.0, maxf(duration, 0.05))
	tween.tween_method(func(a: float) -> void: mat.set_shader_parameter("strength", a),
			strength_of(float(config().get("reference_alpha", 0.3)), config()), 0.0, float(config().get("fade_s", 0.12)))
	tween.tween_callback(node.queue_free)
	return node


## Triangles d'un disque plat de rayon `radius` (un triangle par pas, centre en 0). Pure.
static func _disc_vertices(radius: float, steps := 36) -> PackedVector3Array:
	var out := PackedVector3Array()
	for i in steps:
		var b0 := TAU * float(i) / float(steps)
		var b1 := TAU * float(i + 1) / float(steps)
		var o0 := Vector3(cos(b0), 0.0, sin(b0)) * radius
		var o1 := Vector3(cos(b1), 0.0, sin(b1)) * radius
		out.append_array([Vector3.ZERO, o1, o0])
	return out


static func _base(color: Color, shape: int) -> ShaderMaterial:
	var cfg := config()
	var mat := ShaderMaterial.new()
	mat.shader = SHADER
	mat.set_shader_parameter("shape", shape)
	# Mode daltonien (audit point 37) : couleur de danger remplacée par la palette des options, visuel local
	var shown := DangerPalette.adapt(color)
	mat.set_shader_parameter("tint", Color(shown.r, shown.g, shown.b, 1.0))
	mat.set_meta(&"source_color", Color(color.r, color.g, color.b, 1.0))
	mat.set_meta(&"alpha", color.a)
	mat.set_shader_parameter("strength", strength_of(color.a, cfg))
	mat.set_shader_parameter("progress", 0.0)
	for key: String in LOOK_KEYS:
		if cfg.has(key):
			mat.set_shader_parameter(key, float(cfg[key]))
	return mat
